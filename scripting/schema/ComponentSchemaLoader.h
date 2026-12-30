#pragma once
#include "../parser/ComponentSchemaParser.h"

class Error;
class ParsedLuaUserTypeInfo;

namespace lua {

class ComponentSchemaManager;

inline void LoadParsedComponentSchemasToStorage(
	std::vector<lua::ComponentSchemaParser::ParsedComponent>& parsed,
	ComponentSchemaManager& manager,
	const ParsedLuaUserTypeInfo& userTypes,
	std::vector<Error>& errors);

} // lua