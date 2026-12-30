#include "ComponentSchemaManager.h"

namespace lua {

ComponentSchemaInstanceID ComponentSchemaManager::NewInstance(ComponentSchemaID schemaId)
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= schemaInfo_.SchemaCount())
	{
		return Null<ComponentSchemaInstanceID>();
	}

	assert(schemaIndex < perSchemaStorage_.size());
	auto& storage = perSchemaStorage_[schemaIndex];

	const auto instIndex = instances_.NewInstance();
	if (instIndex == Null<uint32_t>())
	{
		return Null<ComponentSchemaInstanceID>();
	}

	const auto valSlotIndex = storage.NewValueSlot(instIndex);

	return instances_.FinalizeInstance(instIndex, schemaIndex, valSlotIndex);
}

bool ComponentSchemaManager::EraseInstance(ComponentSchemaInstanceID instanceId)
{
	const auto slotKey = instances_.GetSlotKey(instanceId);
	if (slotKey == Null<uint32_t>())
	{
		return false;
	}

	const auto [schemaId, valSlot] = SlotKeyOps::Unpack(slotKey);
	assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

	auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

	const auto swappedInstIdx = storage.EraseValueSlot(static_cast<size_t>(valSlot));

	[[maybe_unused]] const bool didErase =
		instances_.EraseInstance(instanceId, static_cast<uint32_t>(swappedInstIdx));
	assert(didErase);

	return true;
}

ComponentSchemaID ComponentSchemaManager::NewSchema(std::string_view schemaName, size_t fieldCount)
{
	const auto schemaId = schemaInfo_.NewSchema(schemaName, fieldCount);
	if (schemaId == Null<ComponentSchemaID>())
	{
		return Null<ComponentSchemaID>();
	}

	assert(static_cast<size_t>(schemaId) == perSchemaStorage_.size());
	perSchemaStorage_.emplace_back();

	return schemaId;
}

size_t ComponentSchemaManager::AddField(ComponentSchemaID schemaId, std::string_view fieldName,
									    uint32_t fieldType)
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= schemaInfo_.SchemaCount())
	{
		return Null<size_t>();
	}

	assert(schemaIndex < perSchemaStorage_.size());
	auto& storage = perSchemaStorage_[schemaIndex];

	const auto fieldIndex = storage.AddField(fieldType);
	if (fieldIndex == Null<size_t>())
	{
		return Null<size_t>();
	}

	return schemaInfo_.AddField(schemaId, fieldName, fieldType,
		static_cast<uint32_t>(fieldIndex));
}

uint32_t ComponentSchemaManager::GetFieldType(ComponentSchemaID schemaId, size_t fieldIndex) const
{
	return schemaInfo_.GetFieldType(schemaId, fieldIndex);
}

uint32_t ComponentSchemaManager::GetFieldTypeForInstance(ComponentSchemaInstanceID instanceId,
														 size_t fieldIndex) const
{
	if (!IsInstanceValid(instanceId))
	{
		return kInvalidLuaTypeId;
	}

	return schemaInfo_.GetFieldType(instances_.GetSchemaID(instanceId), fieldIndex);
}

bool ComponentSchemaManager::IsInstanceValid(ComponentSchemaInstanceID instanceId) const
{
	return instances_.IsInstanceValid(instanceId);
}

void ComponentSchemaManager::Clear()
{
	perSchemaStorage_.clear();
	schemaInfo_.Clear();
	instances_.Clear();
}

void ComponentSchemaManager::Reset()
{
	std::vector<ComponentSchemaFieldValueStorage>{}.swap(perSchemaStorage_);
	schemaInfo_.Reset();
	instances_.Reset();
}

size_t ComponentSchemaManager::GetFieldCount(ComponentSchemaID schemaId) const
{
	return schemaInfo_.GetFieldCount(schemaId);
}

std::string_view ComponentSchemaManager::GetFieldName(ComponentSchemaID schemaId, 
													  size_t fieldIndex) const
{
	return schemaInfo_.GetFieldName(schemaId, fieldIndex);
}

size_t ComponentSchemaManager::GetFieldIndex(ComponentSchemaID schemaId, 
											 std::string_view fieldName) const
{
	return schemaInfo_.GetFieldGlobalIndex(schemaId, fieldName);
}

ComponentSchemaID ComponentSchemaManager::GetSchemaID(std::string_view schemaName) const
{
	return schemaInfo_.GetSchemaID(schemaName);
}

size_t ComponentSchemaManager::SchemaCount() const
{
	const auto count = schemaInfo_.SchemaCount();
	assert(count == perSchemaStorage_.size());

	return count;
}

ComponentSchemaInstanceLuaObject 
ComponentSchemaManager::GetInstanceLuaObject(ComponentSchemaInstanceID instanceId)
{
	if (!instances_.IsInstanceValid(instanceId))
	{
		return {};
	}

	return ComponentSchemaInstanceLuaObject{ instanceId, this };
}


} // lua