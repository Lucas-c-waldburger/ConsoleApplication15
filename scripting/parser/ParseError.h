#pragma once
#include "SourceLocation.h"
#include "TreeCursor.h"
#include <string>
#include <string_view>
#include <vector>

namespace lua {

struct ParseError
{
	std::string message;
	SourceLocation location;
};

struct ParseErrors
{
	std::vector<ParseError> data;

	void AddError(SourceLocation location, std::string_view message)
	{
		data.emplace_back(std::string{ message }, location);
	}
	void AddError(const TreeNode& node, std::string_view message)
	{
		data.emplace_back(std::string{ message }, node.GetSourceLocation());
	}
	void AddError(const TreeCursor& cursor, std::string_view message)
	{
		data.emplace_back(std::string{ message }, cursor.CurrentNode().GetSourceLocation());
	}
};


} // lua