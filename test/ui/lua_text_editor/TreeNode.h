#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include <string_view>
#include <vector>
#include <format>
#include "LuaSourceParserCommon.h"
#include "../../core/FixedString.h"

#ifdef __cplusplus
extern "C" {
#endif
#include "../../../deps/tree-sitter-master/lib/include/tree_sitter/api.h"
    const TSLanguage* tree_sitter_lua();
#ifdef __cplusplus
}
#endif

namespace ui {

struct TreeNode
{
	TreeNode() : node{ 0 } {}
	TreeNode(TSNode node, std::string_view src) : node(node), source(src) {}

	operator TSNode& () { return node; }
	operator const TSNode& () const { return node; }

	operator bool() const { return !ts_node_is_null(node); }
	bool operator!() const { return ts_node_is_null(node); }

	bool operator==(const TreeNode& rhs) const { return ts_node_eq(node, rhs); }

	bool HasErrors() const { return ts_node_has_error(node); }
	bool IsMissing() const { return ts_node_is_missing(node); }
	bool IsNamed() const { return ts_node_is_named(node); }

	TreeNode GetChild(size_t index) const { return { ts_node_child(node, index), source }; }
	TreeNode GetNamedChild(size_t index) const { return { ts_node_named_child(node, index), source }; }
	TreeNode GetChildField(std::string_view fieldName) const
	{
		return { ts_node_child_by_field_name(node, fieldName.data(), fieldName.size()), source };
	}
	TreeNode GetChildField(TSFieldId fieldId) const
	{
		return { ts_node_child_by_field_id(node, fieldId), source };
	}
	
	TreeNode FindChild(std::string_view name) const;

	std::uintptr_t GetID() const { return reinterpret_cast<std::uintptr_t>(node.id); }

	std::vector<TreeNode> GatherChildren() const;
	std::vector<TreeNode> GatherChildren(std::string_view name) const;
	std::vector<TreeNode> GatherChildren(bool(*pred)(const TreeNode&)) const;

	std::vector<TreeNode> GatherNamedChildren() const;
	size_t GetChildCount() const { return ts_node_child_count(node); }
	size_t GetNamedChildCount() const { return ts_node_named_child_count(node); }

	std::string_view GetText() const;
	std::string_view GetType() const;
	TSSymbol GetSymbol() const;

	size_t GetStartPos() const { return ts_node_start_byte(node); }
	size_t GetEndPos() const { return ts_node_end_byte(node); }
	TSPoint GetStartPoint() const { return ts_node_start_point(node); }
	TSPoint GetEndPoint() const { return ts_node_end_point(node); }
	SourceLocation GetSourceLocation() const { return { GetStartPos(), GetEndPos() }; }

	TSNode node;
	std::string_view source;
};


} // ui

#endif