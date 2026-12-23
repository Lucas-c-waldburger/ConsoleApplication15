#pragma once
#include "SourceLocation.h"
#include "TreeNode.h"
#include "../ParsedLuaUserTypeInfo.h"

namespace lua {

bool IsIndexExpressionNodeType(const std::string_view type);
bool IsIndexExpressionNode(const TreeNode& node);
bool IsListNode(const TreeNode& node);

enum class IndexExpressionType
{
	None,
	Dot,
	Method,
	Bracket
};

inline constexpr bool IsMemberKindFieldAccessed(LuaUsertypeMemberKind kind) noexcept
{
	return kind == LuaUsertypeMemberKind::Field ||
		   kind == LuaUsertypeMemberKind::Property ||
		   kind == LuaUsertypeMemberKind::Constructor;
}
inline constexpr bool IsMemberKindMethodAccessed(LuaUsertypeMemberKind kind) noexcept
{
	return kind == LuaUsertypeMemberKind::Method ||
		   kind == LuaUsertypeMemberKind::Overload;
}
inline constexpr bool IsMemberKindCallable(LuaUsertypeMemberKind kind) noexcept
{
	return kind == LuaUsertypeMemberKind::Method ||
		   kind == LuaUsertypeMemberKind::Overload ||
		   kind == LuaUsertypeMemberKind::Constructor;
}

} // lua