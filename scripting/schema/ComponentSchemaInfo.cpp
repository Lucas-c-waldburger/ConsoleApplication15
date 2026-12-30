#include "ComponentSchemaInfo.h"
#include <cassert>
#include "../LuaNativeTypeIdUtils.h"
#include "../../core/commonObjects.h"

namespace lua {

void ComponentSchemaInfo::Clear()
{
	schemaNames.clear();
	schemaProxyTypeIds.clear();
	fieldNames.clear();
	fieldTypes.clear();
	rowIndices.clear();
}

void ComponentSchemaInfo::Reset()
{
	std::vector<std::string>{}.swap(schemaNames);
	std::vector<uint32_t>{}.swap(schemaProxyTypeIds);
	std::vector<std::vector<std::string>>{}.swap(fieldNames);
	std::vector<std::vector<uint32_t>>{}.swap(fieldTypes);
	std::vector<std::vector<uint32_t>>{}.swap(rowIndices);
}

size_t ComponentSchemaInfo::SchemaCount() const
{
	const auto sz = schemaNames.size();
	assert(sz == fieldNames.size());
	assert(sz == schemaProxyTypeIds.size());
	assert(sz == fieldTypes.size());
	assert(sz == rowIndices.size());

	return sz;
}

ComponentSchemaID ComponentSchemaInfo::NewSchema(std::string_view schemaName, size_t fieldCount)
{
	if (schemaNames.size() >= std::numeric_limits<ComponentSchemaID>::max() ||
		SchemaCount() >= std::tuple_size_v<detail::ComponentSchemaTypeProxies>)
	{
		return Null<ComponentSchemaID>();
	}

	const auto schemaId = static_cast<ComponentSchemaID>(schemaNames.size());

	schemaNames.emplace_back(schemaName);
	schemaProxyTypeIds.emplace_back(detail::assign_schema_type_proxy::kDispatch[schemaId]());
	auto& names = fieldNames.emplace_back();
	auto& types = fieldTypes.emplace_back();
	auto& indices = rowIndices.emplace_back();

	if (fieldCount > 0)
	{
		names.reserve(fieldCount);
		types.reserve(fieldCount);
		indices.reserve(fieldCount);
	}

	return schemaId;
}

ComponentSchemaID ComponentSchemaInfo::NewSchema(std::string_view schemaName, uint32_t proxyTypeId,
												 size_t fieldCount)
{
	if (schemaNames.size() >= std::numeric_limits<ComponentSchemaID>::max() ||
		SchemaCount() >= std::tuple_size_v<detail::ComponentSchemaTypeProxies>)
	{
		return Null<ComponentSchemaID>();
	}

	const auto schemaId = static_cast<ComponentSchemaID>(schemaNames.size());

	schemaNames.emplace_back(schemaName);
	schemaProxyTypeIds.emplace_back(proxyTypeId);
	auto& names = fieldNames.emplace_back();
	auto& types = fieldTypes.emplace_back();
	auto& indices = rowIndices.emplace_back();

	if (fieldCount > 0)
	{
		names.reserve(fieldCount);
		types.reserve(fieldCount);
		indices.reserve(fieldCount);
	}

	return schemaId;
}

size_t ComponentSchemaInfo::AddField(ComponentSchemaID schemaId, std::string_view fieldName,
									 uint32_t fieldType, uint32_t rowIndex)
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return Null<size_t>();
	}

	fieldNames[schemaIndex].emplace_back(fieldName);
	fieldTypes[schemaIndex].emplace_back(fieldType);
	rowIndices[schemaIndex].emplace_back(rowIndex);

	return fieldNames[schemaIndex].size() - 1;
}

size_t ComponentSchemaInfo::GetFieldCount(ComponentSchemaID schemaId) const
{
	const auto schemaIndex = static_cast<size_t>(schemaId);

	return (schemaIndex < SchemaCount()) ? fieldNames[schemaIndex].size() : 0;
}

size_t ComponentSchemaInfo::GetFieldStorageRowIndex(ComponentSchemaID schemaId, size_t fieldIdx) const
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return Null<size_t>();
	}

	const auto& schemaRowIndices = rowIndices[schemaIndex];

	return (fieldIdx < schemaRowIndices.size())
		? schemaRowIndices[fieldIdx]
		: Null<size_t>();
}

std::string_view ComponentSchemaInfo::GetFieldName(ComponentSchemaID schemaId, size_t fieldIdx) const
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return {};
	}

	const auto& schemaFieldNames = fieldNames[schemaIndex];

	return (fieldIdx < schemaFieldNames.size())
		? std::string_view{ schemaFieldNames[fieldIdx] }
	: std::string_view{};
}

uint32_t ComponentSchemaInfo::GetFieldType(ComponentSchemaID schemaId, size_t fieldIdx) const
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return kInvalidLuaTypeId;
	}

	assert(schemaIndex < fieldTypes.size());
	const auto& schemaFieldTypes = fieldTypes[schemaIndex];
	if (fieldIdx >= schemaFieldTypes.size())
	{
		return kInvalidLuaTypeId;
	}

	return schemaFieldTypes[fieldIdx];
}

ComponentSchemaID ComponentSchemaInfo::GetSchemaID(std::string_view schemaName) const
{
	for (size_t i = 0; i < schemaNames.size(); ++i)
	{
		if (schemaNames[i] == schemaName)
		{
			return static_cast<ComponentSchemaID>(i);
		}
	}
	return Null<ComponentSchemaID>();
}

size_t ComponentSchemaInfo::GetFieldGlobalIndex(ComponentSchemaID schemaId, std::string_view fieldName) const
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return Null<size_t>();
	}

	for (size_t i = 0; i < fieldNames[schemaIndex].size(); ++i)
	{
		if (fieldNames[schemaIndex][i] == fieldName)
		{
			return i;
		}
	}

	return Null<size_t>();
}

void ComponentSchemaInfo::ReserveSchemas(size_t count)
{
	schemaNames.reserve(count);
	schemaProxyTypeIds.reserve(count);
	fieldNames.reserve(count);
	fieldTypes.reserve(count);
	rowIndices.reserve(count);
}

void ComponentSchemaInfo::ReserveFields(ComponentSchemaID schemaId, size_t count)
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return;
	}

	fieldNames[schemaIndex].reserve(count);
	fieldTypes[schemaIndex].reserve(count);
	rowIndices[schemaIndex].reserve(count);
}

uint32_t ComponentSchemaInfo::GetSchemaProxyTypeID(ComponentSchemaID schemaId) const
{
	const auto schemaIndex = static_cast<size_t>(schemaId);
	if (schemaIndex >= SchemaCount())
	{
		return kInvalidLuaTypeId;
	}
	return schemaProxyTypeIds[schemaIndex];
}

} // lua