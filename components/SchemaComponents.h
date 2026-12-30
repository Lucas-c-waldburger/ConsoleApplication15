#pragma once
#include "ComponentConcepts.h"
#include "../user/SchemaComponentTypeList.h"

template <typename T>
concept SomeSchemaComponent = SomeTypeInList<std::remove_cvref_t<T>, SchemaComponentTypeList>;

template <SomeSchemaComponent T>
struct schema_component_traits
{
	static constexpr size_t index = index_of_v<T, SchemaComponentTypeList>;
};

struct SchemaComponent0 {};
struct SchemaComponent1 {};
struct SchemaComponent2 {};
struct SchemaComponent3 {};
struct SchemaComponent4 {};
struct SchemaComponent5 {};
struct SchemaComponent6 {};
struct SchemaComponent7 {};
struct SchemaComponent8 {};
struct SchemaComponent9 {};