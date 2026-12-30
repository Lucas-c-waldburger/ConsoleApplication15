#pragma once
#include "schema/ComponentSchemaInstanceOrganizer.h"
#include "schema/ComponentSchemaInfo.h"
#include "schema/ComponentSchemaFieldValueStorage.h"
#include "schema/ComponentSchemaManager.h"
#include "ParsedLuaUserTypeInfo.h"
#include "schema/ComponentSchemaLuaBindings.h"
#include "parser/TreePointers.h"
#include "parser/NodeName.h"
#include "../../components/ComponentConcepts.h"
#include "../../ecs/EntityT.h"
#include "../../core/BitPackUtils.h"
#include "../../core/InlineStorage.h"
#include "../../core/TypeUtils.h"
#include "../../core/Result.h"
#include "parser/ComponentSchemaParser.h"

namespace lua {

namespace detail {

template <typename T> 
struct convert_field_set_value_type { using type = Void; };

template <typename T> requires (NoCvRef<T> && (std::same_as<T, std::string> ||
											   std::same_as<T, const char*> ||
											   std::same_as<T, std::string_view>))
struct convert_field_set_value_type<T> { using type = std::string; };

template <typename T> requires (NoCvRef<T> && std::is_floating_point_v<T>)
struct convert_field_set_value_type<T> { using type = double; };

template <typename T> requires (NoCvRef<T>&& Int64Representable<T>)
struct convert_field_set_value_type<T> { using type = int64_t; };	

template <typename T> requires (NoCvRef<T> && 
	(std::same_as<T, bool> || std::is_enum_v<T> ||
	(std::is_class_v<T> && (!std::is_same_v<T, std::string> && 
							!std::is_same_v<T, std::string_view>))))
struct convert_field_set_value_type<T> { using type = T; };

template <typename T> 
using convert_field_set_value_type_t = typename convert_field_set_value_type<T>::type;

template <typename T>
concept SomeComponentSchemaSetValueType = 
	!std::same_as<convert_field_set_value_type_t<T>, Void>;

template <typename T>
concept SomeComponentSchemaGetValueType = NoCvRef<T> && (
	std::same_as<T, int64_t> || std::same_as<T, bool> ||
	std::same_as<T, std::string> || std::same_as<T, double> ||
	(std::is_class_v<T> && ! std::same_as<T, BoolProxy>) || std::is_enum_v<T>
);

} // detail

class ComponentSchemaInstanceView
{
public:
	ComponentSchemaInstanceView() = default;

	template <detail::SomeComponentSchemaGetValueType T>
	T* GetField(size_t fieldIndex)
	{
		return (manager_)
			? manager_->GetValue<T>(instanceId_, fieldIndex)
			: nullptr;
	}

	template <detail::SomeComponentSchemaGetValueType T>
	const T* GetField(size_t fieldIndex) const
	{
		if (!manager_)
		{
			return nullptr;
		}

		const auto& cManager = *manager_;
		return cManager.GetValue<T>(instanceId_, fieldIndex);
	}

	template <detail::SomeComponentSchemaSetValueType T>
	bool SetField(size_t fieldIndex, T&& value)
	{
		using TrueType = std::remove_cvref_t<T>;
		using ConvertedType = detail::convert_field_set_value_type_t<T>;

		if constexpr (std::same_as<TrueType, ConvertedType>)
		{
			return manager_ && manager_->SetValue(
				instanceId_, fieldIndex, std::forward<T>(value));
		}
		else
		{
			return manager_ && manager_->SetValue(
				instanceId_, fieldIndex, ConvertedType{ std::forward<T>(value) });
		}
	}

	uint32_t GetFieldType(size_t fieldIndex) const
	{
		return (manager_)
			? manager_->GetFieldTypeForInstance(instanceId_, fieldIndex)
			: kInvalidLuaTypeId;
	}

	template <typename T> requires (NoCvRef<T> && !std::same_as<T, BoolProxy>)
	bool FieldTypeIs(size_t fieldIndex) const
	{
		const auto fieldTypeId = GetFieldType(fieldIndex);

		return fieldTypeId != kInvalidLuaTypeId &&
			   TypeInfo<T>::hash32 == fieldTypeId;
	}

	bool IsValid() const
	{
		return manager_ && manager_->IsInstanceValid(instanceId_);
	}

private:
	friend class ComponentSchemaManager;

	ComponentSchemaInstanceView(ComponentSchemaInstanceID id, 
								 ComponentSchemaManager& manager) :
		instanceId_(id), manager_(&manager) {}

	ComponentSchemaInstanceID instanceId_ = Null<ComponentSchemaInstanceID>();
	ComponentSchemaManager* manager_ = nullptr;
};

inline uint32_t GetNumberTypeId(std::string_view fieldDefaultVal)
{
	if (fieldDefaultVal.empty())
	{
		return TypeInfo<double>::hash32;
	}

	const char* begin = fieldDefaultVal.data();
	const char* end = fieldDefaultVal.data() + fieldDefaultVal.size();

	int64_t intVal = 0;
	auto [intPtr, intEc] = std::from_chars(begin, end, intVal);

	return (intEc == std::errc{} && intPtr == end)
		? TypeInfo<int64_t>::hash32
		: TypeInfo<double>::hash32;
}

inline void SetNumberDefaultValue(std::string_view defaultValSv, ComponentSchemaID schemaId, 
	size_t fieldIndex, ComponentSchemaManager& manager, std::vector<Error>& errors)
{
	if (defaultValSv.empty())
	{
		return;
	}

	const char* begin = defaultValSv.data();
	const char* end = defaultValSv.data() + defaultValSv.size();

	const auto fieldType = manager.GetFieldType(schemaId, fieldIndex);
	if (fieldType == TypeInfo<int64_t>::hash32)
	{
		int64_t intVal = 0;
		auto [intPtr, intEc] = std::from_chars(begin, end, intVal);

		if (intEc == std::errc{} && intPtr == end)
		{
			[[maybe_unused]] const bool success = 
				manager.SetDefaultValue(schemaId, fieldIndex, intVal);
			assert(success);
		}
		else
		{
			errors.emplace_back(MAKE_ERROR("Could not parse default integer value"));
		}

		return;
	}
	if (fieldType == TypeInfo<double>::hash32)
	{
		double doubleVal = 0.0;
		auto [doublePtr, doubleEc] = std::from_chars(begin, end, doubleVal);

		if (doubleEc == std::errc{} && doublePtr == end)
		{
			[[maybe_unused]] const bool success =
				manager.SetDefaultValue(schemaId, fieldIndex, doubleVal);
			assert(success);
		}
		else
		{
			errors.emplace_back(MAKE_ERROR("Could not parse default double value"));
		}

		return;
	}

	assert(false && "Field type was not properly set as integer or double");
}

inline bool InitializeComponentSchemaFields(std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
											ComponentSchemaID schemaId,
											ComponentSchemaManager& manager,
											const ParsedLuaUserTypeInfo& userTypes,
											std::vector<Error>& errors)
{
	auto addField = [&manager, &errors, schemaId](auto& field, const auto val) {
		if (manager.AddField(schemaId, field.name, val) == Null<size_t>())
		{
			errors.emplace_back(MAKE_ERROR_FMT("ComponentSchemaManager::AddField "
				"failed for field '{}'", field.name));
			field.name = {};
		}
	};

	for (auto& field : fields)
	{
		if (field.name.empty())
		{
			errors.emplace_back(MAKE_ERROR("Field name was empty"));
			continue;
		}

		if (field.type == "string")
		{
			addField(field, TypeInfo<std::string>::hash32);
		}
		else if (field.type == "boolean")
		{
			addField(field, TypeInfo<bool>::hash32);
		}
		else if (field.type == "number")
		{
			addField(field, GetNumberTypeId(field.defaultValue));
		}
		else if (const auto userDataIdx = userTypes.GetDataIndex(field.type))
		{
			addField(field, userTypes.GetUserTypeId(userDataIdx));
		}

		field.name = {};
	}

	return true;
}

inline bool SetDefaultComponentSchemaValues(const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
											ComponentSchemaID schemaId, 
											ComponentSchemaManager& manager,
											std::vector<Error>& errors)
{
	size_t counter = 0;

	auto setDefault = [&manager, &errors, schemaId](const auto& field, size_t fieldIdx, 
													const auto& val) {
		if (!manager.SetDefaultValue(schemaId, fieldIdx, val))
		{
			errors.emplace_back(MAKE_ERROR_FMT("ComponentSchemaManager::SetDefaultValue"
				" failed for field '{}'", field.name));
		}
	};

	for (const auto& field : fields)
	{
		if (field.name.empty())
		{
			continue;
		}

		size_t i = counter++;

		if (field.defaultValue.empty())
		{
			continue;
		}

		if (field.type == "string")
		{
			setDefault(field, i, std::string{field.defaultValue});
		}
		else if (field.type == "boolean")
		{
			setDefault(field, i, static_cast<bool>(field.defaultValue == "true"));
		}
		else if (field.type == "number")
		{
			SetNumberDefaultValue(field.defaultValue, schemaId, i, manager, errors);
		}
	}

	return true;
}

inline void LoadParsedComponentSchemasToStorage(
	std::vector<lua::ComponentSchemaParser::ParsedComponent>& parsed,
	ComponentSchemaManager& manager,
	const ParsedLuaUserTypeInfo& userTypes,
	std::vector<Error>& errors)
{
	for (auto&& component : parsed)
	{
		const auto schemaId = manager.NewSchema(component.name, component.fields.size());
		assert(schemaId != Null<ComponentSchemaID>());

		InitializeComponentSchemaFields(component.fields, schemaId, manager,
										userTypes, errors);

		[[maybe_unused]] const bool defaultsSet =
			SetDefaultComponentSchemaValues(component.fields, schemaId, 
											manager, errors);
		assert(defaultsSet);
	}
}


} // lua
