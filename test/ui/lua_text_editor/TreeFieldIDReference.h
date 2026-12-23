//#pragma once
//#include "TreeNode.h"
//
//#if IMGUI_ENABLED
//#include <array>
//
//namespace ui {
//
//struct FieldName
//{
//static constexpr std::string_view kName = "name";
//static constexpr std::string_view kTable = "table";
//static constexpr std::string_view kField = "field";
//static constexpr std::string_view kMethod = "method";
//static constexpr std::string_view kArguments = "arguments";
//static constexpr std::string_view kIdentifier = "identifier";
//static constexpr std::string_view kType = "type";
//static constexpr std::string_view kOperator = "operator";
//static constexpr std::string_view kOperand = "operand";
//static constexpr std::string_view kValue = "value";
//static constexpr std::string_view kParameters = "parameters";
//static constexpr std::string_view kBody = "body";
//static constexpr std::string_view kCondition = "condition";
//static constexpr std::string_view kConsequence = "consequence";
//static constexpr std::string_view kAlternative = "alternative";
//static constexpr std::string_view kClause = "clause";
//static constexpr std::string_view kStart = "start";
//static constexpr std::string_view kEnd = "end";
//static constexpr std::string_view kStep = "step";
//static constexpr std::string_view kLocalDeclaration = "local_declaration";
//static constexpr std::string_view kGlobalDeclaration = "global_declaration";
//static constexpr std::string_view kAttribute = "attribute";
//static constexpr std::string_view kContent = "content";
//static constexpr std::string_view kLeft = "left";
//static constexpr std::string_view kRight = "right";
//};
//
//struct FieldIDReference
//{
//	TSFieldId name_;
//	TSFieldId table_;
//	TSFieldId field_;
//	TSFieldId method_;
//	TSFieldId arguments_;
//	TSFieldId identifier_;
//	TSFieldId type_;
//	TSFieldId operator_;
//	TSFieldId operand_;
//	TSFieldId value_;
//	TSFieldId parameters_;
//	TSFieldId body_;
//	TSFieldId condition_;
//	TSFieldId consequence_;
//	TSFieldId alternative_;
//	TSFieldId clause_;
//	TSFieldId start_;
//	TSFieldId end_;
//	TSFieldId step_;
//	TSFieldId local_declaration_;
//	TSFieldId global_declaration_;
//	TSFieldId attribute_;
//	TSFieldId content_;
//	TSFieldId left_;
//	TSFieldId right_;
//
//	static const FieldIDReference Create(const TSLanguage* lang);
//};
//
//
//} // ui
//
//
//#endif