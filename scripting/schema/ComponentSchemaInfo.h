#pragma once
#include <vector>
#include <string>
#include <string_view>
#include "ComponentSchemaCommon.h"

namespace lua {

namespace detail {

struct ComponentSchemaTypeProxy0;
struct ComponentSchemaTypeProxy1;
struct ComponentSchemaTypeProxy2;
struct ComponentSchemaTypeProxy3;
struct ComponentSchemaTypeProxy4;
struct ComponentSchemaTypeProxy5;
struct ComponentSchemaTypeProxy6;
struct ComponentSchemaTypeProxy7;
struct ComponentSchemaTypeProxy8;
struct ComponentSchemaTypeProxy9;
struct ComponentSchemaTypeProxy10;

using ComponentSchemaTypeProxies = std::tuple<
	ComponentSchemaTypeProxy0,
	ComponentSchemaTypeProxy1,
	ComponentSchemaTypeProxy2,
	ComponentSchemaTypeProxy3,
	ComponentSchemaTypeProxy4,
	ComponentSchemaTypeProxy5,
	ComponentSchemaTypeProxy6,
	ComponentSchemaTypeProxy7,
	ComponentSchemaTypeProxy8,
	ComponentSchemaTypeProxy9,
	ComponentSchemaTypeProxy10
>;

template <typename ISeq> struct assign_schema_type_proxy_impl;
template <size_t...Is> struct assign_schema_type_proxy_impl<std::index_sequence<Is...>>
{
	template <size_t I> requires I < sizeof...(Is)
		static constexpr auto call() { return I; }

	using DispatchSig = uint32_t(*)();

	static constexpr DispatchSig kDispatch[] = { &call<Is>... };
};

using assign_schema_type_proxy = assign_schema_type_proxy_impl<
	std::make_index_sequence<std::tuple_size_v<ComponentSchemaTypeProxies>>
>;

} // detail

struct ComponentSchemaInfo
{
	std::vector<std::string> schemaNames;
	std::vector<uint32_t> schemaProxyTypeIds;
	std::vector<std::vector<std::string>> fieldNames;
	std::vector<std::vector<uint32_t>> fieldTypes;
	std::vector<std::vector<uint32_t>> rowIndices;

	void Clear();
	void Reset();

	size_t SchemaCount() const;

	ComponentSchemaID NewSchema(std::string_view schemaName, size_t fieldCount = 0);
	ComponentSchemaID NewSchema(std::string_view schemaName, uint32_t proxyTypeId, 
								size_t fieldCount = 0);

	size_t AddField(ComponentSchemaID schemaId, std::string_view fieldName,
					uint32_t fieldType, uint32_t rowIndex);

	size_t GetFieldCount(ComponentSchemaID schemaId) const;

	size_t GetFieldStorageRowIndex(ComponentSchemaID schemaId, size_t fieldIdx) const;

	std::string_view GetFieldName(ComponentSchemaID schemaId, size_t fieldIdx) const;

	uint32_t GetFieldType(ComponentSchemaID schemaId, size_t fieldIdx) const;

	ComponentSchemaID GetSchemaID(std::string_view schemaName) const;

	size_t GetFieldGlobalIndex(ComponentSchemaID schemaId, std::string_view fieldName) const;

	void ReserveSchemas(size_t count);
	void ReserveFields(ComponentSchemaID schemaId, size_t count);

	uint32_t GetSchemaProxyTypeID(ComponentSchemaID schemaId) const;
};

} // lua