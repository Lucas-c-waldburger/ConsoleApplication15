#pragma once
#include <string_view>
#include "TreeNode.h"

namespace lua {

struct NodeName
{
static constexpr std::string_view kFunctionCall = "function_call";
static constexpr std::string_view kAssignmentStatement = "assignment_statement";
static constexpr std::string_view kVariableDeclaration = "variable_declaration";
static constexpr std::string_view kVariableList = "variable_list";
static constexpr std::string_view kExpressionList = "expression_list";
static constexpr std::string_view kTableConstructor = "table_constructor";
static constexpr std::string_view kFunctionDeclaration = "function_declaration";
static constexpr std::string_view kFunctionDefinition = "function_definition";
static constexpr std::string_view kDotIndexExpression = "dot_index_expression";
static constexpr std::string_view kMethodIndexExpression = "method_index_expression";
static constexpr std::string_view kBracketIndexExpression = "bracket_index_expression";
static constexpr std::string_view kIdentifier = "identifier";
static constexpr std::string_view kArguments = "arguments";
static constexpr std::string_view kParameters = "parameters";
static constexpr std::string_view kField = "field";
static constexpr std::string_view kNumber = "number";
static constexpr std::string_view kBoolean = "boolean";
static constexpr std::string_view kString = "string";
static constexpr std::string_view kStringContent = "string_content";
static constexpr std::string_view kBlock = "block";
static constexpr std::string_view kChunk = "chunk";
static constexpr std::string_view kReturnStatement = "return_statement";
static constexpr std::string_view kTypedIdentifier = "typed_identifier";
static constexpr std::string_view kForStatement = "for_statement";
static constexpr std::string_view kWhileStatement = "while_statement";
static constexpr std::string_view kRepeatStatement = "repeat_statement";
static constexpr std::string_view kDoStatement = "do_statement";
static constexpr std::string_view kIfStatement = "if_statement";
static constexpr std::string_view kParenthesizedExpression = "parenthesized_expression";
static constexpr std::string_view kTrue = "true";
static constexpr std::string_view kFalse = "false";
static constexpr std::string_view kNil = "nil";
static constexpr std::string_view kLocal = "local";
static constexpr std::string_view kGlobal = "global";
static constexpr std::string_view kReturnType = "return_type";
static constexpr std::string_view kComponentDeclaration = "component_declaration";
static constexpr std::string_view kComponentField = "component_field";
static constexpr std::string_view kUnaryExpression = "unary_expression";
};

struct FieldIDReference
{
	TSFieldId name_;
	TSFieldId type_;
	TSFieldId default_;
	TSFieldId return_type_;
	TSFieldId parameters_;
	TSFieldId body_;

	static FieldIDReference Create(const TSLanguage* lang);
};



} // lua