#pragma once
#include "TreeNode.h"

#if IMGUI_ENABLED
#include <vector>

namespace ui {

struct TreeCursor
{
	TreeCursor() : cursor{}, source{} {}
	explicit TreeCursor(const TreeNode& treeNode) : 
		cursor(ts_tree_cursor_new(treeNode.node)), source(treeNode.source) {}
	TreeCursor(TSNode node, std::string_view src) :
		cursor(ts_tree_cursor_new(node)), source(src) {}
	~TreeCursor() { ts_tree_cursor_delete(&cursor); }
	TreeCursor(const TreeCursor& other) = delete;
	TreeCursor& operator=(const TreeCursor& other) = delete;
	TreeCursor(TreeCursor&& other) noexcept : 
		cursor(other.cursor), source(other.source), homeDepth(other.homeDepth)
	{
		other.cursor = {};
	}
	TreeCursor& operator=(TreeCursor&& other) noexcept
	{
		if (this == &other) { return *this; }

		cursor = other.cursor;
		source = other.source;
		homeDepth = other.homeDepth;
		other.cursor = {};
		return *this;
	}

	operator bool() const { return !source.empty(); }
	bool operator!() const { return source.empty(); }

	TSNode CurrentTSNode() const { return ts_tree_cursor_current_node(&cursor); }
	TreeNode CurrentNode() const { return TreeNode(ts_tree_cursor_current_node(&cursor), source); }
	std::string_view CurrentFieldName() const;
	uint32_t CurrentDescendentIndex() const;

	bool GoToFirstChild();
	bool GoToFirstChildForByte(size_t byte);
	bool GoToNextSibling() { return ts_tree_cursor_goto_next_sibling(&cursor); }
	bool GoToPrevSibling() { return ts_tree_cursor_goto_previous_sibling(&cursor); }
	bool GoToParent();
	bool GoToParent(size_t lvls);
	void Reset();
	bool GoToFirstNamedChild();
	bool GoToNextNamedSibling();
	bool GoToFirstChildWithField(std::string_view fieldName);
	bool GoToNextSiblingWithField(std::string_view fieldName);
	bool GoToChildAtByte(size_t byte);

	void SetHomeDepth() { homeDepth = 0; }
	bool GoToHomeDepth();

	TreeCursor Copy() const;
	TreeCursor Branch() const;

	TSTreeCursor cursor;
	std::string_view source;
	int homeDepth = 0;
};


} // ui

#endif