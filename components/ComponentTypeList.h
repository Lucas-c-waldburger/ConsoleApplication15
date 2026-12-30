#pragma once
#include "CoreComponentTypeList.h"
#include "../user/UserComponentTypeList.h"
#include "../user/SchemaComponentTypeList.h"

using ComponentTypeList = concat_type_lists_t<
	CoreComponentTypeList, 
	UserComponentTypeList, 
	SchemaComponentTypeList
>;

static_assert(ComponentTypeList::size <= 64, "Component bits cannot exceed 64");