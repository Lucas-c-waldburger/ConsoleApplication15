#pragma once
#include <cassert>
#include <sol/sol.hpp>
#include "ComponentSchemaFieldValueStorage.h"
#include "ComponentSchemaInfo.h"
#include "ComponentSchemaInstanceLuaObject.h"
#include "ComponentSchemaInstanceOrganizer.h"
#include "ComponentSchemaLuaBindings.h"

namespace lua {

struct ComponentSchemaInstanceLuaObject;

struct ComponentSchemaUserTypeAccessor
{
	sol::object(*get)(sol::state_view, struct ComponentSchemaInstanceLuaObject&, uint32_t) = nullptr;
	void       (*set)(struct ComponentSchemaInstanceLuaObject&, uint32_t, sol::stack_object) = nullptr;
};

using ComponentSchemaUserTypeAccessors = std::unordered_map<uint32_t, ComponentSchemaUserTypeAccessor>;

class ComponentSchemaManager
{
private:
	template <typename T> requires NoCvRef<T>
	bool CheckFieldTypeMatches(ComponentSchemaID schemaId, size_t fieldIndex) const
	{
		return TypeInfo<T>::hash32 == schemaInfo_.GetFieldType(schemaId, fieldIndex);
	}

public:
	ComponentSchemaInstanceID NewInstance(ComponentSchemaID schemaId);
	bool EraseInstance(ComponentSchemaInstanceID instanceId);

	ComponentSchemaID NewSchema(std::string_view schemaName, size_t fieldCount = 0);

	size_t AddField(ComponentSchemaID schemaId, std::string_view fieldName,
					uint32_t fieldType);

	template <typename T> requires NoCvRef<T>
	T* GetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex)
	{
		const auto key = instances_.GetSlotKey(instanceId);
		if (key == Null<uint32_t>())
		{
			return nullptr;
		}

		const auto [schemaId, valueSlot] = SlotKeyOps::Unpack(key);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		if (!CheckFieldTypeMatches<T>(schemaId, fieldIndex))
		{
			return nullptr;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		return storage.template GetValue<T>(fieldStorageRowIndex,
			static_cast<size_t>(valueSlot));
	}

	template <typename T> requires NoCvRef<T>
	const T* GetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex) const
	{
		const auto key = instances_.GetSlotKey(instanceId);
		if (key == Null<uint32_t>())
		{
			return nullptr;
		}

		const auto [schemaId, valueSlot] = SlotKeyOps::Unpack(key);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		if (!CheckFieldTypeMatches<T>(schemaId, fieldIndex))
		{
			return nullptr;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		return storage.template GetValue<T>(fieldStorageRowIndex,
			static_cast<size_t>(valueSlot));
	}

	template <typename T>
	bool SetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex, T&& val)
	{
		const auto key = instances_.GetSlotKey(instanceId);
		if (key == Null<uint32_t>())
		{
			return false;
		}

		const auto [schemaId, valueSlot] = SlotKeyOps::Unpack(key);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		if (!CheckFieldTypeMatches<std::remove_cvref_t<T>>(schemaId, fieldIndex))
		{
			return false;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		return storage.SetValue(fieldStorageRowIndex,
			static_cast<size_t>(valueSlot), std::forward<T>(val));
	}

	template <typename T>
	bool SetDefaultValue(ComponentSchemaID schemaId, size_t fieldIndex, T&& val)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaInfo_.SchemaCount())
		{
			return false;
		}

		if (!CheckFieldTypeMatches<std::remove_cvref_t<T>>(schemaId, fieldIndex))
		{
			return false;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		assert(schemaIndex < perSchemaStorage_.size());
		auto& storage = perSchemaStorage_[schemaIndex];

		return storage.SetDefaultValue(fieldStorageRowIndex, std::forward<T>(val));
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, size_t fieldIndex) const;

	uint32_t GetFieldTypeForInstance(ComponentSchemaInstanceID instanceId,
									 size_t fieldIndex) const;

	bool IsInstanceValid(ComponentSchemaInstanceID instanceId) const;

	void Clear();
	void Reset();

	size_t GetFieldCount(ComponentSchemaID schemaId) const
	{
		return schemaInfo_.GetFieldCount(schemaId);
	}

	std::string_view GetFieldName(ComponentSchemaID schemaId, size_t fieldIndex) const
	{
		return schemaInfo_.GetFieldName(schemaId, fieldIndex);
	}

	size_t GetFieldIndex(ComponentSchemaID schemaId, std::string_view fieldName) const
	{
		return schemaInfo_.GetFieldGlobalIndex(schemaId, fieldName);
	}

	ComponentSchemaID GetSchemaID(std::string_view schemaName) const
	{
		return schemaInfo_.GetSchemaID(schemaName);
	}

	size_t SchemaCount() const
	{
		const auto count = schemaInfo_.SchemaCount();
		assert(count == perSchemaStorage_.size());

		return count;
	}

	ComponentSchemaInstanceLuaObject GetInstanceLuaObject(ComponentSchemaInstanceID instanceId);

	const ComponentSchemaUserTypeAccessors&
	GetUserTypeAccessors() const noexcept { return userTypeAccessors_; }

	const ComponentSchemaLuaBindings& GetFieldBindings() const noexcept { return fieldBindings_; }
	const ComponentSchemaLuaBindings::SchemaBinding& 
	GetSchemaBinding(ComponentSchemaInstanceID instanceId) const noexcept
	{
		return fieldBindings_[instances_.GetSchemaID(instanceId)];
	}

	const ComponentSchemaInfo& GetSchemaInfo() const noexcept { return schemaInfo_; }

	template <typename T> requires NoCvRef<T> && (std::is_class_v<T> || std::is_enum_v<T>)
	void RegisterUserTypeAccessor(std::string_view userTypeName);

private:
	std::vector<ComponentSchemaFieldValueStorage> perSchemaStorage_;
	ComponentSchemaInfo schemaInfo_;
	ComponentSchemaInstanceOrganizer instances_;
	ComponentSchemaLuaBindings fieldBindings_;
	ComponentSchemaUserTypeAccessors userTypeAccessors_;
};

template <typename T> requires NoCvRef<T> && (std::is_class_v<T> || std::is_enum_v<T>)
inline void ComponentSchemaManager::RegisterUserTypeAccessor(std::string_view userTypeName)
{
	userTypeAccessors_[TypeInfo<T>::hash32] = {
	[](sol::state_view lua, ComponentSchemaInstanceLuaObject& self, uint32_t fieldIdx) -> sol::object {
		const T* val = self.manager->GetValue<T>(self.instanceId, fieldIdx);
		return val
			? sol::make_object(lua, *val)
			: sol::object(sol::nil);
	},
	[](ComponentSchemaInstanceLuaObject& self, uint32_t fieldIdx, sol::stack_object val) {
		if (!val.is<T>())
		{
			throw sol::error(std::format("expected type '{}' for this field", userTypeName));
		}
		if (!self.manager->SetValue(self.instanceId, fieldIdx, val.as<T>()))
		{
			throw sol::error("expected valid instance/type");
		}
	}
	};
}

} // lua