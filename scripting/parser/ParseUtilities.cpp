#include "ParseUtilities.h"
#include "NodeName.h"

namespace lua {

bool IsIndexExpressionNodeType(const std::string_view type)
{
	return type == NodeName::kDotIndexExpression ||
		type == NodeName::kMethodIndexExpression ||
		type == NodeName::kBracketIndexExpression;
}
bool IsIndexExpressionNode(const TreeNode& node)
{
	return IsIndexExpressionNodeType(node.GetType());
}
bool IsListNode(const TreeNode& node)
{
	return node.GetType() == NodeName::kVariableList ||
		   node.GetType() == NodeName::kExpressionList;
}

} // lua