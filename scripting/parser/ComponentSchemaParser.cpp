#include "ComponentSchemaParser.h"
#include <cassert>
#include <format>

namespace lua {

std::vector<ComponentSchemaParser::ParsedComponent> 
ComponentSchemaParser::ParseComponentSchema(TreeCursor& cursor, const FieldIDReference& fieldIds, ParseErrors& errors)
{
	if (!cursor.GoToFirstChild())
	{
		errors.AddError(cursor, "Failed to go to first child of root cursor");
		return {};
	}

	auto node = cursor.CurrentNode();

	std::vector<ComponentSchemaParser::ParsedComponent> result;
	result.reserve(node.GetNamedChildCount());

	do
	{
		node = cursor.CurrentNode();
		const auto type = node.GetType();

		if (type == NodeName::kComponentDeclaration)
		{
			ParsedComponent component{};

			if (ParseComponentDeclaration(node, component, fieldIds, errors))
			{
				result.emplace_back(std::move(component));
			}
		}
		else
		{
			errors.AddError(node, std::format(
				"Unexpected node type in component schema: '{}'", type));
		}

	} while (cursor.GoToNextSibling());

	return result;
}

bool ComponentSchemaParser::ParseComponentDeclaration(const TreeNode& node, ParsedComponent& component,
													  const FieldIDReference& fieldIds, ParseErrors& errors)
{
	assert(node.GetType() == NodeName::kComponentDeclaration);

	const auto nameNode = node.GetChildField(fieldIds.name_);
	if (!nameNode)
	{
		errors.AddError(node, "Component declaration missing 'name' field");
		return false;
	}

	component.name = nameNode.GetText();
	if (component.name.empty())
	{
		errors.AddError(nameNode, "Component name was empty");
		return false;
	}

	for (size_t i = 0; i < node.GetChildCount(); ++i)
	{
		const auto childNode = node.GetChild(i);
		if (childNode.GetType() != NodeName::kComponentField)
		{
			errors.AddError(childNode, std::format(
				"Unexpected child node in component declaration: '{}'", 
				childNode.GetType()));

			continue;
		}

		ParsedComponentField field{};

		const auto fieldNameNode = childNode.GetChildField(fieldIds.name_);
		if (!fieldNameNode)
		{
			errors.AddError(childNode, "Component field missing 'name' field");
			continue;
		}

		field.name = fieldNameNode.GetText();
		if (field.name.empty())
		{
			errors.AddError(fieldNameNode, "Component field name was empty");
			continue;
		}
		const auto fieldTypeNode = childNode.GetChildField(fieldIds.type_);
		if (!fieldTypeNode)
		{
			errors.AddError(childNode, "Component field missing 'type' field");
			continue;
		}
		field.type = fieldTypeNode.GetText();
		if (field.type.empty())
		{
			errors.AddError(fieldTypeNode, "Component field type was empty");
			continue;
		}

		if (const auto defaultNode = childNode.GetChildField(fieldIds.default_))
		{
			field.defaultValue = defaultNode.GetText();
		}

		component.fields.emplace_back(std::move(field));		
	}

	return true;
}

} // lua