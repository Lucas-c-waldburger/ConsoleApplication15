#pragma once
#include <sol/sol.hpp>
#include "ComponentSchemaCommon.h"
#include "../../core/commonObjects.h"

namespace lua {

class ComponentSchemaManager;

struct ComponentSchemaInstanceLuaObject
{
	ComponentSchemaInstanceID instanceId = Null<ComponentSchemaInstanceID>();
	ComponentSchemaManager* manager = nullptr;

	bool IsValid() const;
};


} // lua