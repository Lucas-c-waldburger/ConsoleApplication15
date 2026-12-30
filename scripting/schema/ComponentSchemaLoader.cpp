#include "ComponentSchemaLoader.h"
#include "ComponentSchemaManager.h"
#include "../ParsedLuaUserTypeInfo.h"
#include "../../core/Result.h"

namespace lua {

namespace {

uint32_t GetNumberTypeId(std::string_view fieldDefaultVal)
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

void SetNumberDefaultValue(std::string_view defaultValSv, ComponentSchemaID schemaId,
						   size_t fieldIndex, ComponentSchemaManager& manager, 
						   std::vector<Error>& errors)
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

bool InitializeComponentSchemaFields(
	std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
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

bool SetDefaultComponentSchemaValues(
	const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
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
			setDefault(field, i, std::string{ field.defaultValue });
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

} // unnamed

void LoadParsedComponentSchemasToStorage(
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