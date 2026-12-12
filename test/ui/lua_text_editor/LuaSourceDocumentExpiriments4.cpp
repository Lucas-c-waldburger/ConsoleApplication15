//#include "LuaSourceDocumentExpiriments4.h"
//
//#if IMGUI_ENABLED
//#include "TreeCursor.h"
//#include <format>
//#include "LuaSourceDocumentExpiriments3.h"
//
//namespace ui {
//
//namespace {
//    
//bool IsSimpleValue(const Value& value) 
//{
//    return !value.type.Is<CompoundValueID>();
//}
//
//bool IsResolvedSimpleValue(const Value& value)
//{
//    return value.type && !value.type.Is<CompoundValueID>();
//}
//
//bool IsUnresolvedValue(const Value& value)
//{
//    return !value.type || (value.type.Is<SentinelTypeID>() &&
//        value.type.Get<SentinelTypeID>().value == kUnresolvedLuaTypeId);
//}
//
//bool IsValueResolved(const Value& value)
//{
//    return !value.type.Is<SentinelTypeID>() ||
//            value.type.Get<SentinelTypeID>().value != kUnresolvedLuaTypeId;
//}
//
//bool IsDeclarationNode(const TreeNode& node)
//{
//    const auto type = node.GetType();
//    return type == NodeName::kVariableDeclaration ||
//           type == NodeName::kFunctionDeclaration;
//}
//
//bool IsParsableIdentifiersNodeType(const std::string_view type)
//{
//    return type == NodeName::kIdentifier || IsIndexExpressionNodeType(type);
//}
//
//bool IsParsableIdentifiersNode(const TreeNode& node)
//{
//    return IsParsableIdentifiersNodeType(node.GetType());
//}
//
//bool NavigateToVariableDeclarationExpressionList(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kVariableDeclaration);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first child of variable_declaration node");
//
//        return false;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kAssignmentStatement)
//    {
//        return false;
//    }
//
//    do
//    {
//        node = cursor.CurrentNode();
//        if (node.GetType() == NodeName::kExpressionList)
//        {
//            return true;
//        }
//    } while (cursor.GoToNextNamedSibling());
//
//    cursor.GoToParent();
//
//    return false;
//}
//
//bool NavigateToFunctionBody(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    const auto type = node.GetType();
//    assert((type == NodeName::kFunctionDeclaration || type == NodeName::kFunctionDefinition));
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, std::format(
//            "failed to go to first child of {} node", node.GetType()));
//
//        return false;
//    }
//
//    do
//    {
//        if (cursor.CurrentNode().GetType() == NodeName::kBlock)
//        {
//            return true;
//        }
//    } while (cursor.GoToNextNamedSibling());
//
//    cursor.GoToParent();
//    
//    return false;
//}
//
//
//
//SourceLocation GetFunctionScopeLocation(const TreeNode& node)
//{
//    const auto type = node.GetType();
//    assert((type == NodeName::kFunctionDeclaration || type == NodeName::kFunctionDefinition));
//
//    SourceLocation defaultLoc{ node.GetEndPos(), node.GetEndPos() };
//
//    const auto paramsNode = node.GetChildField(ParseContext::fieldId.parameters_);
//    if (!paramsNode)
//    {
//        return defaultLoc;
//    }
//
//    const auto bodyNode = node.GetChildField(ParseContext::fieldId.body_);
//    if (!bodyNode)
//    {
//        return defaultLoc;
//    }
//
//    return { paramsNode.GetEndPos(), bodyNode.GetEndPos() };
//}
//
//struct AssignmentStatementNodes
//{
//    TreeNode variableList;
//    TreeNode expressionList;
//
//    operator bool() const { return variableList; }
//    bool operator!() const { return !(*this); }
//
//    static AssignmentStatementNodes
//    Gather(TreeCursor& cursor, ParseContext& ctx)
//    {
//        auto node = cursor.CurrentNode();
//        assert(node.GetType() == NodeName::kAssignmentStatement);
//
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node,
//                "failed to go to first child of assignment_statement node");
//
//            return {};
//        }
//
//        size_t depth = 1;
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kVariableList)
//        {
//            ctx.AddError(node, std::format(
//                "Expected variable_list node, got '{}'", node.GetType()));
//
//            cursor.GoToParent(depth);
//            return {};
//        }
//
//        AssignmentStatementNodes result{
//            .variableList = node
//        };
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(node, "failed to go to expression_list node after variable_list");
//
//            cursor.GoToParent(depth);
//            return result;
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kExpressionList)
//        {
//            ctx.AddError(node, std::format(
//                "Expected expression_list node, got {}", node.GetType()));
//
//            cursor.GoToParent(depth);
//            return result;
//        }
//
//        result.expressionList = node;
//
//        cursor.GoToParent(depth);
//
//        return result;
//    }
//};
//
//IndexExpressionType GetIndexExpressionType(const TreeNode& node)
//{
//    const auto type = node.GetType();
//    if (type == NodeName::kDotIndexExpression)
//    {
//        return IndexExpressionType::Dot;
//    }
//    if (type == NodeName::kMethodIndexExpression)
//    {
//        return IndexExpressionType::Method;
//    }
//    if (type == NodeName::kBracketIndexExpression)
//    {
//        return IndexExpressionType::Bracket;
//    }
//    
//    return IndexExpressionType::None;
//}
//
//struct ParsedFunctionDeclaration
//{
//    std::string_view identifier;
//    TreeNode parameters;
//    TreeNode body;
//
//    operator bool() const { return !identifier.empty(); }
//    bool operator!() const { return !(*this); }
//
//    static ParsedFunctionDeclaration Parse(const TreeNode& node)
//    {
//        const auto nameNode = node.GetChildField(ParseContext::fieldId.name_);
//        if (nameNode.GetType() != NodeName::kIdentifier)
//        {
//            return {};
//        }
//        
//        return {
//            .identifier = nameNode.GetText(),
//            .parameters = node.GetChildField(ParseContext::fieldId.parameters_),
//            .body = node.GetChildField(ParseContext::fieldId.body_)
//        };
//    }
//};
//
//struct TypedIdentifier
//{
//    std::string_view symbolName;
//    std::string_view typeName;
//    SourceLocation nameSpan;
//    SourceLocation typeSpan;
//
//    explicit operator bool() const noexcept { return !symbolName.empty() && nameSpan.end > nameSpan.start; }
//    bool operator!() const noexcept { return !(static_cast<bool>(*this)); }
//
//    bool HasType() const noexcept { return !typeName.empty() && typeSpan.end > typeSpan.start; }
//
//    static TypedIdentifier Parse(TreeCursor& cursor, ParseContext& ctx)
//    {
//        assert(cursor.CurrentNode().GetType() == NodeName::kTypedIdentifier);
//
//        TypedIdentifier result{};
//
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(cursor, "Failed to go to first child of typed_identifier node");
//
//            return result;
//        }
//
//        auto node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kIdentifier)
//        {
//            ctx.AddError(node, std::format("Expected first child of typed_identifier node "
//                "to be identifier, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        result.nameSpan = node.GetSourceLocation();
//
//        auto identText = node.GetText();
//        if (identText.empty())
//        {
//            ctx.AddError(node, "Identifier node text was empty");
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        result.symbolName = identText;
//        result.nameSpan = node.GetSourceLocation();
//
//        if (!cursor.GoToNextSibling())
//        {
//            cursor.GoToParent();
//            return result;
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetText() != ":")
//        {
//            ctx.AddError(node, std::format(
//                "Expected ':' node after identifier, got {}", node.GetText()));
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        result.typeSpan.start = node.GetStartPos();
//        result.typeSpan.end = result.typeSpan.start + 1;
//
//        if (!cursor.GoToNextSibling())
//        {
//            ctx.AddError(cursor, "failed to go to next sibling after ':' node");
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        node = cursor.CurrentNode();
//        result.typeSpan.end = node.GetEndPos();
//
//        if (node.GetType() != NodeName::kIdentifier)
//        {
//            ctx.AddError(node, std::format("Expected second child of typed_identifier node "
//                "to be identifier, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        auto typeText = node.GetText();
//        if (typeText.empty())
//        {
//            ctx.AddError(node, "identifier text was empty");
//        }
//        else
//        {
//            result.typeName = typeText;
//        }
//
//        cursor.GoToParent();
//        return result;
//    }
//};
//
//static bool ParseSymbolIdentifiersImpl(TreeCursor& cursor, 
//                                       SymbolIdentifiers& parsedIdentifiers,
//                                       ParseContext& ctx, bool wasInvoked)
//{
//    auto node = cursor.CurrentNode();
//    if (node.GetType() == NodeName::kIdentifier)
//    {
//        parsedIdentifiers.text.emplace_back(node.GetText());
//        parsedIdentifiers.locations.emplace_back(node.GetSourceLocation());
//        parsedIdentifiers.invocations.emplace_back(wasInvoked);
//    
//        return true;
//    }
//    else if (IsIndexExpressionNode(node))
//    {
//        const auto indexType = GetIndexExpressionType(node);
//    
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of index expression node");
//            return false;
//        }
//    
//        if (!ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, ctx, false))
//        {
//            cursor.GoToParent();
//            return false;
//        }
//    
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(cursor, "Failed to go to next sibling of index expression node");
//    
//            cursor.GoToParent();
//            return false;
//        }
//    
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kIdentifier)
//        {
//            ctx.AddError(node, std::format("Expected next sibling of index "
//                            "expression node to be identifier, got '{}'", node.GetType()));
//    
//            cursor.GoToParent();
//            return false;
//        }
//    
//        parsedIdentifiers.indexTypes.emplace_back(indexType);
//        parsedIdentifiers.text.emplace_back(node.GetText());
//        parsedIdentifiers.locations.emplace_back(node.GetSourceLocation());
//        parsedIdentifiers.invocations.emplace_back(wasInvoked);
//    
//        cursor.GoToParent();
//    
//        return true;
//    }
//    else if (node.GetType() == NodeName::kFunctionCall)
//    {
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of function_call node");
//            return false;
//        }
//    
//        const bool success = ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, ctx, true);
//    
//        cursor.GoToParent();
//    
//        return success;
//    }
//    
//    return false;
//}
//
//SymbolKind GetDeclarationSymbolKind(const TreeNode& node)
//{
//    const auto type = node.GetType();
//    assert((type == NodeName::kVariableDeclaration ||
//            type == NodeName::kFunctionDeclaration));
//
//    auto visNode = node.GetChild(0);
//
//    return (visNode && visNode.GetText() == kLocalName)
//        ? SymbolKind::Local
//        : SymbolKind::Global;
//}
//
//bool NodeEndsCurrentScope(const TreeNode& node, const ScopeTree& tree)
//{
//    return tree.current > 0 &&
//           tree.current < tree.locations.size() &&
//           node.GetStartPos() > tree.locations[tree.current].end;
//}
//
//bool IsScopeNode(const TreeNode& node)
//{
//    const auto type = node.GetType();
//
//    return type == NodeName::kChunk ||
//           type == NodeName::kBlock;
//}
//
//bool IsFunctionScopeNode(const TreeNode& node)
//{
//    const auto type = node.GetType();
//
//    return type == NodeName::kFunctionDeclaration ||
//           type == NodeName::kFunctionDefinition;
//}
//
//SourceLocation GetFunctionScopeLocation(const TreeNode& node)
//{
//    assert(IsFunctionScopeNode(node));
//
//    const auto paramsNode = node.GetChildField(ParseContext::fieldId.parameters_);
//
//    return {
//        (paramsNode) ? paramsNode.GetStartPos() : node.GetStartPos(),
//        node.GetEndPos()
//    };
//}
//
//bool ParseCompoundValueImpl(TreeCursor& cursor, CompoundValue& val, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kExpressionList);
//
//
//
//}
//
//CompoundValue ParseCompoundValue(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kExpressionList);
//
//    CompoundValue val{};
//
//    
//}
//
//// when eval table expressions, must recurse through any table field if it is also a table
//
//void ProcessExpressionListChildImpl(TreeCursor& cursor, SymbolID symId, 
//                                    ParseContext& ctx, std::vector<Value>& values)
//{
//    do
//    {
//        auto node = cursor.CurrentNode();
//        size_t innerDepth = 0;
//        assert(symId < ctx.symbols.size());
//
//        if (node.GetType() == NodeName::kParenthesizedExpression)
//        {
//            if (!cursor.GoToFirstNamedChild())
//            {
//                ctx.AddError(node, "failed to go to first named child of "
//                    "parenthesized_expression node");
//
//                return;
//            }
//
//            //ProcessExpressionList(cursor, curSymId, ctx);
//
//            cursor.GoToParent();
//        }
//
//        if (node.GetType() == NodeName::kTableConstructor)
//        {
//            ctx.AddTable(symId);
//        }
//        else if (node.GetType() == NodeName::kFunctionDefinition)
//        {
//
//        }
//
//        ++symId.value;
//
//    } while (cursor.GoToNextNamedSibling());
//}
//
////void AddFunctionDefinition(TreeCursor& cursor, SymbolID fnSymId, ParseContext& ctx)
////{
////    auto node = cursor.CurrentNode();
////    assert(node.GetType() == NodeName::kFunctionDefinition);
////
////    const auto fnDefLoc = node.GetSourceLocation();
////
////    if (!cursor.GoToFirstNamedChild())
////    {
////        ctx.AddError(node, "Failed to go to first child of function_definition node");
////
////        return;
////    }
////
////    size_t depth = 1;
////
////    node = cursor.CurrentNode();
////    if (node.GetType() != NodeName::kParameters)
////    {
////        ctx.AddError(node, std::format("Expected parameters node, got '{}'", node.GetType()));
////
////        cursor.GoToParent(depth);
////        return;
////    }
////
////    const SourceLocation fnScopeLoc{ node.GetStartPos(), fnDefLoc.end };
////    const auto fnScopeId = ctx.scopes.PushScope(fnScopeLoc);
////    ctx.AddFunction(fnSymId, fnScopeId);
////
////    if (node.GetNamedChildCount() > 0)
////    {
////        const auto paramsVisStart = node.GetEndPos();
////
////        if (cursor.GoToFirstNamedChild())
////        {
////            ++depth;
////            do
////            {
////                node = cursor.CurrentNode();
////                if (node.GetType() != NodeName::kTypedIdentifier)
////                {
////                    ctx.AddError(node, std::format(
////                        "Expected typed_identifier node, got '{}'", node.GetType()));
////
////                    continue;
////                }
////
////                auto typedIdent = TypedIdentifier::Parse(cursor, ctx);
////                if (!typedIdent)
////                {
////                    continue;
////                }
////
////                const auto paramSymId = ctx.AddSymbol(typedIdent.symbolName, typedIdent.nameSpan,
////                    node.GetSourceLocation(),
////                    SymbolKind::Parameter, paramsVisStart,
////                    typedIdent.typeName);
////
////                if (typedIdent.HasType())
////                {
////                    ctx.eraseSpans.emplace_back(typedIdent.typeSpan);
////                }
////
////            } while (cursor.GoToNextNamedSibling());
////
////            cursor.GoToParent();
////            --depth;
////        }
////        else
////        {
////            ctx.AddError(node, "failed to go to first named child of parameters node");
////        }
////    }
////
////    if (!cursor.GoToNextNamedSibling())
////    {
////        cursor.GoToParent(depth);
////
////        return;
////    }
////
////    node = cursor.CurrentNode();
////    if (node.GetType() == NodeName::kBlock)
////    {
////        BuildScopesAndGatherDeclarations(cursor, ctx);
////    }
////
////    cursor.GoToParent(depth);
////}
//
//
//void ResolveExpressionValueImpl(TreeCursor& cursor,
//                                ValueID resultValId, ParseContext& ctx, bool precedingFnCall)
//{
//    auto node = cursor.CurrentNode();
//    const auto type = node.GetType();
//
//    assert(resultValId < ctx.values.size());
//
//    //if (ctx.values[resultValId].type.Is<CompoundValueID>())
//    //{
//    //    const auto compoundValId = ctx.values[resultValId].type.Get<CompoundValueID>();
//    //    assert(compoundValId < ctx.compoundValues.size());
//
//    //    auto& compoundVal = ctx.compoundValues[compoundValId];
//
//    //    const auto nestedValId = ctx.AddValue();
//    //    compoundVal.values.emplace_back(nestedValId);
//
//    //    resultValId = nestedValId;
//    //}
//
//    if (type == NodeName::kParenthesizedExpression ||
//        type == NodeName::kFunctionCall)
//    {
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, std::format("failed to go to first child of {} node", type));
//
//            return;
//        }
//
//        ResolveExpressionValueImpl(cursor, resultValId, ctx, 
//                                   type == NodeName::kFunctionCall);
//
//        cursor.GoToParent();
//    }
//    else if (type == NodeName::kNumber)
//    {
//        ctx.values[resultValId].type = IDKey::Create<SentinelTypeID>(kNativeNumberLuaTypeId);
//    }
//    else if (type == NodeName::kString)
//    {
//        ctx.values[resultValId].type = IDKey::Create<SentinelTypeID>(kNativeStringLuaTypeId);
//    }
//    else if (type == NodeName::kTrue || type == NodeName::kFalse)
//    {
//        ctx.values[resultValId].type = IDKey::Create<SentinelTypeID>(kNativeBooleanLuaTypeId);
//    }
//    else if (type == NodeName::kNil)
//    {
//        ctx.values[resultValId].type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//    }
//    else if (IsParsableIdentifiersNodeType(type))
//    {
//        const auto symIdents = SymbolIdentifiers::Parse(cursor, ctx);
//        if (!symIdents)
//        {
//            return;
//        }
//
//        const auto refId = ctx.GetLastVisibleReferenceAndResolveFunctionCalls(
//            symIdents, ctx.scopes.current, node.GetStartPos());
//
//        if (refId >= ctx.references.size())
//        {
//            return;
//        }
//        
//        const auto& ref = ctx.references[refId];
//        assert(ref.value < ctx.values.size());
//        
//        ctx.values[resultValId].type = ctx.values[ref.value].type;
//    }
//    else if (type == NodeName::kFunctionDefinition)
//    {
//        auto it = ctx.tempData.functionDefinitionNodeIds.find(node.GetID());
//        if (it == ctx.tempData.functionDefinitionNodeIds.end())
//        {
//            return;
//        }
//
//        const auto fnId = it->second;
//        assert(fnId < ctx.functions.size());
//        const auto& fn = ctx.functions[it->second];
//        assert(fn.returnValue < ctx.values.size());
//        const auto& retVal = ctx.values[fn.returnValue];
//        if (!IsValueResolved(retVal))
//        {
//            // resolve references and return value of function
//        }
//
//        if (precedingFnCall)
//        {
//            ctx.AddGlobalSymbolReferencesForFunctionCall(fnId, ctx.scopes.current,
//                node.GetSourceLocation(), node.GetEndPos());
//
//            ctx.values[resultValId].type = ctx.values[fn.returnValue].type;
//        }
//        else
//        {
//            ctx.values[resultValId].type = IDKey::Create(fnId);
//        }
//    }
//}
//
////void ResolveDeclarationExpressionValue(TreeCursor& cursor, SymbolID symId, ParseContext& ctx)
////{
////    auto node = cursor.CurrentNode();
////    if (node.GetType() == NodeName::kFunctionDefinition)
////}
//
//void PreProcessDeclarationExpressionImpl(TreeCursor& cursor, IDKey curItem, size_t visFrom,
//                                         ParseContext& ctx)
//{
//    const auto type = cursor.CurrentNode().GetType();
//    if (type == NodeName::kParenthesizedExpression ||
//        type == NodeName::kFunctionCall)
//    {
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, std::format("failed to go to first child of {} node", type));
//
//            return;
//        }
//
//        PreProcessDeclarationExpressionImpl(cursor, curItem, visFrom, ctx);
//
//        cursor.GoToParent();
//    }
//    else if (type == NodeName::kTableConstructor)
//    {
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, "failed to go to first child of table_constructor node");
//
//            return;
//        }
//
//        const auto tblId = ctx.AddTable(curItem);
//
//        PreProcessDeclarationExpressionImpl(cursor, IDKey::Create(tblId), ctx);
//
//        cursor.GoToParent();
//    }
//    else if (type == NodeName::kField)
//    {
//        assert(curItem.Is<TableID>());
//
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, "failed to go to first child of field node");
//
//            return;
//        }
//
//        auto node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kIdentifier)
//        {
//            ctx.AddError(node, std::format(
//                "Expected identifier node, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return;
//        }
//
//
//    }
//
//}
//
//// may need to add "global" text to eraseSpans
//void AddVariableDeclarations(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kVariableDeclaration);
//
//    const auto declLoc = node.GetSourceLocation();
//    auto symKind = GetDeclarationSymbolKind(node);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first named child of variable_declaration node");
//
//        return;
//    }
//
//    size_t depth = 1;
//
//    node = cursor.CurrentNode();
//    if (node.GetType() == NodeName::kAssignmentStatement)
//    {
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "failed to go to first child of assignment_statement node");
//
//            cursor.GoToParent(depth);
//            return;
//        }
//        ++depth;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kVariableList)
//    {
//        ctx.AddError(node, std::format(
//            "Expected variable_list node, got '{}'", node.GetType()));
//
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first child of variable_list node");
//
//        cursor.GoToParent(depth);
//        return;
//    }
//    ++depth;
//
//    size_t curSymCount = ctx.symbols.size();
//    do
//    {
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kTypedIdentifier)
//        {
//            ctx.AddError(node, std::format(
//                "Expected typed_identifier node, got '{}'", node.GetType()));
//
//            continue;
//        }
//
//        auto typedIdentifier = TypedIdentifier::Parse(cursor, ctx);
//        if (!typedIdentifier)
//        {
//            continue;
//        }
//
//        ctx.AddSymbol(typedIdentifier.symbolName, typedIdentifier.nameSpan, 
//                      declLoc, symKind, declLoc.end, typedIdentifier.typeName);
//        ++curSymCount;
//
//        if (typedIdentifier.HasType())
//        {
//            ctx.eraseSpans.emplace_back(typedIdentifier.typeSpan);
//        }
//
//    } while (cursor.GoToNextNamedSibling());
//
//    if (curSymCount >= ctx.symbols.size())
//    {
//        // no symbols added
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    // check if any are tables
//    cursor.GoToParent();
//    --depth;
//
//    if (!cursor.GoToNextNamedSibling())
//    {
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kExpressionList)
//    {
//        ctx.AddError(node, std::format(
//            "Expected expression_list node, got '{}'", node.GetType()));
//
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    if (!cursor.GoToFirstChild())
//    {
//        ctx.AddError(node, "failed to go to first child of expression_list node");
//            
//        cursor.GoToParent(depth);
//        return;
//    }
//    ++depth;
//
//
//    const size_t maxSymCount = ctx.symbols.size();
//    bool hasSibling = true;
//    for (size_t i = curSymCount; i < maxSymCount; ++i)
//    {
//        SymbolID curSymId{i};
//        if (!hasSibling)
//        {
//            const auto symValId = ctx.GetDeclarationValue(curSymId);
//            assert(symValId < ctx.values.size());
//            ctx.values[symValId].type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//        }
//    }
//
//    // Fix with expression items
//    SymbolID curSymId{ curSymCount };
//    do
//    {
//        node = cursor.CurrentNode();
//        size_t innerDepth = 0;
//        assert(curSymId < ctx.symbols.size());
//
//        while (node.GetType() == NodeName::kParenthesizedExpression)
//        {
//            node = node.GetChild(0);
//        }
//
//        if (node.GetType() == NodeName::kTableConstructor)
//        {
//            ctx.AddTable(curSymId);
//        }
//        
//        ++curSymId.value;
//
//    } while (cursor.GoToNextNamedSibling());
//
//    cursor.GoToParent(depth);
//    return;
//}
//
//
//
//bool AddFunctionDeclaration(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kFunctionDeclaration);
//
//    const auto symKind = GetDeclarationSymbolKind(node);
//    const auto fnDeclLoc = node.GetSourceLocation();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first child of function_declaration node");
//
//        return true;
//    }
//
//    size_t depth = 1;
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kIdentifier)
//    {
//        cursor.GoToParent(depth);
//        return true; // probably table
//    }
//
//    const auto fnName = node.GetText();
//    if (fnName.empty())
//    {
//        ctx.AddError(node, "Function identifier text was empty");
//
//        cursor.GoToParent(depth);
//        return true;
//    }
//
//    const auto fnSymId = ctx.AddSymbol(fnName, node.GetSourceLocation(), fnDeclLoc, 
//                                       symKind, fnDeclLoc.end, {});
//
//    if (!cursor.GoToNextNamedSibling())
//    {
//        ctx.AddError(node, "Failed to go to next sibling on function_declaration child node");
//
//        cursor.GoToParent(depth);
//        return true;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kParameters)
//    {
//        ctx.AddError(node, std::format("Expected parameters node, got '{}'", node.GetType()));
//
//        cursor.GoToParent(depth);
//        return true;
//    }
//
//    const SourceLocation fnScopeLoc{ node.GetStartPos(), fnDeclLoc.end };
//    const auto fnScopeId = ctx.scopes.PushScope(fnScopeLoc);
//    ctx.AddFunction(fnSymId, fnScopeId);
//
//    if (node.GetNamedChildCount() > 0)
//    {
//        const auto paramsVisStart = node.GetEndPos();
//
//        if (cursor.GoToFirstNamedChild())
//        {
//            ++depth;
//            do
//            {
//                node = cursor.CurrentNode();
//                if (node.GetType() != NodeName::kTypedIdentifier)
//                {
//                    ctx.AddError(node, std::format(
//                        "Expected typed_identifier node, got '{}'", node.GetType()));
//
//                    continue;
//                }
//
//                auto typedIdent = TypedIdentifier::Parse(cursor, ctx);
//                if (!typedIdent)
//                {
//                    continue;
//                }
//
//                const auto paramSymId = ctx.AddSymbol(typedIdent.symbolName, typedIdent.nameSpan,
//                                                      node.GetSourceLocation(),
//                                                      SymbolKind::Parameter, paramsVisStart,
//                                                      typedIdent.typeName);
//
//                if (typedIdent.HasType())
//                {
//                    ctx.eraseSpans.emplace_back(typedIdent.typeSpan);
//                }
//
//            } while (cursor.GoToNextNamedSibling());
//             
//            cursor.GoToParent();
//            --depth;
//        }
//        else
//        {
//            ctx.AddError(node, "failed to go to first named child of parameters node");
//        }
//    }
//
//    if (!cursor.GoToNextNamedSibling())
//    {
//        cursor.GoToParent(depth);
//        return true;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() == NodeName::kBlock)
//    {
//        if (symKind == SymbolKind::Local) // has body, make fn symbol visible to its contents
//        {
//            ctx.symbols[fnSymId].declaration.visibility.visibleFrom = node.GetStartPos();
//        }
//
//        return false; // enter body as same function scope next pass
//    }
//
//    cursor.GoToParent(depth);
//
//    return true;
//}
//
//void AddAssignmentStatementReferences(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kAssignmentStatement);
//
//    const auto assignStmtLoc = node.GetSourceLocation();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first child of variable_list node");
//
//        return;
//    }
//
//    size_t depth = 1;
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kVariableList)
//    {
//        ctx.AddError(node, std::format(
//            "Expected variable_list node, got '{}'", node.GetType()));
//
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first child of variable_list node");
//
//        cursor.GoToParent(depth);
//        return;
//    }
//    ++depth;
//
//    do
//    {
//        const auto symIdents = SymbolIdentifiers::Parse(cursor, ctx);
//        if (!symIdents)
//        {
//            continue;
//        }
//
//        const auto byteOffset = cursor.CurrentNode().GetStartPos();
//        ReferenceSlotID refSlotId{};
//
//        if (symIdents.IsTable())
//        {
//            const auto tblId = ctx.FindTableForSymbolIdentifiers(symIdents, byteOffset);
//            if (!tblId)
//            {
//                continue;
//            }
//            assert(tblId < ctx.tables.size());
//
//            auto& tbl = ctx.tables[tblId];
//            const auto fieldName = symIdents.text.back();
//
//            auto it = tbl.fields.find(fieldName);
//
//            const auto fieldId = (it != tbl.fields.end())
//                ? it->second
//                : ctx.AddField(tblId, fieldName, symIdents.locations.back(), 
//                               assignStmtLoc, assignStmtLoc.end, ctx.scopes.current);
//
//            assert(fieldId < ctx.fields.size());
//            refSlotId = ctx.fields[fieldId].referenceSlot;
//        }
//        else
//        {
//            const auto symId = ctx.FindVisibleSymbol(symIdents.text.front(), 
//                                                     ctx.scopes.current, byteOffset);
//            if (!symId)
//            {
//                continue;
//            }
//            assert(symId < ctx.symbols.size());
//
//            refSlotId = ctx.symbols[symId].referenceSlot;
//        }
//
//        if (refSlotId >= ctx.references.size())
//        {
//            continue;
//        }
//
//    } while (cursor.GoToNextNamedSibling());
//}
//
//void ResolveVariableDeclarationReference(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kVariableDeclaration);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first named child of variable_declaration node");
//
//        return;
//    }
//
//    size_t depth = 1;
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kAssignmentStatement)
//    {
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    const auto assignStmtNodes = AssignmentStatementNodes::Gather(cursor, ctx);
//    if (!assignStmtNodes)
//    {
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    const auto symCount = assignStmtNodes.variableList.GetNamedChildCount();
//    if (symCount == 0)
//    {
//        ctx.AddError(node, "No child nodes for variable_list node");
//
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    if (assignStmtNodes.expressionList)
//    {
//        if (assignStmtNodes.expressionList.GetNamedChildCount() != symCount)
//        {
//            ctx.AddError(node, std::format("Mismatch between variable_list child "
//                "count ({}) and expression_list child count ({})",
//                symCount, assignStmtNodes.expressionList.GetNamedChildCount()));
//
//            cursor.GoToParent(depth);
//            return;
//        }
//
//        for (size_t i = 0; i < symCount; ++i)
//        {
//            const auto symId = ctx.tempData.GetNextDeclarationID();
//            assert(symId < ctx.symbols.size());
//
//            const auto symDeclVal = ctx.GetDeclarationValue(symId);
//            assert(symDeclVal < ctx.values.size());
//
//
//        }
//    }
//}
//
//} // unnamed
//
//size_t ScopeTree::Size() const
//{
//    const size_t sz = nodes.size();
//    assert(sz == locations.size());
//
//    return sz;
//}
//
//ScopeID ScopeTree::PushScope(SourceLocation scopeLoc)
//{
//    const ScopeID newId{ Size() };
//
//    if (current < Size())
//    {
//        assert(current < newId);
//        nodes[current].children.emplace_back(newId);
//    }
//
//    locations.emplace_back(scopeLoc);
//    declarations.emplace_back();
//
//    auto& scopeNode = nodes.emplace_back();
//    scopeNode.parent = current;
//
//    current = newId;
//
//    return newId;
//}
//
//bool ScopeTree::PopScope()
//{
//    if (current < Size() && nodes[current].parent < Size())
//    {
//        current = nodes[current].parent;
//        return true;
//    }
//    return false;
//}
//
//void ParseContext::AddError(const TreeNode& node, std::string_view msg)
//{
//    errors.emplace_back(std::string{ msg }, node.GetSourceLocation());
//}
//
//void ParseContext::AddError(const TreeCursor& cursor, std::string_view msg)
//{
//    AddError(cursor.CurrentNode(), msg);
//}
//
//SourceLocation ParseContext::GetSymbolVisibleRange(SymbolID symId) const
//{
//    if (symId >= symbols.size())
//    {
//        return {};
//    }
//
//    const auto& symDeclVis = symbols[symId].declaration.visibility;
//    assert(symDeclVis.scope < scopes.Size());
//
//    return { symDeclVis.visibleFrom, scopes.locations[symDeclVis.scope].end };
//}
//
//ReferenceID ParseContext::GetLastVisibleSymbolReference(std::string_view symName, 
//                                                        ScopeID curScope, size_t byteOffset) const
//{
//    while (curScope < scopes.Size())
//    {
//        const auto& decls = scopes.declarations[curScope];
//
//        for (size_t i = decls.size(); i-- > 0;)
//        {
//            assert(decls[i] < symbols.size());
//            const auto& sym = symbols[decls[i]];
//
//            if (sym.declaration.name != symName ||
//                sym.declaration.visibility.visibleFrom >= byteOffset)
//            {
//                continue;
//            }
//
//            assert(sym.referenceSlot < referenceSlots.size());
//            const auto& refSlot = referenceSlots[sym.referenceSlot];
//
//            for (size_t j = refSlot.size(); j-- > 0;)
//            {
//                const auto refId = refSlot[j];
//                assert(refId < references.size());
//
//                const auto& ref = references[refId];
//                if (ref.visibility.IsVisible(byteOffset, scopes))
//                {
//                    return refId;
//                }
//            }
//
//            return {};
//        }
//
//        curScope = scopes.nodes[curScope].parent;
//    }
//
//    return {};
//}
//
//ReferenceID ParseContext::GetLastVisibleReference(SymbolID symId, size_t byteOffset) const
//{
//    if (symId >= symbols.size())
//    {
//        return {};
//    }
//
//    const auto& sym = symbols[symId];
//    assert(sym.referenceSlot < referenceSlots.size());
//    const auto& refSlot = referenceSlots[sym.referenceSlot];
//
//    for (size_t i = refSlot.size(); i-- > 0;)
//    {
//        const auto refId = refSlot[i];
//        assert(refId < references.size());
//
//        const auto& ref = references[refId];
//        if (ref.visibility.IsVisible(byteOffset, scopes))
//        {
//            return refId;
//        }
//    }
//
//    return {};
//}
//
//ReferenceID ParseContext::GetLastVisibleReference(FieldID fieldId, size_t byteOffset) const
//{
//    if (fieldId >= fields.size())
//    {
//        return {};
//    }
//
//    const auto& field = fields[fieldId];
//    assert(field.referenceSlot < referenceSlots.size());
//    const auto& refSlot = referenceSlots[field.referenceSlot];
//
//    for (size_t i = refSlot.size(); i-- > 0;)
//    {
//        const auto refId = refSlot[i];
//        assert(refId < references.size());
//
//        const auto& ref = references[refId];
//        if (ref.visibility.IsVisible(byteOffset, scopes))
//        {
//            return refId;
//        }
//    }
//
//    return {};
//}
//
//ReferenceID ParseContext::GetReferenceAt(SymbolID symId, size_t byteOffset) const
//{
//    if (symId >= symbols.size())
//    {
//        return {};
//    }
//
//    const auto& sym = symbols[symId];
//    assert(sym.referenceSlot < referenceSlots.size());
//    const auto& refSlot = referenceSlots[sym.referenceSlot];
//
//    for (size_t i = refSlot.size(); i-- > 0;)
//    {
//        const auto refId = refSlot[i];
//        assert(refId < references.size());
//
//        const auto& ref = references[refId];
//        if (ref.visibility.location.start <= byteOffset &&
//            ref.visibility.location.end > byteOffset)
//        {
//            return refId;
//        }
//    }
//
//    return {};
//}
//
//SymbolID ParseContext::AddSymbol(std::string_view name, SourceLocation symLoc, SourceLocation declLoc, 
//                                 SymbolKind kind, size_t visibleFrom, std::string_view declType)
//{
//    const auto scope = (kind == SymbolKind::Global) ? kEnvScopeId : scopes.current;
//    const auto visibleFrom = (kind == SymbolKind::Global)
//        ? scopes.locations[kEnvScopeId].start
//        : visibleFrom;
//
//    const SymbolID newSymId{ symbols.size() };
//
//    const ReferenceSlotID newRefSlotId{ referenceSlots.size() };
//    auto& newRefSlot = referenceSlots.emplace_back();
//
//    const ReferenceID newRefId{ references.size() };
//    auto& newRef = references.emplace_back();
//    newRef.activity = Reference::Activity::Write;
//    newRef.visibility.location = declLoc;
//    newRef.visibility.scope = scope;
//    newRef.visibility.visibleFrom = visibleFrom;
//    
//    const ValueID newValId{ values.size() };
//    auto& newVal = values.emplace_back();
//    newVal.type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);
//
//    if (!declType.empty())
//    {
//        tempData.declaredTypes.emplace_back(declType, newSymId);
//    }
//
//    newRef.value = newValId;
//    newRefSlot.emplace_back(newRefId);
//
//    auto& newSym = symbols.emplace_back();
//    newSym.kind = kind;
//    newSym.referenceSlot = newRefSlotId;
//    newSym.declaration.name = name;
//    newSym.declaration.visibility.scope = scope;
//    newSym.declaration.visibility.location = symLoc;
//    newSym.declaration.visibility.visibleFrom = visibleFrom;
//
//    scopes.declarations[scope].emplace_back(newSymId);
//
//    return newSymId;
//}
//
//FunctionID ParseContext::AddFunction(SymbolID symId, ScopeID fnScopeId)
//{
//    const FunctionID newFnId{ functions.size() };
//
//    auto& newFn = functions.emplace_back();
//    newFn.innerScope = fnScopeId;
//    
//    const auto newRetValId = AddValue(IDKey::Create<SentinelTypeID>(kNilLuaTypeId));
//    newFn.returnValue = newRetValId;
//
//    const auto fnSymDeclValId = GetDeclarationValue(symId);
//    assert(fnSymDeclValId < values.size());
//
//    auto& fnSymDeclVal = values[fnSymDeclValId];
//    fnSymDeclVal.type = IDKey::Create(newFnId);
//
//    return newFnId;
//}
//
//FunctionID ParseContext::AddFunction(FieldID fieldId, ScopeID fnScopeId)
//{
//    const FunctionID newFnId{ functions.size() };
//
//    auto& newFn = functions.emplace_back();
//    newFn.innerScope = fnScopeId;
//
//    const auto newRetValId = AddValue(IDKey::Create<SentinelTypeID>(kNilLuaTypeId));
//    newFn.returnValue = newRetValId;
//
//    const auto fnSymDeclValId = GetDeclarationValue(fieldId);
//    assert(fnSymDeclValId < values.size());
//
//    auto& fnSymDeclVal = values[fnSymDeclValId];
//    fnSymDeclVal.type = IDKey::Create(newFnId);
//
//    return newFnId;
//}
//
//FunctionID ParseContext::AddFunction(IDKey idKey, ScopeID fnScopeId)
//{
//    if (idKey.Is<SymbolID>())
//    {
//        return AddFunction(idKey.Get<SymbolID>(), fnScopeId);
//    }
//    if (idKey.Is<FieldID>())
//    {
//        return AddFunction(idKey.Get<FieldID>(), fnScopeId);
//    }
//
//    return {};
//}
//
//TableID ParseContext::AddTable(SymbolID tblSymId)
//{
//    const TableID newTblId{ tables.size() };
//
//    tables.emplace_back();
//
//    const auto tblSymDeclValId = GetDeclarationValue(tblSymId);
//    assert(tblSymDeclValId < values.size());
//
//    auto& tblSymDeclVal = values[tblSymDeclValId];
//    tblSymDeclVal.type = IDKey::Create(newTblId);
//
//    return newTblId;
//}
//
//TableID ParseContext::AddTable(FieldID fieldId)
//{
//    const TableID newTblId{ tables.size() };
//
//    tables.emplace_back();
//
//    const auto fieldDeclValId = GetDeclarationValue(fieldId);
//    assert(fieldDeclValId < values.size());
//
//    auto& fieldDeclVal = values[fieldDeclValId];
//    fieldDeclVal.type = IDKey::Create(newTblId);
//
//    return newTblId;
//}
//
//TableID ParseContext::AddTable(IDKey idKey)
//{
//    if (idKey.Is<SymbolID>())
//    {
//        return AddTable(idKey.Get<SymbolID>());
//    }
//    if (idKey.Is<FieldID>())
//    {
//        return AddTable(idKey.Get<FieldID>());
//    }
//
//    return {};
//}
//
//FieldID ParseContext::AddField(TableID tblId, std::string_view name, SourceLocation fieldLoc,
//                               SourceLocation declLoc, size_t visibleFrom, ScopeID scope)
//{
//    if (tblId >= tables.size())
//    {
//        return {};
//    }
//
//    auto& tbl = tables[tblId];
//    if (tbl.fields.contains(name))
//    {
//        return {};
//    }
//    
//    FieldID newFieldId{ fields.size() };
//    tbl.fields[name] = newFieldId;
//
//    const ReferenceSlotID newRefSlotId{ referenceSlots.size() };
//    auto& newRefSlot = referenceSlots.emplace_back();
//
//    const ReferenceID newRefId{ references.size() };
//    auto& newRef = references.emplace_back();
//    newRef.activity = Reference::Activity::Write;
//    newRef.visibility.location = declLoc;
//    newRef.visibility.visibleFrom = visibleFrom;
//    newRef.visibility.scope = scope;
//
//    const ValueID newValId{ values.size() };
//    auto& newVal = values.emplace_back();
//    newVal.type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);
//
//    newRef.value = newValId;
//    newRefSlot.emplace_back(newRefId);
//
//    auto& newField = fields.emplace_back();
//    newField.name = name;
//    newField.location = fieldLoc;
//
//    return newFieldId;
//}
//
//ReferenceID ParseContext::AddReference(SymbolID symId, Visibility vis, 
//                                       Reference::Activity activity, ValueID valId)
//{
//    if (symId >= symbols.size() || valId >= values.size())
//    {
//        return {};
//    }
//
//    const auto& sym = symbols[symId];
//    assert(sym.referenceSlot < referenceSlots.size());
//    auto& refIds = referenceSlots[sym.referenceSlot];
//
//    const ReferenceID newRefId{ references.size() };
//    auto& newRef = references.emplace_back();
//    newRef.visibility = std::move(vis);
//    newRef.activity = activity;
//    newRef.value = valId;
//
//    return newRefId;
//}
//
//const std::vector<ReferenceID>& ParseContext::GetSymbolReferenceIDs(SymbolID symId) const
//{
//    if (symId >= symbols.size())
//    {
//        return Null<std::vector<ReferenceID>>();
//    }
//
//    auto& sym = symbols[symId];
//    assert(sym.referenceSlot < referenceSlots.size());
//
//    return referenceSlots[sym.referenceSlot];
//}
//
//ReferenceID ParseContext::GetDeclarationReference(SymbolID symId) const
//{
//    if (symId >= symbols.size())
//    {
//        return {};
//    }
//
//    auto& sym = symbols[symId];
//    assert(sym.referenceSlot < referenceSlots.size());
//
//    const auto& refs = referenceSlots[sym.referenceSlot];
//    assert(!refs.empty());
//
//    return refs.front();
//}
//
//ReferenceID ParseContext::GetDeclarationReference(FieldID fieldId) const
//{
//    if (fieldId >= fields.size())
//    {
//        return {};
//    }
//
//    auto& field = fields[fieldId];
//    assert(field.referenceSlot < referenceSlots.size());
//
//    const auto& refs = referenceSlots[field.referenceSlot];
//    assert(!refs.empty());
//
//    return refs.front();
//}
//
//ValueID ParseContext::GetDeclarationValue(SymbolID symId) const
//{
//    const auto declRefId = GetDeclarationReference(symId);
//    if (!declRefId)
//    {
//        return {};
//    }
//
//    assert(declRefId < references.size());
//    const auto& declRef = references[declRefId];
//    assert(declRef.value < values.size());
//
//    return declRef.value;
//}
//
//ValueID ParseContext::GetDeclarationValue(FieldID fieldId) const
//{
//    const auto declRefId = GetDeclarationReference(fieldId);
//    if (!declRefId)
//    {
//        return {};
//    }
//
//    assert(declRefId < references.size());
//    const auto& declRef = references[declRefId];
//    assert(declRef.value < values.size());
//
//    return declRef.value;
//}
//
//ValueID ParseContext::GetDeclarationValue(IDKey idKey) const
//{
//    if (idKey.Is<SymbolID>())
//    {
//        return GetDeclarationValue(idKey.Get<SymbolID>());
//    }
//    if (idKey.Is<FieldID>())
//    {
//        return GetDeclarationValue(idKey.Get<FieldID>());
//    }
//
//    return {};
//}
//
//FunctionID ParseContext::FindFunctionForScope(ScopeID scopeId) const
//{
//    for (size_t i = 0; i < functions.size(); ++i)
//    {
//        FunctionID fnId{ i };
//        if (functions[fnId].innerScope == scopeId)
//        {
//            return fnId;
//        }
//    }
//    return {};
//}
//
////bool ParseContext::NavigateToSymbolDeclarationRhs(TreeCursor& cursor, SymbolID symId) const
////{
////    if (symId >= symbols.size())
////    {
////        return false;
////    }
////
////    const auto& sym = symbols[symId];
////
////
////}
//
//TableID ParseContext::FindTableForSymbolIdentifiers(const SymbolIdentifiers& identifiers,
//                                                    size_t byteOffset) const
//{
//    assert(identifiers.text.size() >= 2);
//    assert(scopes.current < scopes.Size());
//
//    const auto tblName = identifiers.text[0];
//
//    auto tblId = FindVisibleTable(tblName, scopes.current, byteOffset);
//
//    for (size_t i = 1; i < identifiers.text.size() - 1; ++i)
//    {
//        if (!tblId)
//        {
//            return {};
//        }
//
//        const auto& tbl = tables[tblId];
//        const auto fieldName = identifiers.text[i];
//
//        auto it = tbl.fields.find(fieldName);
//        if (it == tbl.fields.end())
//        {
//            return {};
//        }
//
//        const auto fieldId = it->second;
//        assert(fieldId < fields.size());
//
//        const auto visRefId = GetLastVisibleReference(fieldId, byteOffset);
//        if (!visRefId)
//        {
//            return {};
//        }
//
//        assert(visRefId < references.size());
//        const auto& visRef = references[visRefId];
//
//        assert(visRef.value < values.size());
//        const auto& value = values[visRef.value];
//
//        if (!value.type.Is<TableID>())
//        {
//            return {};
//        }
//
//        tblId = value.type.Get<TableID>();
//    }
//
//    return tblId;
//}
//
//ReferenceID ParseContext::GetLastVisibleReference(const SymbolIdentifiers& identifiers,
//                                                  ScopeID curScope, size_t byteOffset) const
//{
//    assert(curScope < scopes.Size());
//
//    if (identifiers.text.empty())
//    {
//        return {};
//    }
//    if (identifiers.text.size() == 1)
//    {
//        return GetLastVisibleSymbolReference(identifiers.text.front(), curScope, byteOffset);
//    }
//
//    auto tblId = FindVisibleTable(identifiers.text.front(), curScope, byteOffset);
//    ReferenceID visRefId{};
//
//    for (size_t i = 1; i < identifiers.text.size(); ++i)
//    {
//        if (!tblId)
//        {
//            return {};
//        }
//
//        const auto& tbl = tables[tblId];
//        const auto fieldName = identifiers.text[i];
//
//        auto it = tbl.fields.find(fieldName);
//        if (it == tbl.fields.end())
//        {
//            return {};
//        }
//
//        const auto fieldId = it->second;
//        assert(fieldId < fields.size());
//
//        visRefId = GetLastVisibleReference(fieldId, byteOffset);
//        if (!visRefId)
//        {
//            return {};
//        }
//
//        assert(visRefId < references.size());
//        const auto& visRef = references[visRefId];
//
//        assert(visRef.value < values.size());
//        const auto& value = values[visRef.value];
//
//        tblId = (value.type.Is<TableID>()) ? value.type.Get<TableID>() : TableID{};
//    }
//
//    return visRefId;
//}
//
//bool ParseContext::SymbolDeclarationInsideScope(SymbolID symId, ScopeID scopeId) const
//{
//    if (symId >= symbols.size() || scopeId >= scopes.Size())
//    {
//        return false;
//    }
//
//    /*const auto scopeLoc = scopes.locations[scopeId];
//
//    const auto& sym = symbols[symId];
//    if (sym.kind == SymbolKind::Global)
//    {
//
//
//        for (const auto envSymId : scopes.declarations[kEnvScopeId])
//        {
//            assert(envSymId < symbols.size());
//            const auto& envSym = symbols[envSymId];
//
//            if (envSym.declaration.visibility.location.Inside(scopeLoc))
//            {
//                const auto lastRef = GetLastVisibleReference(envSymId, fnCallLoc.start);
//                if (lastRef < references.size())
//                {
//                    assert(references[lastRef].value < values.size());
//                    const auto newValId = AddValue();
//                    assert(newValId < values.size());
//                    values[newValId] = values[references[lastRef].value];
//                }
//            }
//        }
//    }
//    else
//    {
//        
//    }*/
//}
//
//void ParseContext::AddGlobalSymbolReferencesForFunctionCall(FunctionID fnId, ScopeID curScope,
//                                                            SourceLocation fnCallLoc, size_t visFrom)
//{
//    if (fnId >= functions.size() || curScope >= scopes.Size())
//    {
//        return;
//    }
//
//    const auto& fn = functions[fnId];
//    assert(fn.innerScope < scopes.Size());
//    const auto innerFnScopeLoc = scopes.locations[fn.innerScope];
//
//    const auto curScopeLoc = scopes.locations[curScope];
//    assert(visFrom < curScopeLoc.end);
//
//    for (const auto envSymId : scopes.declarations[kEnvScopeId])
//    {
//        assert(envSymId < symbols.size());
//        const auto& envSym = symbols[envSymId];
//
//        if (envSym.kind != SymbolKind::Global)
//        {
//            continue;
//        }
//
//        const auto declRefId = GetDeclarationReference(envSymId);
//        assert(declRefId < references.size());
//        const auto& declRef = references[declRefId];
//        if (declRef.visibility.scope != fn.innerScope)
//        {
//            continue;
//        }
//
//        auto lastRefId = GetLastVisibleReference(envSymId, fnCallLoc.start);
//        assert(lastRefId < references.size());
//        if (lastRefId == declRefId)
//        {
//            // last visible reference from where we are at call site is the initial env decl,
//            // meaning the function containing it was either never invoked OR the only activity
//            // on the symbol in the declaring function was just that decl. Confirm by trying to 
//            // find the last state of the symbol at the end of that function to determine value
//            assert(innerFnScopeLoc.start + 1 < innerFnScopeLoc.end);
//
//            lastRefId = GetLastVisibleReference(envSymId, innerFnScopeLoc.end - 1);
//        }
//
//        assert(lastRefId < references.size());
//        const auto& lastRef = references[lastRefId];
//        assert(lastRef.value < values.size());
//
//        const auto newValId = AddValue();
//        assert(newValId < values.size());
//        values[newValId] = values[lastRef.value];
//
//        [[maybe_unused]] const auto newRefId = AddReference(envSymId,
//            { .location = fnCallLoc, .scope = curScope, .visibleFrom = visFrom },
//            Reference::Activity::Read, newValId);
//
//        assert(newRefId < references.size());
//    }
//}
//
//ReferenceID ParseContext::GetLastVisibleReferenceAndResolveFunctionCalls(
//    const SymbolIdentifiers& identifiers, ScopeID curScope, size_t byteOffset)
//{
//    assert(curScope < scopes.Size());
//
//    if (identifiers.text.empty())
//    {
//        return {};
//    }
//
//    assert(identifiers.text.size() == identifiers.locations.size());
//    assert(identifiers.text.size() == identifiers.invocations.size());
//    assert(identifiers.indexTypes.size() == identifiers.text.size() - 1);
//
//    const auto identsEndLoc = identifiers.locations.back().end;
//
//    if (identifiers.text.size() == 1)
//    {
//        const auto lastRefId = 
//            GetLastVisibleSymbolReference(identifiers.text.front(), curScope, byteOffset);
//        if (lastRefId >= references.size())
//        {
//            return lastRefId;
//        }
//
//        assert(references[lastRefId].value < values.size());
//        const auto& val = values[references[lastRefId].value];
//        if (identifiers.invocations.front() && val.type.Is<FunctionID>())
//        {
//            const auto fnId = val.type.Get<FunctionID>();
//            assert(fnId < functions.size());
//
//            AddGlobalSymbolReferencesForFunctionCall(fnId, curScope,
//                identifiers.locations.front(), identsEndLoc);
//        }
//
//        if (lastRefId < references.size() && identifiers.invocations.front())
//        {
//            assert(references[lastRefId].value < values.size());
//            const auto& val = values[references[lastRefId].value];
//            if (val.type.Is<FunctionID>())
//            {
//                const auto fnId = val.type.Get<FunctionID>();
//                assert(fnId < functions.size());
//
//                AddGlobalSymbolReferencesForFunctionCall(fnId, curScope,
//                    identifiers.locations.front(), identsEndLoc);
//            }
//        }
//
//        return lastRefId;
//    }
//
//    auto tblId = FindVisibleTable(identifiers.text.front(), curScope, byteOffset);
//    ReferenceID visRefId{};
//
//    for (size_t i = 1; i < identifiers.text.size(); ++i)
//    {
//        if (tblId >= tables.size())
//        {
//            return {};
//        }
//
//        const auto& tbl = tables[tblId];
//        const auto fieldName = identifiers.text[i];
//
//        auto it = tbl.fields.find(fieldName);
//        if (it == tbl.fields.end())
//        {
//            return {};
//        }
//
//        const auto fieldId = it->second;
//        assert(fieldId < fields.size());
//
//        visRefId = GetLastVisibleReference(fieldId, byteOffset);
//        if (!visRefId)
//        {
//            return {};
//        }
//
//        assert(visRefId < references.size());
//        const auto& visRef = references[visRefId];
//
//        assert(visRef.value < values.size());
//        const auto& value = values[visRef.value];
//
//        tblId = {};
//        if (value.type.Is<TableID>())
//        {
//            tblId = value.type.Get<TableID>();
//        }
//        else if (identifiers.invocations[i] && value.type.Is<FunctionID>())
//        {
//            const auto fnId = value.type.Get<FunctionID>();
//            assert(fnId < functions.size());
//
//            AddGlobalSymbolReferencesForFunctionCall(fnId, curScope,
//                identifiers.locations[i], identsEndLoc);
//
//            const auto& fn = functions[fnId];
//            if (fn.returnValue < values.size())
//            {
//                const auto& retVal = values[fn.returnValue];
//                if (retVal.type.Is<TableID>())
//                {
//                    tblId = retVal.type.Get<TableID>();
//                }
//            }
//        }
//    }
//
//    return visRefId;
//}
//
//ValueID ParseContext::AddFunctionReturnValue(TreeCursor& cursor, ScopeID curScope)
//{
//    if (curScope >= scopes.Size())
//    {
//        return {};
//    }
//
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kReturnStatement);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        AddError(node, "Failed to go to first child of return_statement node");
//
//        return {};
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kExpressionList)
//    {
//        AddError(node, std::format("Expected expression_list node, got '{}'", node.GetType()));
//
//        cursor.GoToParent();
//        return {};
//    }
//
//    const auto retValId = GetResolvedExpressionListValue(cursor, *this);
//    assert(retValId < values.size());
//
//    if (curScope == kEnvScopeId)
//    {
//        if (scriptReturnValue >= values.size() || IsUnresolvedValue(values[scriptReturnValue]))
//        {
//            scriptReturnValue = retValId;
//        }
//        else 
//        {
//            if (IsResolvedSimpleValue(values[scriptReturnValue]))
//            {
//                ConvertSimpleValueToCompound(scriptReturnValue);
//            }
//
//            assert(IsCompoundValue(scriptReturnValue));
//
//            const auto compoundValId = values[scriptReturnValue].type.Get<CompoundValueID>();
//            assert(compoundValId < compoundValues.size());
//
//            compoundValues[compoundValId].values.emplace_back(retValId);
//        }
//    }
//    else
//    {
//        for (auto& fn : functions)
//        {
//            if (fn.innerScope != curScope)
//            {
//                continue;
//            }
//
//
//        }
//
//        if (recipientValId >= values.size())
//        {
//            // error
//
//        }
//    }
//}
//
//ValueID ParseContext::AddValue()
//{
//    ValueID newValId{ values.size() };
//
//    values.emplace_back();
//
//    return newValId;
//}
//
//ValueID ParseContext::AddValue(IDKey idKey)
//{
//    ValueID newValId{ values.size() };
//    auto& newVal = values.emplace_back();
//    newVal.type = idKey;
//
//    return newValId;
//}
//
//CompoundValueID ParseContext::AddCompoundValue()
//{
//    CompoundValueID newCompoundValId{ compoundValues.size() };
//
//    compoundValues.emplace_back();
//
//    return newCompoundValId;
//}
//
//bool ParseContext::SetValueID(ValueID& recipient, ValueID assignValId)
//{
//    //if (assignValId >= values.size())
//    //{
//    //    return false;
//    //}
//
//    //if (values[valId].type.Is<CompoundValueID>())
//    //{
//    //    const auto compoundValId = values[valId].type.Get<CompoundValueID>();
//    //    assert(compoundValId < compoundValues.size());
//
//    //    const auto newValId = AddValue(type);
//    //    compoundValues[compoundValId].values.emplace_back(newValId);
//    //}
//    //else
//    //{
//    //    values[valId].type = type;
//    //}
//}
//
//bool ParseContext::SetValueType(ValueID valId, IDKey type)
//{
//    if (valId >= values.size())
//    {
//        return false;
//    }
//
//    if (values[valId].type.Is<CompoundValueID>())
//    {
//        const auto compoundValId = values[valId].type.Get<CompoundValueID>();
//        assert(compoundValId < compoundValues.size());
//
//        const auto newValId = AddValue(type);
//        compoundValues[compoundValId].values.emplace_back(newValId);
//    }
//    else
//    {
//        values[valId].type = type;
//    }
//
//    return true;
//}
//
//bool ParseContext::IsCompoundValue(ValueID valId) const
//{
//    return valId < values.size() && values[valId].type.Is<CompoundValueID>();
//}
//
//bool ParseContext::ConvertSimpleValueToCompound(ValueID valId)
//{
//    if (valId >= values.size() || values[valId].type.Is<CompoundValueID>())
//    {
//        return false;
//    }
//
//    const auto newCompoundValId = AddCompoundValue();
//
//    if (!values[valId].type.Is<SentinelTypeID>() ||
//        values[valId].type.Get<SentinelTypeID>().value != kUnresolvedLuaTypeId)
//    {
//        const auto transferValId = AddValue(values[valId].type);
//        compoundValues[newCompoundValId].values.emplace_back(transferValId);
//    }
//        
//    values[valId].type = IDKey::Create(newCompoundValId);
//
//    return true;
//}
//
//SymbolID ParseContext::FindVisibleSymbol(std::string_view symName, ScopeID curScope, 
//                                         size_t byteOffset) const
//{
//    while (curScope < scopes.Size())
//    {
//        const auto& decls = scopes.declarations[curScope];
//
//        for (size_t i = decls.size(); i-- > 0;)
//        {
//            assert(decls[i] < symbols.size());
//            const auto& sym = symbols[decls[i]];
//
//            if (sym.declaration.name == symName &&
//                sym.declaration.visibility.visibleFrom < byteOffset)
//            {
//                return decls[i];
//            }
//        }
//
//        curScope = scopes.nodes[curScope].parent;
//    }
//
//    return {};
//}
//
//TableID ParseContext::FindVisibleTable(std::string_view tableName, ScopeID curScope, 
//                                       size_t byteOffset) const
//{
//    while (curScope < scopes.Size())
//    {
//        const auto& decls = scopes.declarations[curScope];
//
//        for (size_t i = decls.size(); i-- > 0;)
//        {
//            const auto symId = decls[i];
//            assert(symId < symbols.size());
//            const auto& sym = symbols[symId];
//
//            if (sym.declaration.name == tableName &&
//                sym.declaration.visibility.visibleFrom < byteOffset)
//            {
//                const auto visRefId = GetLastVisibleReference(symId, byteOffset);
//                if (!visRefId)
//                {
//                    continue;
//                }
//
//                assert(visRefId < references.size());
//                const auto& visRef = references[visRefId];
//
//                assert(visRef.value < values.size());
//                const auto& value = values[visRef.value];
//
//                if (value.type.Is<TableID>())
//                {
//                    return value.type.Get<TableID>();
//                }
//            }
//        }
//
//        curScope = scopes.nodes[curScope].parent;
//    }
//
//    return {};
//}
//
//static SymbolIdentifiers Parse(TreeCursor& cursor, ParseContext& ctx)
//{
//    SymbolIdentifiers parsedIdentifiers{};
//
//    if (!ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, ctx, false))
//    {
//        parsedIdentifiers.text.clear();
//        parsedIdentifiers.indexTypes.clear();
//    }
//
//    return parsedIdentifiers;
//}
//
//ParseContext ParseContext::Create(const TSLanguage* lang)
//{
//    fieldId = FieldIDReference::Create(lang);
//
//    return {};
//}
//
//void BuildScopesAndGatherDeclarations(TreeCursor& cursor, ParseContext& ctx)
//{
//    do
//    {
//        auto node = cursor.CurrentNode();
//
//        while (NodeEndsCurrentScope(node, ctx.scopes))
//        {
//            ctx.scopes.PopScope();
//        }
//
//        if (IsScopeNode(node))
//        {
//            ctx.scopes.PushScope(node.GetSourceLocation());
//        }
//
//        bool handled = false;
//
//        const auto type = node.GetType();
//        if (type == NodeName::kVariableDeclaration)
//        {
//            AddVariableDeclarations(cursor, ctx);
//            handled = true;
//        }
//        else if (type == NodeName::kFunctionDeclaration)
//        {
//            handled = AddFunctionDeclaration(cursor, ctx);
//        }
//
//        if (!handled && cursor.GoToFirstChild())
//        {
//            BuildScopesAndGatherDeclarations(cursor, ctx);
//
//            cursor.GoToParent();
//        }
//
//    } while (cursor.GoToNextNamedSibling());
//
//    ctx.scopes.current = kEnvScopeId;
//}
//
//void ResolveReferences(TreeCursor& cursor, ParseContext& ctx)
//{
//    do
//    {
//        auto node = cursor.CurrentNode();
//
//        while (NodeEndsCurrentScope(node, ctx.scopes))
//        {
//            --ctx.scopes.current.value;
//        }
//
//        if (IsScopeNode(node))
//        {
//            ++ctx.scopes.current.value;
//        }
//
//        bool handled = false;
//
//        const auto type = node.GetType();
//        if (type == NodeName::kVariableDeclaration)
//        {
//            AddVariableDeclarations(cursor, ctx);
//            handled = true;
//        }
//        else if (type == NodeName::kFunctionDeclaration)
//        {
//            handled = AddFunctionDeclaration(cursor, ctx);
//        }
//        else if (type == NodeName::kReturnStatement)
//        {
//
//        }
//
//        if (!handled && cursor.GoToFirstChild())
//        {
//            BuildScopesAndGatherDeclarations(cursor, ctx);
//
//            cursor.GoToParent();
//        }
//
//    } while (cursor.GoToNextNamedSibling());
//}
//
//void ResolveDeclaredTypes(const ParsedLuaUserTypeInfo& userTypes, ParseContext& ctx)
//{
//    //for (const auto& [declaredType, symId] : ctx.tempData.declaredTypes)
//    //{
//    //    assert(!declaredType.empty());
//    //    assert(symId < ctx.symbols.size());
//
//    //    const auto declValueId = ctx.GetDeclarationValue(symId);
//    //    assert(declValueId.value < ctx.values.size());
//    //    auto& declValue = ctx.values[declValueId];
//
//    //    if (declValue.type != kUnresolvedLuaTypeId)
//    //    {
//    //        // either tagged as table or function during first pass
//    //        continue;
//    //    }
//
//    //    if (IsNativeLuaType(declaredType))
//    //    {
//    //        declValue.type = GetNativeLuaTypeId(declaredType);
//    //    }
//    //    else if (auto dataIdx = userTypes.GetDataIndex(declaredType))
//    //    {
//    //        declValue.type = userTypes.GetUserTypeId(dataIdx);
//    //    }
//    //    else
//    //    {
//    //        declValue.type = kInvalidLuaTypeId;
//    //    }
//    //}
//
//    //ctx.tempData.declaredTypes.clear();
//}
//
//bool Visibility::IsVisible(size_t byteOffset, const ScopeTree& scopes) const
//{
//    if (byteOffset < visibleFrom)
//    {
//        return false;
//    }
//    if (scope >= scopes.Size())
//    {
//        return false;
//    }
//
//    return byteOffset < scopes.locations[scope].end;
//}
//
//void CreateExpressionItems(TreeCursor& cursor, ExpressionItemPassthrough& itemData, 
//                           ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    const auto type = node.GetType();
//
//    bool handled = false;
//
//    if (type == NodeName::kTableConstructor)
//    {
//        const auto tblId = ctx.AddTable(itemData.item);
//        assert(tblId < ctx.tables.size());
//
//        itemData.item = IDKey::Create(tblId);
//        itemData.declLocation = node.GetSourceLocation();
//
//        AddTableDeclarationFields(cursor, itemData, ctx);
//
//        handled = true;
//    }
//    else if (type == NodeName::kFunctionDefinition)
//    {
//        AddFunctionDefinition(cursor, itemData, ctx);
//
//        handled = true;
//    }
//    if (!handled && cursor.GoToFirstChild())
//    {
//        CreateExpressionItems(cursor, itemData, ctx);
//
//        cursor.GoToParent();
//    }
//}
//
//void AddTableDeclarationFields(TreeCursor& cursor, ExpressionItemPassthrough& itemData, 
//                               ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kTableConstructor);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        return;
//    }
//
//    assert(itemData.item.Is<TableID>());
//    const auto tblId = itemData.item.Get<TableID>();
//    assert(tblId < ctx.tables.size());
//    auto& tbl = ctx.tables[tblId];
//
//    const auto tblDeclLoc = itemData.declLocation;
//    const auto tblVisFrom = itemData.visibleFrom;
//    const auto tblScope = itemData.scope;
//
//    do
//    {
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kField)
//        {
//            ctx.AddError(node, std::format("Expected field node, got '{}'", node.GetType()));
//
//            continue;
//        }
//
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(node, "failed to go to first named child of field node");
//
//            continue;
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kIdentifier)
//        {
//            ctx.AddError(node, std::format("Expected identifier node, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            continue;
//        }
//
//        const auto fieldName = node.GetText();
//        if (fieldName.empty())
//        {
//            ctx.AddError(node, "field identifier node text was empty");
//
//            cursor.GoToParent();
//            continue;
//        }
//
//        const auto fieldId = ctx.AddField(tblId, fieldName, node.GetSourceLocation(),
//                                          tblDeclLoc, tblVisFrom, tblScope);
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            cursor.GoToParent();
//            continue;
//        }
//
//        itemData.item = IDKey::Create(fieldId);
//
//        CreateExpressionItems(cursor, itemData, ctx);
//
//        cursor.GoToParent();
//
//    } while (cursor.GoToNextNamedSibling());
//
//    cursor.GoToParent();
//}
//
//void AddFunctionDefinition(TreeCursor& cursor, ExpressionItemPassthrough& itemData, 
//                           ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kFunctionDefinition);
//
//    const auto fnDefLoc = node.GetSourceLocation();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first child of function_definition node");
//
//        return;
//    }
//
//    size_t depth = 1;
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kParameters)
//    {
//        ctx.AddError(node, std::format("Expected parameters node, got '{}'", node.GetType()));
//
//        cursor.GoToParent(depth);
//        return;
//    }
//
//    const SourceLocation fnScopeLoc{ node.GetStartPos(), fnDefLoc.end };
//    const auto fnScopeId = ctx.scopes.PushScope(fnScopeLoc);
//
//    const auto fnId = ctx.AddFunction(itemData.item, fnScopeId);
//    assert(fnId < ctx.functions.size());
//
//    if (node.GetNamedChildCount() > 0)
//    {
//        const auto paramsVisStart = node.GetEndPos();
//
//        if (cursor.GoToFirstNamedChild())
//        {
//            ++depth;
//            do
//            {
//                node = cursor.CurrentNode();
//                if (node.GetType() != NodeName::kTypedIdentifier)
//                {
//                    ctx.AddError(node, std::format(
//                        "Expected typed_identifier node, got '{}'", node.GetType()));
//
//                    continue;
//                }
//
//                auto typedIdent = TypedIdentifier::Parse(cursor, ctx);
//                if (!typedIdent)
//                {
//                    continue;
//                }
//
//                const auto paramSymId = ctx.AddSymbol(typedIdent.symbolName, typedIdent.nameSpan,
//                                                      node.GetSourceLocation(),
//                                                      SymbolKind::Parameter, paramsVisStart,
//                                                      typedIdent.typeName);
//
//                if (typedIdent.HasType())
//                {
//                    ctx.eraseSpans.emplace_back(typedIdent.typeSpan);
//                }
//
//            } while (cursor.GoToNextNamedSibling());
//
//            cursor.GoToParent();
//            --depth;
//        }
//        else
//        {
//            ctx.AddError(node, "failed to go to first named child of parameters node");
//        }
//    }
//
//    if (!cursor.GoToNextNamedSibling())
//    {
//        cursor.GoToParent(depth);
//
//        return;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() == NodeName::kBlock)
//    {
//        BuildScopesAndGatherDeclarations(cursor, ctx);
//    }
//
//    cursor.GoToParent(depth);
//}
//
//void ResolveVariableDeclarations(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kVariableDeclaration);
//
//    const auto& symIds = ctx.tempData.GetSymbolsForDeclarationNode(node);
//    if (symIds.empty())
//    {
//        return;
//    }
//
//    if (!NavigateToVariableDeclarationExpressionList(cursor, ctx))
//    {
//        return;
//    }
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first named child of expression_list node");
//
//        return;
//    }
//
//    size_t curSymIdx = 0;
//    do
//    {
//        const auto symId = symIds[curSymIdx++];
//        assert(symId < ctx.symbols.size());
//
//        const auto declValId = ctx.GetDeclarationValue(symId);
//        assert(declValId < ctx.values.size());
//
//        
//    }
//
//}
//
//void AddReturnStatement(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kReturnStatement);
//
//    ValueID retValueId{};
//    if (ctx.scopes.current == kEnvScopeId)
//    {
//        retValueId = ctx.scriptReturnValue;
//    }
//    else
//    {
//        const auto fnId = ctx.FindFunctionForScope(ctx.scopes.current);
//        if (fnId >= ctx.functions.size())
//        {
//            ctx.AddError(node, "Could not locate function scope for return statement");
//
//            return;
//        }
//
//        retValueId = ctx.functions[fnId].returnValue;
//    }
//
//    assert(retValueId < ctx.values.size());
//
//    // if adding a second return type, turn into a compound value and
//    // have retValueId point to the added operand
//    if (ctx.values[retValueId].type.Is<SentinelTypeID>())
//    {
//        const auto curRetType = ctx.values[retValueId].type.Get<SentinelTypeID>().value;
//        if (curRetType != kUnresolvedLuaTypeId)
//        {
//            const auto compoundValId = ctx.AddCompoundValue();
//            ctx.values[retValueId].type = IDKey::Create(compoundValId);
//
//            const auto replacementValId = ctx.AddValue();
//            ctx.compoundValues[compoundValId].values.emplace_back(replacementValId);
//
//            retValueId = replacementValId;
//        }
//    }
//
//    assert(retValueId < ctx.values.size());
//    auto& retValue = ctx.values[retValueId];
//
//    if (retValue.type.Is<CompoundValueID>())
//    {
//
//    }
//
//}
//
//ValueID GetResolvedExpressionListValue(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kExpressionList);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first child of expression_list node");
//
//        return {};
//    }
//
//    auto resultValId = ctx.AddValue();
//
//    ResolveExpressionValueImpl(cursor, resultValId, ctx, false);
//
//    auto& resultVal = ctx.values[resultValId];
//    if (!resultVal.type)
//    {
//        resultVal.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//    }
//
//    cursor.GoToParent();
//
//    return resultValId;
//}
//
//} // ui
//
//#endif