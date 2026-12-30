#pragma once
#include "UserConfig.h"
#include "../../core/TypeUtils.h"

struct SchemaComponent0;
struct SchemaComponent1;
struct SchemaComponent2;
struct SchemaComponent3;
struct SchemaComponent4;
struct SchemaComponent5;
struct SchemaComponent6;
struct SchemaComponent7;
struct SchemaComponent8;
struct SchemaComponent9;

using SchemaComponentTypeList = TypeList<
#if SCHEMA_COMPONENT_COUNT > 0
	SchemaComponent0,
#endif
#if SCHEMA_COMPONENT_COUNT > 1
	SchemaComponent1,
#endif
#if SCHEMA_COMPONENT_COUNT > 2
	SchemaComponent2,
#endif
#if SCHEMA_COMPONENT_COUNT > 3
	SchemaComponent3,
#endif
#if SCHEMA_COMPONENT_COUNT > 4
	SchemaComponent4,
#endif
#if SCHEMA_COMPONENT_COUNT > 5
	SchemaComponent5,
#endif
#if SCHEMA_COMPONENT_COUNT > 6
	SchemaComponent6,
#endif
#if SCHEMA_COMPONENT_COUNT > 7
	SchemaComponent7,
#endif
#if SCHEMA_COMPONENT_COUNT > 8
	SchemaComponent8,
#endif
#if SCHEMA_COMPONENT_COUNT > 9
	SchemaComponent9
#endif
>;