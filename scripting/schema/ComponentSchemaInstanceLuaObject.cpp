#include "ComponentSchemaInstanceLuaObject.h"
#include "ComponentSchemaManager.h"

namespace lua {
	
bool ComponentSchemaInstanceLuaObject::IsValid() const
{
	return manager && manager->IsInstanceValid(instanceId);
}

} // lua