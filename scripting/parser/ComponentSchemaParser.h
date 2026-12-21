#pragma once
#include "NodeName.h"
#include "TreeCursor.h"
#include "ParseError.h"

namespace lua {

class ComponentSchemaParser
{
public:
	struct ParsedComponentField
	{
		std::string_view name;
		std::string_view type;
		std::string_view defaultValue;
	};

	struct ParsedComponent
	{
		std::string_view name;
		std::vector<ParsedComponentField> fields;
	};

	static std::vector<ParsedComponent> ParseComponentSchema(TreeCursor& cursor, const FieldIDReference& fieldIds, ParseErrors& errors);

private:
	static bool ParseComponentDeclaration(const TreeNode& node, ParsedComponent& component,
										  const FieldIDReference& fieldIds, ParseErrors& errors);
};


} // lua