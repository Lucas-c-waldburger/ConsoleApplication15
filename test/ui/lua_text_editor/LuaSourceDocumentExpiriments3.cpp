//#include "LuaSourceDocumentExpiriments3.h"
//
//#if IMGUI_ENABLED
//#include "../../core/Literals.h"
//#include <ranges>
//
//namespace ui {
//
//namespace {
//
//constexpr Reference::Activity GetReferenceActivity(Reference::Activity rw, bool inv)
//{
//    using Act = Reference::Activity;
//
//    return static_cast<Act>(rw | (inv ? Act::Invocation : 0));
//}
//
//constexpr bool MemberKindMatchesIndexExpressionType(LuaUsertypeMemberKind kind, IndexExpressionType indexType)
//{
//    return (indexType == IndexExpressionType::Dot && IsMemberKindFieldAccessed(kind)) ||
//           (indexType == IndexExpressionType::Method && IsMemberKindMethodAccessed(kind));
//}
//
//constexpr std::string_view GetAccessorStringForMemberKind(LuaUsertypeMemberKind kind)
//{
//    return IsMemberKindMethodAccessed(kind) ? ":" : ".";
//}
//
//constexpr std::string_view GetAccessorStringForIndexExpressionType(IndexExpressionType indexType)
//{
//    return indexType == IndexExpressionType::Dot ? "." :
//           indexType == IndexExpressionType::Method ? ":" : 
//           indexType == IndexExpressionType::Bracket ? "[]" : "";
//}
//
//constexpr std::string_view
//CheckUnresolvedReferenceConsistency(const UnresolvedReference& unresolvedRef, LuaUsertypeMemberKind kind)
//{
//    static constexpr std::string_view kUseDotMsg = "Use '.' operator to access a user type property";
//    static constexpr std::string_view kUseMethodMsg = "Use ':' operator to call a user type member function";
//    static constexpr std::string_view kCannotIndexMsg = "Cannot index into primitive lua type";
//    static constexpr std::string_view kCannotCallMsg = "Cannot call a non-function user type";
//
//    enum : uint8_t
//    {
//        DotIndexed = 1 << 0,
//        MethodIndexed = 1 << 1,
//        BracketIndexed = 1 << 2,
//        Invoked = 1 << 3,
//        IsFieldMemberKind = 1 << 4,
//        IsFunctionMemberKind = 1 << 5,
//        AnyIndexed = (DotIndexed | MethodIndexed | BracketIndexed),
//        AnyMemberKind = (IsFieldMemberKind | IsFunctionMemberKind)
//    };
//
//    const uint8_t state = (
//        (unresolvedRef.indexType == IndexExpressionType::Dot) |
//        ((unresolvedRef.indexType == IndexExpressionType::Method) << 1) |
//        ((unresolvedRef.indexType == IndexExpressionType::Bracket) << 2) |
//        ((unresolvedRef.activity & Reference::Activity::Invocation) << 3) |
//        (IsMemberKindFieldAccessed(kind) << 4) |
//        (IsMemberKindMethodAccessed(kind) << 5)
//    );
//
//    if (state & (DotIndexed | IsFunctionMemberKind))
//    {
//        return kUseMethodMsg;
//    }
//    if (state & (MethodIndexed | IsFieldMemberKind))
//    {
//        return kUseDotMsg;
//    }
//    if ((state & AnyIndexed) && ((state & AnyMemberKind) == 0))
//    {
//        return kCannotIndexMsg;
//    }
//    if ((state & Invoked) && ((state & IsFunctionMemberKind) == 0))
//    {
//        return kCannotCallMsg;
//    }
//    
//    return {};
//}
//
//bool IsTypeHintAndEvaluatedTypeConsistent(const Value& typeHintVal, IDKey exprVal)
//{
//    return !exprVal || // couldnt resolve expr, go with type hint
//           typeHintVal.type == exprVal || // evaluated to same type
//           (exprVal.Is<SentinelTypeID>() && exprVal.idValue == kNilLuaTypeId); // expr type determined nil
//}
//
//bool IsParsableIdentifiersNodeType(const std::string_view type)
//{
//    return type == NodeName::kIdentifier || IsIndexExpressionNodeType(type);
//}
//
//template <typename...Strs> requires (std::equality_comparable_with<Strs, std::string_view> && ...)
//bool MatchesAnyNodeType(const std::string_view type, Strs&&...strs)
//{
//    return ((type == strs) || ...);
//}
//
//bool IsLiteralNodeType(const std::string_view type)
//{
//    return MatchesAnyNodeType(type, NodeName::kString, NodeName::kNumber, 
//                              NodeName::kTrue, NodeName::kFalse, NodeName::kNil);
//}
//
//bool IsBooleanNodeType(const std::string_view type)
//{
//    return type == NodeName::kTrue || type == NodeName::kFalse;
//}
//
//bool IsSimpleNodeType(const std::string_view type)
//{
//    return type == NodeName::kIdentifier || IsLiteralNodeType(type);
//}
//
//std::pair<std::string_view, uint32_t> 
//ParseLiteralNode(const TreeNode& node)
//{  
//    std::pair<std::string_view, uint32_t> result{ "", kInvalidLuaTypeId};
//
//    const auto type = node.GetType();
//    if (type == NodeName::kString)
//    {
//        if (const auto strNode = node.GetNamedChild(0);
//            strNode && strNode.GetType() == NodeName::kStringContent)
//        {
//            result.first = strNode.GetText();
//            result.second = kNativeStringLuaTypeId;
//        }
//
//        return result;
//    }
//
//    result.first = node.GetText();
//    if (type == NodeName::kNumber)
//    {
//        result.second = kNativeNumberLuaTypeId;
//    }
//    else if (IsBooleanNodeType(type))
//    {
//        result.second = kNativeBooleanLuaTypeId;
//    }
//    else if (type == NodeName::kNil)
//    {
//        result.second = kNilLuaTypeId;
//    }
//
//    return result;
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
//    return type == NodeName::kChunk || type == NodeName::kBlock;
//}
//
//DeclarationSymbolKind GetDeclarationSymbolKind(const TreeNode& node)
//{
//    const auto type = node.GetType();
//    assert((type == NodeName::kVariableDeclaration ||
//            type == NodeName::kFunctionDeclaration));
//
//    DeclarationSymbolKind result{};
//
//    if (auto kindNode = node.GetChild(0))
//    {
//        if (auto kindText = kindNode.GetText(); !kindText.empty())
//        {
//            if (kindText == kLocalName)
//            {
//                result.kind = Symbol::Kind::Local;
//            }
//            else if (kindText == kGlobalName)
//            {
//                result.textSpan = kindNode.GetSourceLocation();
//            }
//        }
//    }
//
//    return result;
//}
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
//                "expression node to be identifier, got '{}'", node.GetType()));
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
//bool ParseIdentifierReferencesImpl(TreeCursor& cursor, 
//                                   std::vector<std::pair<std::string_view, Reference>>& refs,
//                                   ScopeID curScope, size_t visFrom,
//                                   bool isFunctionCall, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    const auto type = node.GetType();
//    if (type == NodeName::kIdentifier)
//    {
//        refs.emplace_back(
//            node.GetText(),
//            Reference{
//                .location = node.GetSourceLocation(),
//                .scope = curScope,
//                .visibleFrom = visFrom,
//                .activity = (isFunctionCall 
//                    ? static_cast<uint8_t>(Reference::Activity::Invocation) 
//                    : 0_u8)
//            }
//        );
//
//        return true;
//    }
//    else if (IsIndexExpressionNodeType(type))
//    {
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of index expression node");
//            return false;
//        }
//
//        if (!ParseIdentifierReferencesImpl(cursor, refs, curScope, visFrom, false, ctx))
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
//                "expression node to be identifier, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return false;
//        }
//
//        refs.emplace_back(
//            node.GetText(),
//            Reference{
//                .location = node.GetSourceLocation(),
//                .scope = curScope,
//                .visibleFrom = visFrom,
//                .activity = (isFunctionCall
//                    ? static_cast<uint8_t>(Reference::Activity::Invocation)
//                    : 0_u8)
//            }
//        );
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
//        const bool success =
//            ParseIdentifierReferencesImpl(cursor, refs, curScope, visFrom, true, ctx);
//
//        cursor.GoToParent();
//
//        return success;
//    }
//
//    return false;
//}
//
//
//std::vector<std::pair<std::string_view, Reference>> 
//ParseIdentifierReferences(TreeCursor& cursor, ScopeID curScope, size_t visFrom, ParseContext& ctx)
//{
//    std::vector<std::pair<std::string_view, Reference>> refs;
//    if (!ParseIdentifierReferencesImpl(cursor, refs, curScope, visFrom, false, ctx))
//    {
//        refs.clear();
//	}
//
//    return refs;
//}
//
//void AddFunctionParameters(TreeCursor& cursor, ScopeID fnScope, size_t fnScopeEnd,
//                           ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kParameters);
//
//    if (node.GetNamedChildCount() == 0)
//    {
//        return;
//    }
//
//    const auto paramsVisFrom = node.GetEndPos();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first named child of parameters node");
//    }
//        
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
//        auto typedIdent = TypedIdentifier::Parse(cursor, ctx);
//        if (!typedIdent)
//        {
//            continue;
//        }
//
//        const auto paramSymId = ctx.AddSymbol(typedIdent, fnScope,
//                                              { .kind = Symbol::Kind::Parameter }, paramsVisFrom);
//
//    } while (cursor.GoToNextNamedSibling());
//
//    cursor.GoToParent();
//}
//
//} // unnamed
//
//ParsedIndexSymbols ParsedIndexSymbols::Parse(TreeCursor& cursor, ScopeID curScope,
//                                             size_t byteOffset, Reference::Activity rw,
//                                             ParseContext& ctx)
//{
//    const auto symIdents = SymbolIdentifiers::Parse(cursor, ctx);
//    
//    return Parse(symIdents, curScope, byteOffset, rw, ctx);
//}
//
//ParsedIndexSymbols ParsedIndexSymbols::Parse(const SymbolIdentifiers& symIdents, ScopeID curScope, 
//                                             size_t byteOffset, Reference::Activity rw,
//                                             ParseContext& ctx)
//{
//    assert(ctx.IDInRange(curScope));
//
//    if (!symIdents)
//    {
//        return {};
//    }
//    if (symIdents.text.empty())
//    {
//        return {};
//    }
//
//    assert(symIdents.text.size() == symIdents.locations.size());
//    assert(symIdents.text.size() == symIdents.invocations.size());
//    assert(symIdents.indexTypes.size() == symIdents.text.size() - 1);
//
//    ParsedIndexSymbols result{};
//    result.Reserve(symIdents.text.size());
//
//    result.symRefPairs.emplace_back(ctx.model.FindVisibleSymbol(symIdents.text.front(),
//                                                                curScope, byteOffset));
//    result.activities.emplace_back(GetReferenceActivity(rw, symIdents.invocations.front()));
//
//    for (size_t i = 1; i < symIdents.text.size(); ++i)
//    {
//        const auto& lastSymRefPair = result.symRefPairs.back();
//        if (!ctx.IDInRange(lastSymRefPair))
//        {
//            result.symRefPairs.emplace_back(SymRefPair{});
//            result.activities.emplace_back(GetReferenceActivity(rw, symIdents.invocations[i]));
//
//            continue;
//        }
//
//        const auto fieldName = symIdents.text[i];
//
//        const auto& ref = ctx.model.references[lastSymRefPair.reference];
//        assert(ctx.IDInRange(ref.value));
//        const auto& val = ctx.model.values[ref.value];
//
//        if (!ctx.IDInRange(val.type) || !val.IsTable())
//        {
//            result.symRefPairs.emplace_back(SymRefPair{});
//            result.activities.emplace_back(GetReferenceActivity(rw, symIdents.invocations[i]));
//
//            continue;
//        }
//
//        const auto& fields = ctx.model.tables[val.type.Get<TableID>()].fields;
//        for (const auto& fieldId : fields)
//        {
//            assert(ctx.IDInRange(fieldId));
//            const auto& field = ctx.model.fields[fieldId];
//            assert(ctx.IDInRange(field.symbol));
//            const auto& fieldSym = ctx.model.symbols[field.symbol];
//            if (fieldSym.name != fieldName)
//            {
//                continue;
//            }
//
//            const auto fieldRefId = ctx.model.FindLastVisibleReference(field.symbol, curScope, 
//                                                                       byteOffset);
//            if (!ctx.IDInRange(fieldRefId))
//            {
//                return {};
//            }
//
//            result.symRefPairs.emplace_back(field.symbol, fieldRefId);
//            result.activities.emplace_back(GetReferenceActivity(rw, symIdents.invocations[i]));
//
//            break;
//        }
//    }
//
//    return result;
//}
//
//ParsedIndexSymbols ParsedIndexSymbols::Parse(const SymbolIdentifierTree& symIdents, 
//                                             ScopeID curScope, size_t byteOffset, Reference::Activity rw, 
//                                             ParseContext& ctx)
//{
//    assert(ctx.IDInRange(curScope));
//
//    if (symIdents.IdentifierCount() == 0)
//    {
//        return {};
//    }
//
//    ParsedIndexSymbols result{};
//    result.Reserve(symIdents.DataCount());
//
//    SymbolIdentifierNodeID nodeId{ 0 };
//    SymbolIdentifierDataID dataId = symIdents.identifiers[nodeId].data;
//
//    result.symRefPairs.emplace_back(
//        ctx.model.FindVisibleSymbol(symIdents.names[dataId], curScope, byteOffset));
//    result.activities.emplace_back(
//        GetReferenceActivity(rw, symIdents.identifiers[nodeId].WasInvoked()));
//
//    while ((nodeId = symIdents.identifiers[nodeId].child) < symIdents.IdentifierCount() &&
//           (dataId = symIdents.identifiers[nodeId].data) < symIdents.DataCount())
//    {
//        const auto activity = GetReferenceActivity(rw, symIdents.identifiers[nodeId].WasInvoked());
//
//        const auto& lastSymRefPair = result.symRefPairs.back();
//        if (!ctx.IDInRange(lastSymRefPair))
//        {
//            result.symRefPairs.emplace_back(SymRefPair{});
//            result.activities.emplace_back(activity);
//
//            continue;
//        }
//
//        const auto fieldName = symIdents.names[dataId];
//
//        const auto& ref = ctx.model.references[lastSymRefPair.reference];
//        assert(ctx.IDInRange(ref.value));
//        const auto& val = ctx.model.values[ref.value];
//
//        if (!ctx.IDInRange(val.type) || !val.IsTable())
//        {
//            result.symRefPairs.emplace_back(SymRefPair{});
//            result.activities.emplace_back(activity);
//
//            continue;
//        }
//
//        const auto& fields = ctx.model.tables[val.type.Get<TableID>()].fields;
//        for (const auto& fieldId : fields)
//        {
//            assert(ctx.IDInRange(fieldId));
//            const auto& field = ctx.model.fields[fieldId];
//            assert(ctx.IDInRange(field.symbol));
//            const auto& fieldSym = ctx.model.symbols[field.symbol];
//            if (fieldSym.name != fieldName)
//            {
//                continue;
//            }
//
//            const auto fieldRefId = ctx.model.FindLastVisibleReference(field.symbol, curScope,
//                                                                       byteOffset);
//            if (!ctx.IDInRange(fieldRefId))
//            {
//                return {};
//            }
//
//            result.symRefPairs.emplace_back(field.symbol, fieldRefId);
//            result.activities.emplace_back(activity);
//
//            break;
//        }
//    }
//
//    return result;
//}
//
//size_t ScopeTree::Size() const
//{
//    const size_t sz = nodes.size();
//    assert(sz == locations.size());
//    assert(sz == declarations.size());
//
//    return sz;
//}
//
//ScopeID ScopeTree::PushScope(SourceLocation scopeLoc, FunctionID functionId)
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
//    functionIdentities.emplace_back(functionId);
//
//    auto& scopeNode = nodes.emplace_back();
//    scopeNode.parent = current;
//
//    current = newId;
//
//    return newId;
//}
//
//ScopeID ScopeTree::PushScope(SourceLocation scopeLoc)
//{
//    return PushScope(scopeLoc, FunctionID{});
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
//SymbolIdentifiers SymbolIdentifiers::Parse(TreeCursor& cursor, ParseContext& ctx)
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
//TypedIdentifier TypedIdentifier::Parse(TreeCursor& cursor, ParseContext& ctx)
//{
//    assert(cursor.CurrentNode().GetType() == NodeName::kTypedIdentifier);
//
//    TypedIdentifier result{};
//
//    if (!cursor.GoToFirstChild())
//    {
//        ctx.AddError(cursor, "Failed to go to first child of typed_identifier node");
//
//        return result;
//    }
//
//    auto node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kIdentifier)
//    {
//        ctx.AddError(node, std::format("Expected first child of typed_identifier node "
//            "to be identifier, got '{}'", node.GetType()));
//
//        cursor.GoToParent();
//        return result;
//    }
//
//    result.nameSpan = node.GetSourceLocation();
//
//    auto identText = node.GetText();
//    if (identText.empty())
//    {
//        ctx.AddError(node, "Identifier node text was empty");
//
//        cursor.GoToParent();
//        return result;
//    }
//
//    result.symbolName = identText;
//    result.nameSpan = node.GetSourceLocation();
//
//    if (!cursor.GoToNextSibling())
//    {
//        cursor.GoToParent();
//        return result;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetText() != ":")
//    {
//        ctx.AddError(node, std::format(
//            "Expected ':' node after identifier, got {}", node.GetText()));
//
//        cursor.GoToParent();
//        return result;
//    }
//
//    result.typeSpan.start = node.GetStartPos();
//    result.typeSpan.end = result.typeSpan.start + 1;
//
//    if (!cursor.GoToNextSibling())
//    {
//        ctx.AddError(cursor, "failed to go to next sibling after ':' node");
//
//        cursor.GoToParent();
//        return result;
//    }
//
//    node = cursor.CurrentNode();
//    result.typeSpan.end = node.GetEndPos();
//
//    if (node.GetType() != NodeName::kIdentifier)
//    {
//        ctx.AddError(node, std::format("Expected second child of typed_identifier node "
//            "to be identifier, got '{}'", node.GetType()));
//
//        cursor.GoToParent();
//        return result;
//    }
//
//    auto typeText = node.GetText();
//    if (typeText.empty())
//    {
//        ctx.AddError(node, "identifier text was empty");
//    }
//    else
//    {
//        result.typeName = typeText;
//    }
//
//    cursor.GoToParent();
//    return result;
//}
//
//SymbolIdentifiers2 SymbolIdentifiers2::Parse(TreeCursor& cursor, ParseContext& ctx)
//{
//    SymbolIdentifiers2 idents{};
//    idents.AddEntry();
//
//    if (ParseSymbolIdentifiers2Impl(cursor, ctx, idents, 0) >= idents.Size())
//    {
//        idents.Clear();
//    }
//
//    return idents;
//}
//
//size_t UnresolvedSymbolTree::SymbolCount() const
//{
//    assert(nodes.size() == names.size());
//    assert(nodes.size() == resolvedTypes.size());
//    assert(nodes.size() == resolvedMemberKinds.size());
//
//    return nodes.size();
//}
//
//UnresolvedSymbolID UnresolvedSymbolTree::AddUnresolvedSymbol(std::string_view name)
//{
//    auto unresolvedSymId = GetMatchingRootSymbol(name);
//    if (unresolvedSymId >= SymbolCount())
//    {
//        unresolvedSymId = UnresolvedSymbolID{ nodes.size() };
//
//        nodes.emplace_back();
//        names.emplace_back(name);
//        resolvedTypes.emplace_back(kInvalidLuaTypeId);
//        resolvedMemberKinds.emplace_back();
//
//        rootChildren.emplace_back(unresolvedSymId);
//    }
//
//    return unresolvedSymId;
//}
//
//UnresolvedReferenceID UnresolvedSymbolTree::AddUnresolvedReference(UnresolvedSymbolID symId,
//                                                                   SourceLocation loc, 
//                                                                   Reference::Activity activity,
//                                                                   IndexExpressionType indexType,
//                                                                   UnresolvedReferenceID parentRefId)
//{
//    assert(symId < SymbolCount());
//
//    UnresolvedReferenceID newUnresolvedRefId{ ReferenceCount() };
//    auto& newUnresolvedRef = references.emplace_back();
//    newUnresolvedRef.location = loc;
//    newUnresolvedRef.activity = activity;
//    newUnresolvedRef.indexType = indexType;
//    newUnresolvedRef.parent = parentRefId;
//
//    return newUnresolvedRefId;
//}
//
////UnresolvedReferenceID UnresolvedSymbolTree::AddUnresolvedSymbolWithReference(std::string_view name, 
////                                                                             SourceLocation loc, 
////                                                                             Reference::Activity activity, 
////                                                                             IndexExpressionType indexType,
////                                                                             UnresolvedReferenceID parentRef)
////{
////    const auto unresolvedSymId = AddUnresolvedSymbol(name);
////    assert(unresolvedSymId < SymbolCount());
////    return AddUnresolvedReference(unresolvedSymId, loc, activity, indexType)
////}
//
//UnresolvedSymbolID UnresolvedSymbolTree::AddUnresolvedFieldSymbol(std::string_view name, 
//                                                                  UnresolvedSymbolID parentSymId)
//{
//    assert(parentSymId < SymbolCount());
//
//    auto unresolvedFieldSymId = GetMatchingFieldSymbol(name, parentSymId);
//    if (unresolvedFieldSymId >= SymbolCount())
//    {
//        unresolvedFieldSymId = UnresolvedSymbolID{ nodes.size() };
//
//        nodes.emplace_back();
//        names.emplace_back(name);
//        resolvedTypes.emplace_back(kInvalidLuaTypeId);
//        resolvedMemberKinds.emplace_back();
//
//        nodes[parentSymId].children.emplace_back(unresolvedFieldSymId);
//    }
//
//    return unresolvedFieldSymId;
//}
//
////UnresolvedReferenceID UnresolvedSymbolTree::AddUnresolvedSymbol(std::string_view name, SourceLocation loc,
////                                                                Reference::Activity activity)
////{
////    UnresolvedReferenceID newUnresolvedSymRefId{ references.size() };
////    auto& newUnresolvedSymRef = references.emplace_back();
////    newUnresolvedSymRef.location = loc;
////    newUnresolvedSymRef.activity = activity;
////
////    for (const auto unresolvedSymId : rootChildren)
////    {
////        assert(unresolvedSymId < SymbolCount());
////        if (name == names[unresolvedSymId])
////        {
////            newUnresolvedSymRef.symbol = unresolvedSymId;
////            break;
////        }
////    }
////
////    if (newUnresolvedSymRef.symbol >= SymbolCount())
////    {
////        const UnresolvedSymbolID newUnresolvedSymId{ nodes.size() };
////
////        nodes.emplace_back();
////        names.emplace_back(name);
////        resolvedTypes.emplace_back(kInvalidLuaTypeId);
////        resolvedMemberKinds.emplace_back();
////
////        rootChildren.emplace_back(newUnresolvedSymId);
////
////        newUnresolvedSymRef.symbol = newUnresolvedSymId;
////    }
////
////    return newUnresolvedSymRefId;
////}
////
////UnresolvedReferenceID UnresolvedSymbolTree::AddUnresolvedFieldSymbol(std::string_view name,
////                                                                     SourceLocation loc,
////                                                                     UnresolvedSymbolID parentId, 
////                                                                     IndexExpressionType indexType,
////                                                                     Reference::Activity activity)
////{
////    if (parentId >= SymbolCount())
////    {
////        return {};
////    }
////
////    UnresolvedReferenceID newUnresolvedSymRefId{ references.size() };
////    auto& newUnresolvedSymRef = references.emplace_back();
////    newUnresolvedSymRef.location = loc;
////    newUnresolvedSymRef.activity = activity;
////    newUnresolvedSymRef.indexType = indexType;
////
////    for (const auto unresolvedSymId : nodes[parentId].children)
////    {
////        assert(unresolvedSymId < SymbolCount());
////        if (name == names[unresolvedSymId])
////        {
////            newUnresolvedSymRef.symbol = unresolvedSymId;
////            break;
////        }
////    }
////
////    if (newUnresolvedSymRef.symbol >= SymbolCount())
////    {
////        const UnresolvedSymbolID newUnresolvedSymId{ nodes.size() };
////
////        nodes.emplace_back().parent = parentId;
////        names.emplace_back(name);
////        resolvedTypes.emplace_back(kInvalidLuaTypeId);
////        resolvedMemberKinds.emplace_back();
////
////        nodes[parentId].children.emplace_back(newUnresolvedSymId);
////
////        newUnresolvedSymRef.symbol = newUnresolvedSymId;
////    }
////
////    return newUnresolvedSymRefId;
////}
////
//UnresolvedReferenceID UnresolvedSymbolTree::AddUnresolvedSymbols(const SymbolIdentifiers& symIdents,
//                                                                 Reference::Activity rw)
//{
//    assert(!symIdents.text.empty());
//    assert(!symIdents.text.front().empty());
//
//    auto curUnresolvedSymId = AddUnresolvedSymbol(symIdents.text.front());
//    auto curUnresolvedRefId = AddUnresolvedReference(
//                                curUnresolvedSymId,
//                                symIdents.locations.front(),
//                                GetReferenceActivity(rw, symIdents.invocations.front()),
//                                IndexExpressionType::None, 
//                                UnresolvedReferenceID{});
//
//    for (size_t i = 1; i < symIdents.text.size(); ++i)
//    {
//        assert(curUnresolvedSymId < SymbolCount());
//
//        curUnresolvedSymId = AddUnresolvedFieldSymbol(symIdents.text[i], curUnresolvedSymId);
//        curUnresolvedRefId = AddUnresolvedReference(
//                                curUnresolvedSymId,
//                                symIdents.locations.back(),
//                                GetReferenceActivity(rw, symIdents.invocations.back()),
//                                symIdents.indexTypes[i - 1],
//                                curUnresolvedRefId);
//    }
//
//    return curUnresolvedRefId;
//}
//
//void UnresolvedSymbolTree::ResolveTypes(const ParsedLuaUserTypeInfo& userTypeInfo)
//{
//    for (const auto topLevelId : rootChildren)
//    {
//        assert(topLevelId < nodes.size());
//
//        const auto dataIdx = userTypeInfo.GetDataIndex(names[topLevelId]);
//        if (!dataIdx.IsValid())
//        {
//            continue;
//        }
//
//        resolvedTypes[topLevelId] = userTypeInfo.GetUserTypeId(dataIdx);
//
//        for (const auto childId : nodes[topLevelId].children)
//        {
//            ResolveTypesImpl(userTypeInfo, childId, dataIdx);
//        }
//    }
//}
//
//void UnresolvedSymbolTree::ResolveTypesImpl(const ParsedLuaUserTypeInfo& userTypeInfo, 
//                                            UnresolvedSymbolID curUnresolvedSymId,
//                                            ParsedLuaUserTypeInfo::DataIndex parentDataIdx)
//{
//    assert(parentDataIdx.IsValid());
//    assert(curUnresolvedSymId < SymbolCount());
//
//    const auto& fieldNames = userTypeInfo.GetUserTypeFieldNames(parentDataIdx);
//    const auto& fieldTypes = userTypeInfo.GetUserTypeFieldResultTypeIds(parentDataIdx);
//    const auto& fieldMemberKinds = userTypeInfo.GetUserTypeFieldMemberKinds(parentDataIdx);
//
//    for (size_t i = 0; i < fieldNames.size(); ++i)
//    {
//        if (names[curUnresolvedSymId] != fieldNames[i])
//        {
//            continue;
//        }
//
//        resolvedTypes[curUnresolvedSymId] = fieldTypes[i];
//        resolvedMemberKinds[curUnresolvedSymId] = fieldMemberKinds[i];
//
//        break;
//    }
//
//    parentDataIdx = userTypeInfo.GetDataIndex(resolvedTypes[curUnresolvedSymId]);
//    if (!parentDataIdx.IsValid())
//    {
//        return;
//    }
//
//    for (const auto childId : rootChildren)
//    {
//        ResolveTypesImpl(userTypeInfo, childId, parentDataIdx);
//    }
//}
//
//UnresolvedSymbolID UnresolvedSymbolTree::GetMatchingRootSymbol(std::string_view name) const
//{
//    for (const auto symId : rootChildren)
//    {
//        assert(symId < SymbolCount());
//        if (name == names[symId])
//        {
//            return symId;
//        }
//    }
//
//    return {};
//}
//
//UnresolvedSymbolID UnresolvedSymbolTree::GetMatchingFieldSymbol(std::string_view name, 
//                                                                UnresolvedSymbolID parentSymId) const
//{
//    assert(parentSymId < SymbolCount());
//
//    for (const auto symId : nodes[parentSymId].children)
//    {
//        assert(symId < SymbolCount());
//        if (name == names[symId])
//        {
//            return symId;
//        }
//    }
//
//    return {};
//}
//
//bool ParseContext::IsRootSymbolKnown(const SymbolIdentifiers& symIdents, ScopeID curScope) const
//{
//    return !symIdents.text.empty() && IDInRange(
//        model.FindVisibleSymbol(symIdents.text.front(), curScope, symIdents.locations.front().start)
//    );
//}
//
//void ParseContext::ResolveSymbolValues()
//{
//    auto& unresolvedSyms = tempData.unresolvedSymbols;
//
//    for (auto& value : model.values)
//    {
//        if (!value.IsUnresolved())
//        {
//            continue;
//        }
//
//        auto unresolvedRefId = value.type.Get<UnresolvedReferenceID>();
//        assert(unresolvedRefId < unresolvedSyms.references.size());
//
//        do 
//        {
//            const auto& unresolvedRef = unresolvedSyms.references[unresolvedRefId];
//            assert(unresolvedRef.symbol < unresolvedSyms.SymbolCount());
//
//            const auto symName = unresolvedSyms.names[unresolvedRef.symbol];
//            const auto resolvedType = unresolvedSyms.resolvedTypes[unresolvedRef.symbol];
//            const auto resolvedMemberKind = unresolvedSyms.resolvedMemberKinds[unresolvedRef.symbol];
//
//            if (resolvedType == kInvalidLuaTypeId)
//            {
//                AddError(unresolvedRef.location, std::format("Unrecognized symbol '{}'", symName));
//
//                value.type = IDKey::Create<SentinelTypeID>(kInvalidLuaTypeId);
//
//                continue;
//            }
//
//            if (auto errMsg = CheckUnresolvedReferenceConsistency(unresolvedRef, resolvedMemberKind);
//                !errMsg.empty())
//            {
//                AddError(unresolvedRef.location, errMsg);
//            }
//
//            const bool uncalledFn = ((unresolvedRef.activity & Reference::Activity::Invocation) == 0)
//                && IsMemberKindCallable(resolvedMemberKind);
//
//            if (value.IsUnresolved())
//            {
//                // the actual value at the end of the chain - assign at first pass
//                value.type = IDKey::Create<SentinelTypeID>((uncalledFn)
//                    ? kNativeFunctionLuaTypeId
//                    : resolvedType);
//            }
//            else if (uncalledFn)
//            {
//                // at least one indexed member up, mark value at end of chain as invalid
//                AddError(unresolvedRef.location, "Cannot index into an uncalled function");
//
//                value.type = IDKey::Create<SentinelTypeID>(kInvalidLuaTypeId);
//            }
//
//            unresolvedRefId = unresolvedSyms.references[unresolvedRefId].parent;
//
//        } while (IDInRange(unresolvedRefId));
//    }
//}
//
//void ParseContext::CheckUserTypeSymbolAssignments()
//{
//
//}
//
//void ParseContext::AddGlobalSymbolsForFunctionCall(FunctionID fnId, ScopeID curScope, 
//                                                   size_t byteOffset)
//{
//    assert(IDInRange(fnId));
//    const auto& fn = model.functions[fnId];
//    assert(IDInRange(fn.innerScope));
//
//    const auto& scopeDecls = model.scopes.declarations[fn.innerScope];
//    for (const auto symId : scopeDecls)
//    {
//        assert(IDInRange(symId));
//
//        const auto& sym = model.symbols[symId];
//        if (sym.kind != Symbol::Kind::Global)
//        {
//            continue;
//        }
//
//        assert(IDInRange(sym.referenceSlot));
//        const auto& refIds = model.referenceSlots[sym.referenceSlot];
//        assert(!refIds.empty());
//        assert(IDInRange(refIds.back()));
//        const auto& lastRef = model.references[refIds.back()];
//        assert(IDInRange(lastRef.value));
//        const auto lastValType = model.values[lastRef.value].type;
//
//        AddReference(symId, { byteOffset, byteOffset }, curScope, byteOffset,
//                     Reference::Activity::Read, lastValType);
//    }
//}
//
////// TODO: Maybe also add reference for the function invocations?
//void ParseContext::AddGlobalSymbolsForFunctionCalls(const ParsedIndexSymbols& indexSyms, 
//                                                    std::span<const SourceLocation> locations, 
//                                                    ScopeID curScope)
//{
//    assert(indexSyms.symRefPairs.size() == locations.size());
//    assert(indexSyms.symRefPairs.size() == indexSyms.activities.size());
//
//    static constexpr auto isInvokedFunction = [](const auto act, const auto& val) {
//        return (act & Reference::Activity::Invocation) && val.IsFunction();
//    };
//
//    for (size_t i = 0; i < indexSyms.activities.size(); ++i)
//    {
//        if (!IDInRange(indexSyms.symRefPairs[i]))
//        {
//            continue;
//        }
//
//        const auto refId = indexSyms.symRefPairs[i].reference;
//        const auto& ref = model.references[refId];
//        assert(IDInRange(ref.value));
//        const auto& val = model.values[ref.value];
//
//        if (!isInvokedFunction(indexSyms.activities[i], val))
//        {
//            continue;
//        }
//
//        const auto fnId = val.type.Get<FunctionID>();
//        assert(IDInRange(fnId));
//
//        const auto& fn = model.functions[fnId];
//        assert(IDInRange(fn.innerScope));
//
//        const auto& scopeDecls = model.scopes.declarations[fn.innerScope];
//        for (const auto symId : scopeDecls)
//        {
//            assert(IDInRange(symId));
//
//            const auto& sym = model.symbols[symId];
//            if (sym.kind != Symbol::Kind::Global)
//            {
//                continue;
//            }
//
//            assert(IDInRange(sym.referenceSlot));
//            const auto& refIds = model.referenceSlots[sym.referenceSlot];
//            assert(!refIds.empty());
//            assert(IDInRange(refIds.back()));
//            const auto& lastRef = model.references[refIds.back()];
//            assert(IDInRange(lastRef.value));
//            const auto lastValType = model.values[lastRef.value].type;
//
//            AddReference(symId, locations[i], curScope, locations[i].end, 
//                         Reference::Activity::Read, lastValType);
//        }
//    }
//}
//
//IDKey ParseContext::GetAssignmentReference(TreeCursor& cursor)
//{
//    auto node = cursor.CurrentNode();
//    const auto type = node.GetType();
//
//    if (type == NodeName::kIdentifier)
//    {
//        const auto text = node.GetText();
//        if (text.empty())
//        {
//            AddError(node, "identifier text was empty");
//
//            return {};
//        }
//
//        const auto symRefPair = model.FindVisibleSymbol(text, model.scopes.current,
//                                                        node.GetStartPos());
//        if (!IDInRange(symRefPair))
//        {
//            return IDKey::Create(AddUnresolvedSymbol(text, node.GetSourceLocation(), 
//                                                     Reference::Activity::Write,
//                                                     IndexExpressionType::None));
//        }
//
//        return IDKey::Create(symRefPair.reference);
//    }
//    else if (IsIndexExpressionNodeType(type))
//    {
//
//    }
//}
//
//std::vector<IDKey> ParseContext::GetFunctionParameters(FunctionID fnId) const
//{
//    assert(IDInRange(fnId));
//    const auto& fn = model.functions[fnId];
//
//    assert(IDInRange(fn.innerScope));
//    const auto& fnScopeDecls = model.scopes.declarations[fn.innerScope];
//
//    std::vector<IDKey> result{};
//
//    for (const auto symId : fnScopeDecls)
//    {
//        assert(IDInRange(symId));
//
//        const auto& sym = model.symbols[symId];
//        if (sym.kind != Symbol::Kind::Parameter)
//        {
//            break;
//        }
//
//        assert(IDInRange(sym.referenceSlot));
//        const auto& refSlot = model.referenceSlots[sym.referenceSlot];
//        assert(!refSlot.empty());
//
//        assert(IDInRange(refSlot.front()));
//        const auto& declRef = model.references[refSlot.front()];
//
//        assert(IDInRange(declRef.value));
//        const auto& declVal = model.values[declRef.value];
//
//        result.emplace_back(declVal.type);
//    }
//
//    return result;
//}
//
//std::vector<IDKey> ParseContext::ParseArgumentValues(const SymbolIdentifierTree& symIdents, 
//                                                     SymbolIdentifierNodeID nodeId, ScopeID curScope) const
//{
//    assert(IDInRange(curScope));
//    assert(nodeId < symIdents.IdentifierCount());
//
//    if (!symIdents.identifiers[nodeId].HasArguments())
//    {
//        return {};
//    }
//
//    std::vector<IDKey> result{};
//    result.reserve(symIdents.IdentifierCount());
//
//    for (auto argNodeId : symIdents.identifiers[nodeId].arguments)
//    {
//        assert(argNodeId < symIdents.IdentifierCount());
//
//        const auto& argNode = symIdents.identifiers[argNodeId];
//        assert(argNode.data < symIdents.DataCount());
//
//        if (argNode.HasArguments())
//        {
//            //auto nestedArgKeys = ParseArgumentValues
//        }
//        else if (symIdents.literalTypes[argNode.data] != kInvalidLuaTypeId)
//        {
//            result.emplace_back(symIdents.literalTypes[argNode.data]);
//
//            continue;
//        }
//
//        const auto loc = symIdents.locations[argNode.data];
//
//        auto symRefPair = model.FindVisibleSymbol(symIdents.names[argNode.data], curScope, 
//                                                  symIdents.locations[argNode.data].start);
//        if (!IDInRange(symRefPair))
//        {
//            tempData.unresolvedSymbols.
//        }
//
//        
//    }
//}
//
//std::vector<IDKey> ParseContext::ParseArgumentValues(const SymbolIdentifiers2& symIdents, 
//                                                     ScopeID curScope, size_t index)
//{
//    assert(IDInRange(curScope));
//    assert(index < symIdents.Size());
//
//    if (!symIdents.arguments[index])
//    {
//        return {};
//    }
//    assert(symIdents.arguments[index].GetType() == NodeName::kArguments);
//
//    const size_t argCount = symIdents.arguments[index].GetNamedChildCount();
//    if (argCount == 0)
//    {
//        return {};
//    }
//
//    TreeCursor cursor{ symIdents.arguments[index] };
//    if (!cursor.GoToFirstNamedChild())
//    {
//        return {};
//    }
//
//    std::vector<IDKey> result{};
//    result.reserve(argCount);
//
//    do
//    {
//        result.emplace_back(ResolveExpressionValue(cursor, *this));
//
//    } while (cursor.GoToNextNamedSibling());
//}
//
//SymbolID Model::AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//                          Symbol::Kind kind, size_t visibleFrom, IDKey valType)
//{
//    scope = (kind == Symbol::Kind::Global) ? kEnvScopeId : scope;
//    visibleFrom = (kind == Symbol::Kind::Global)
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
//    newRef.location = loc;
//    newRef.scope = scope;
//    newRef.visibleFrom = visibleFrom;
//
//    const ValueID newValId{ values.size() };
//    auto& newVal = values.emplace_back();
//    newVal.type = valType;
//
//    newRef.value = newValId;
//    newRefSlot.emplace_back(newRefId);
//
//    auto& newSym = symbols.emplace_back();
//    newSym.name = name;
//    newSym.kind = kind;
//    newSym.referenceSlot = newRefSlotId;
//
//    scopes.declarations[scope].emplace_back(newSymId);
//
//    return newSymId;
//}
//
//bool Model::IDInRange(IDKey idKey) const noexcept
//{
//    if (idKey.Is<SymbolID>()) { return IDInRange(idKey.Get<SymbolID>()); }
//    if (idKey.Is<ScopeID>()) { return IDInRange(idKey.Get<ScopeID>()); }
//    if (idKey.Is<ReferenceID>()) { return IDInRange(idKey.Get<ReferenceID>()); }
//    if (idKey.Is<ReferenceSlotID>()) { return IDInRange(idKey.Get<ReferenceSlotID>()); }
//    if (idKey.Is<ValueID>()) { return IDInRange(idKey.Get<ValueID>()); }
//    if (idKey.Is<CompoundValueID>()) { return IDInRange(idKey.Get<CompoundValueID>()); }
//    if (idKey.Is<FunctionID>()) { return IDInRange(idKey.Get<FunctionID>()); }
//    if (idKey.Is<TableID>()) { return IDInRange(idKey.Get<TableID>()); }
//    if (idKey.Is<FieldID>()) { return IDInRange(idKey.Get<FieldID>()); }
//
//    return false;
//}
//
//SymbolID Model::AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//                          Symbol::Kind kind, size_t visibleFrom)
//{
//    return AddSymbol(name, loc, scope, kind, visibleFrom, 
//                     IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId));
//}
//
//SymbolID Model::AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
//                               size_t visibleFrom, TableID tblId, IDKey valType)
//{
//    if (!IDInRange(tblId))
//    {
//        return {};
//    }
//
//    const SymbolID newSymId{ symbols.size() };
//
//    const ReferenceSlotID newRefSlotId{ referenceSlots.size() };
//    auto& newRefSlot = referenceSlots.emplace_back();
//
//    const ReferenceID newRefId{ references.size() };
//    auto& newRef = references.emplace_back();
//    newRef.activity = Reference::Activity::Write;
//    newRef.location = loc;
//    newRef.scope = scope;
//    newRef.visibleFrom = visibleFrom;
//
//    const ValueID newValId{ values.size() };
//    auto& newVal = values.emplace_back();
//    newVal.type = valType;
//
//    newRef.value = newValId;
//    newRefSlot.emplace_back(newRefId);
//
//    FieldID newFieldId{ fields.size() };
//    auto& newField = fields.emplace_back();
//    newField.table = tblId;
//    newField.symbol = newSymId;
//
//    auto& newSym = symbols.emplace_back();
//    newSym.name = name;
//    newSym.kind = Symbol::Kind::Field;
//    newSym.referenceSlot = newRefSlotId;
//    newSym.field = newFieldId;
//
//    tables[tblId].fields.emplace_back(newFieldId);
//
//    return newSymId;
//}
//
//SymbolID Model::AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
//                               size_t visibleFrom, TableID tblId)
//{
//    return AddFieldSymbol(name, loc, scope, visibleFrom, tblId, 
//                          IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId));
//}
//
//ReferenceID Model::AddReference(SymbolID symId, Reference ref)
//{
//    if (!IDInRange(symId))
//    {
//        return {};
//	}
//
//    auto& sym = symbols[symId];
//    assert(IDInRange(sym.referenceSlot));
//    auto& refIds = referenceSlots[sym.referenceSlot];
//    const ReferenceID newRefId{ references.size() };
//
//    if (!IDInRange(ref.value))
//    {
//        ref.value = MakeValue();
//    }
//
//    references.emplace_back(std::move(ref));
//    refIds.emplace_back(newRefId);
//
//	return newRefId;
//}
//
//ReferenceID Model::AddReference(SymbolID symId, SourceLocation loc, ScopeID scope, 
//                                size_t visibleFrom, Reference::Activity activity, IDKey valType)
//{
//    if (!IDInRange(symId))
//    {
//        return {};
//    }
//
//    auto& sym = symbols[symId];
//    assert(IDInRange(sym.referenceSlot));
//    auto& refIds = referenceSlots[sym.referenceSlot];
//
//    const ReferenceID newRefId{ references.size() };
//    auto& newRef = references.emplace_back();
//    newRef.location = loc;
//    newRef.scope = scope;
//    newRef.visibleFrom = visibleFrom;
//    newRef.activity = activity;
//    newRef.value = MakeValue(valType);
//
//    refIds.emplace_back(newRefId);
//
//    return newRefId;
//}
//
//ReferenceID Model::AddReference(SymbolID symId, SourceLocation loc, ScopeID scope, 
//                                size_t visibleFrom, Reference::Activity activity)
//{
//    return AddReference(symId, loc, scope, visibleFrom, activity, 
//                        IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId));
//}
//
//ReferenceID Model::GetDeclarationReference(SymbolID symId) const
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
//bool Model::IsDeclarationReference(SymbolID symId, ReferenceID refId) const
//{
//    if (!IDInRange(symId) || !IDInRange(refId))
//    {
//        return false;
//	}
//
//    const auto& sym = symbols[symId];
//    assert(IDInRange(sym.referenceSlot));
//    const auto& refSlot = referenceSlots[sym.referenceSlot];
//    assert(!refSlot.empty());
//
//	return refSlot.front() == refId;
//}
//
//
//SymbolID ParseContext::AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//                                 DeclarationSymbolKind declKind, size_t visibleFrom)
//{
//#if LUA_VERSION_NUM < 505 // remove explicit global keyword
//    if (declKind.textSpan.Length() > 0)
//    {
//        eraseSpans.emplace_back(declKind.textSpan);
//    }
//#endif
//
//	return model.AddSymbol(name, loc, scope, declKind.kind, visibleFrom);
//}
//
//SymbolID ParseContext::AddSymbol(const TypedIdentifier& typedIdentifier, ScopeID scope,
//                                 DeclarationSymbolKind declKind, size_t visibleFrom)
//{
//#if LUA_VERSION_NUM < 505 // remove explicit global keyword
//    if (declKind.textSpan.Length() > 0)
//    {
//        eraseSpans.emplace_back(declKind.textSpan);
//    }
//#endif
//
//    IDKey valType = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);
//    if (typedIdentifier.HasType())
//    {
//        valType.idValue = ResolveTypeHint(typedIdentifier.typeName, *this);
//
//        eraseSpans.emplace_back(typedIdentifier.nameSpan.end, typedIdentifier.typeSpan.end);
//    }
//
//    return model.AddSymbol(typedIdentifier.symbolName, typedIdentifier.nameSpan,
//                           scope, declKind.kind, visibleFrom, valType);
//}
//
//SymbolID Model::AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//                          Symbol::Kind kind, size_t visibleFrom, IDKey valType)
//{
//    return AddSymbol(name, loc, scope, kind, visibleFrom, valType);
//}
//
//SymbolID ParseContext::AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//                                      size_t visibleFrom, TableID tblId)
//{
//    return model.AddFieldSymbol(name, loc, scope, visibleFrom, tblId);
//}
//
//SymbolID ParseContext::AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//                                      size_t visibleFrom, TableID tblId, IDKey valType)
//{
//    return model.AddFieldSymbol(name, loc, scope, visibleFrom, tblId, valType);
//}
//
//SymRefPair Model::FindVisibleSymbol(const SymbolIdentifiers& symIdents, ScopeID curScope,
//                                    size_t byteOffset) const
//{
//    assert(curScope < scopes.Size());
//
//    if (symIdents.text.empty())
//    {
//        return {};
//    }
//
//    assert(symIdents.text.size() == symIdents.locations.size());
//    assert(symIdents.text.size() == symIdents.invocations.size());
//    assert(symIdents.indexTypes.size() == symIdents.text.size() - 1);
//
//    auto symRefPair = FindVisibleSymbol(symIdents.text.front(), curScope, byteOffset);
//
//    for (size_t i = 1; i < symIdents.text.size(); ++i)
//    {   
//        if (!IDInRange(symRefPair))
//        {
//            break;
//        }
//
//		const auto fieldName = symIdents.text[i];
//
//		const auto& ref = references[symRefPair.reference];
//		assert(IDInRange(ref.value));
//		const auto& val = values[ref.value];
//
//        if (!val.type.Is<TableID>())
//        {
//            return {};
//		}
//
//        const auto tblId = val.type.Get<TableID>();
//        if (!IDInRange(tblId))
//        {
//            return {};
//        }
//
//        const auto& tbl = tables[tblId];
//
//		symRefPair = {};
//
//        for (const auto& fieldId : tbl.fields)
//        {
//            assert(IDInRange(fieldId));
//            const auto& field = fields[fieldId];
//            assert(IDInRange(field.symbol));
//            const auto& fieldSym = symbols[field.symbol];
//
//            if (fieldSym.name != fieldName)
//            {
//                continue;
//            }
//
//            const auto fieldRefId = FindLastVisibleReference(field.symbol, curScope, byteOffset);
//            if (!IDInRange(fieldRefId))
//            {
//                return {};
//            }
//
//            symRefPair.symbol = field.symbol;
//            symRefPair.reference = fieldRefId;
//
//            break;
//		}
//	}
//
//    return symRefPair;
//}
//
//SymRefPair Model::FindVisibleSymbol(const SymbolIdentifierTree& symIdents, ScopeID curScope, 
//                                    size_t byteOffset) const
//{
//    assert(curScope < scopes.Size());
//
//    if (symIdents.DataCount() == 0)
//    {
//        return {};
//    }
//    
//    SymbolIdentifierNodeID nodeId{ 0 };
//    auto dataId = symIdents.identifiers[nodeId].data;
//    assert(dataId < symIdents.DataCount());
//    auto symRefPair = FindVisibleSymbol(symIdents.names[dataId], curScope, byteOffset);
//
//    while (IDInRange(symRefPair) &&
//          (nodeId = symIdents.identifiers[nodeId].child) < symIdents.IdentifierCount() &&
//          (dataId = symIdents.identifiers[nodeId].data) < symIdents.DataCount())
//    {
//        const auto fieldName = symIdents.names[dataId];
//
//        const auto& ref = references[symRefPair.reference];
//        assert(IDInRange(ref.value));
//        const auto& val = values[ref.value];
//
//        if (!val.type.Is<TableID>())
//        {
//            return {};
//        }
//
//        const auto tblId = val.type.Get<TableID>();
//        if (!IDInRange(tblId))
//        {
//            return {};
//        }
//
//        const auto& tbl = tables[tblId];
//
//        symRefPair = {};
//
//        for (const auto& fieldId : tbl.fields)
//        {
//            assert(IDInRange(fieldId));
//            const auto& field = fields[fieldId];
//            assert(IDInRange(field.symbol));
//            const auto& fieldSym = symbols[field.symbol];
//
//            if (fieldSym.name != fieldName)
//            {
//                continue;
//            }
//
//            const auto fieldRefId = FindLastVisibleReference(field.symbol, curScope, byteOffset);
//            if (!IDInRange(fieldRefId))
//            {
//                return {};
//            }
//
//            symRefPair.symbol = field.symbol;
//            symRefPair.reference = fieldRefId;
//
//            break;
//        }
//    }
//
//    return symRefPair;
//}
//
//SymRefPair Model::FindVisibleSymbol(SymRefPair parentSymRefPair, const SymbolIdentifierTree& symIdents, 
//                                    ScopeID curScope, size_t byteOffset) const
//{
//    assert(curScope < scopes.Size());
//
//    if (symIdents.DataCount() == 0)
//    {
//        return {};
//    }
//
//    SymbolIdentifierNodeID nodeId{ 0 };
//    SymbolIdentifierDataID dataId{};
//
//    while (IDInRange(parentSymRefPair) &&
//          (nodeId = symIdents.identifiers[nodeId].child) < symIdents.IdentifierCount() &&
//          (dataId = symIdents.identifiers[nodeId].data) < symIdents.DataCount())
//    {
//        const auto fieldName = symIdents.names[dataId];
//
//        const auto& ref = references[parentSymRefPair.reference];
//        assert(IDInRange(ref.value));
//        const auto& val = values[ref.value];
//
//        if (!val.type.Is<TableID>())
//        {
//            return {};
//        }
//
//        const auto tblId = val.type.Get<TableID>();
//        if (!IDInRange(tblId))
//        {
//            return {};
//        }
//
//        const auto& tbl = tables[tblId];
//
//        parentSymRefPair = {};
//
//        for (const auto& fieldId : tbl.fields)
//        {
//            assert(IDInRange(fieldId));
//            const auto& field = fields[fieldId];
//            assert(IDInRange(field.symbol));
//            const auto& fieldSym = symbols[field.symbol];
//
//            if (fieldSym.name != fieldName)
//            {
//                continue;
//            }
//
//            const auto fieldRefId = FindLastVisibleReference(field.symbol, curScope, byteOffset);
//            if (!IDInRange(fieldRefId))
//            {
//                return {};
//            }
//
//            parentSymRefPair.symbol = field.symbol;
//            parentSymRefPair.reference = fieldRefId;
//
//            break;
//        }
//    }
//
//    return parentSymRefPair;
//}
//
//ReferenceID Model::FindLastVisibleReference(SymbolID symId, ScopeID curScope, 
//                                            size_t byteOffset) const
//{
//    if (!IDInRange(symId) || !IDInRange(curScope))
//    {
//        return {};
//    }
//
//	const auto& sym = symbols[symId];
//	assert(IDInRange(sym.referenceSlot));
//	const auto& refSlot = referenceSlots[sym.referenceSlot];
//	assert(!refSlot.empty());
//
//    for (size_t i = refSlot.size(); i-- > 0;)
//    {
//        const auto refId = refSlot[i];
//        assert(IDInRange(refId));
//        const auto& ref = references[refId];
//		assert(IDInRange(ref.scope));
//        const auto scopeEnd = scopes.locations[ref.scope].end;
//
//        if (byteOffset >= ref.visibleFrom && byteOffset < scopeEnd)
//        {
//            return refId;
//        }
//	}
//
//    return {};
//}
//
//SymRefPair Model::FindVisibleSymbol(std::string_view symName, ScopeID curScope, 
//                                   size_t byteOffset) const
//{
//    while (curScope < scopes.Size())
//    {
//        const auto& decls = scopes.declarations[curScope];
//
//        for (size_t i = decls.size(); i-- > 0;)
//        {
//            const auto symId = decls[i];
//            assert(symId < symbols.size());
//            const auto& sym = symbols[decls[i]];
//
//            if (sym.name != symName)
//            {
//                continue;
//            }
//
//            assert(IDInRange(sym.referenceSlot));
//            const auto& refSlot = referenceSlots[sym.referenceSlot];
//            assert(!refSlot.empty());
//
//            for (size_t j = refSlot.size(); j-- > 0;)
//            {
//                const auto refId = refSlot[j];
//                assert(IDInRange(refId));
//                const auto& ref = references[refId];
//                assert(IDInRange(ref.scope));
//                const auto scopeEnd = scopes.locations[ref.scope].end;
//
//                if (byteOffset >= ref.visibleFrom && byteOffset < scopeEnd)
//                {
//                    return { .symbol = symId, .reference = refId };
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
//std::vector<SymRefPair> Model::FindVisibleSymbols(const SymbolIdentifiers& symIdents, 
//                                                  ScopeID curScope, size_t byteOffset) const
//{
//    assert(curScope < scopes.Size());
//
//    if (symIdents.text.empty())
//    {
//        return {};
//    }
//
//    assert(symIdents.text.size() == symIdents.locations.size());
//    assert(symIdents.text.size() == symIdents.invocations.size());
//    assert(symIdents.indexTypes.size() == symIdents.text.size() - 1);
//
//    std::vector<SymRefPair> result;
//    result.reserve(symIdents.text.size());
//
//    result.emplace_back(FindVisibleSymbol(symIdents.text.front(), curScope, byteOffset));
//
//    for (size_t i = 1; i < symIdents.text.size(); ++i)
//    {
//        if (!IDInRange(result.back()))
//        {
//            result.emplace_back(SymRefPair{});
//            continue;
//        }
//
//        const auto fieldName = symIdents.text[i];
//
//        const auto& ref = references[result.back().reference];
//        assert(IDInRange(ref.value));
//        const auto& val = values[ref.value];
//
//        if (!val.type.Is<TableID>())
//        {
//            result.emplace_back(SymRefPair{});
//            continue;
//        }
//
//        const auto tblId = val.type.Get<TableID>();
//        if (!IDInRange(tblId))
//        {
//            result.emplace_back(SymRefPair{});
//            continue;
//        }
//
//        const auto& tbl = tables[tblId];
//
//        auto& nextSymRefPair = result.emplace_back();
//
//        for (const auto& fieldId : tbl.fields)
//        {
//            assert(IDInRange(fieldId));
//            const auto& field = fields[fieldId];
//            assert(IDInRange(field.symbol));
//            const auto& fieldSym = symbols[field.symbol];
//
//            if (fieldSym.name != fieldName)
//            {
//                continue;
//            }
//
//            const auto fieldRefId = FindLastVisibleReference(field.symbol, curScope, byteOffset);
//            if (IDInRange(fieldRefId))
//            {
//                nextSymRefPair.symbol = field.symbol;
//                nextSymRefPair.reference = fieldRefId;
//            }
//
//            break;
//        }
//    }
//
//    return result;
//}
//
//SymRefPair Model::FindDeepestParentTableSymbol(const SymbolIdentifiers& symIdents, 
//                                               ScopeID curScope, size_t byteOffset) const
//{
//    assert(curScope < scopes.Size());
//
//    if (symIdents.text.size() < 2)
//    {
//        return {};
//    }
//
//    assert(symIdents.text.size() == symIdents.locations.size());
//    assert(symIdents.text.size() == symIdents.invocations.size());
//    assert(symIdents.indexTypes.size() == symIdents.text.size() - 1);
//
//    SymRefPair symRefPair{};
//
//    for (size_t i = 0; i < symIdents.text.size() - 1; ++i)
//    {
//        const auto tblName = symIdents.text[i];
//        symRefPair = FindVisibleSymbol(tblName, curScope, byteOffset);
//        if (!IDInRange(symRefPair))
//        {
//            return {};
//        }
//
//        const auto valId = references[symRefPair.reference].value;
//        assert(IDInRange(valId));
//
//        if (!values[valId].type.Is<TableID>())
//        {
//            return {};
//        }
//    }
//
//    return symRefPair;
//}
//
//ReferenceID ParseContext::AddReference(SymbolID symId, SourceLocation loc, ScopeID scope,
//                                       size_t visibleFrom, Reference::Activity activity, IDKey valType)
//{
//    return model.AddReference(symId, loc, scope, visibleFrom, activity, valType);
//}
//
//ReferenceID ParseContext::AddReference(SymbolID symId, SourceLocation loc, ScopeID scope,
//                                       size_t visibleFrom, Reference::Activity activity)
//{
//    return model.AddReference(symId, loc, scope, visibleFrom, activity);
//}
//
//ReferenceID ParseContext::AddReference(SymbolID symId, Reference ref)
//{
//    return model.AddReference(symId, std::move(ref));
//}
//
//InvocationID ParseContext::AddInvocation(FunctionID fnId, const TreeNode& argsNode)
//{
//    assert(IDInRange(fnId));
//
//    if (!argsNode)
//    {
//        return {};
//    }
//
//    const size_t argCount = argsNode.GetNamedChildCount();
//    if (argCount == 0)
//    {
//        return {};
//    }
//
//    TreeCursor cursor{ argsNode };
//    if (!cursor.GoToFirstNamedChild())
//    {
//        return {};
//    }
//
//    std::vector<IDKey> result{};
//    result.reserve(argCount);
//
//    do
//    {
//        result.emplace_back(ResolveExpressionValue(cursor, *this));
//
//    } while (cursor.GoToNextNamedSibling());
//
//    return tempData.AddInvocation(fnId, std::move(result));
//}
//
//IDKey ParseContext::GetInvocationReturnType(InvocationID invId) const
//{
//    assert(IDInRange(invId));
//    auto& inv = tempData.invocations[invId];
//
//    assert(IDInRange(inv.function));
//    auto& fn = model.functions[inv.function];
//
//    assert(IDInRange(fn.returnValue));
//
//    return model.values[fn.returnValue].type;
//}
//
//IDKey ParseContext::GetReturnTypeForFunctionOrInvocation(const Value& val) const
//{
//    assert(IDInRange(val.type));
//
//    FunctionID fnId{};
//    if (val.IsFunction())
//    {
//        fnId = val.type.Get<FunctionID>();
//    }
//    else if (val.IsInvocation())
//    {
//        const auto& inv = tempData.invocations[val.type.Get<InvocationID>()];
//        fnId = inv.function;
//    }
//
//    assert(IDInRange(fnId));
//
//    const auto retValId = model.functions[fnId].returnValue;
//    assert(IDInRange(retValId));
//
//    return model.values[retValId].type;
//}
//
//FunctionID ParseContext::GetKnownFunctionIDForFunctionOrInvocation(IDKey idKey) const
//{
//    assert(IDInRange(idKey));
//
//    if (idKey.Is<FunctionID>())
//    {
//        return idKey.Get<FunctionID>();
//    }
//    else if (idKey.Is<InvocationID>())
//    {
//        return tempData.invocations[idKey.Get<InvocationID>()].function;
//    }
//
//    return {};
//}
//
//InvocationID ParseContext::TempData::AddInvocation(FunctionID fnId, std::vector<IDKey>&& args)
//{
//    InvocationID newInvId{ invocations.size() };
//    auto& newInv = invocations.back();
//    newInv.function = fnId;
//    newInv.arguments = std::move(args);
//
//    return newInvId;
//}
//
//ValueID Model::MakeValue(IDKey key)
//{
//    const ValueID newValId{ values.size() };
//    auto& newVal = values.emplace_back();
//    newVal.type = key;
//
//	return newValId;
//}
//
//CompoundValueID Model::ConvertToCompoundValue(ValueID valId)
//{
//    if (!IDInRange(valId))
//    {
//        return {};
//	}
//
//    if (values[valId].IsCompound())
//    {
//        return values[valId].type.Get<CompoundValueID>();
//	}
//
//    CompoundValueID newCompoundValId{ compoundValues.size() };
//    auto& newCompoundVal = compoundValues.emplace_back();
//
//    if (values[valId].IsResolved())
//    {
//        newCompoundVal.values.emplace_back(MakeValue(values[valId].type));
//    }
//
//    values[valId].type = IDKey::Create(newCompoundValId);
//
//    return newCompoundValId;
//}
//
//TableID Model::MakeTable()
//{
//	tables.emplace_back();
//    return { tables.size() - 1 };
//}
//
//FieldID Model::AddField(TableID tblId, SymbolID symId)
//{
//    if (!IDInRange(tblId) || !IDInRange(symId))
//    {
//        return {};
//	}
//
//	FieldID newFieldId{ fields.size() };
//	auto& newField = fields.emplace_back();
//    newField.table = tblId;
//	newField.symbol = symId;
//
//	tables[tblId].fields.emplace_back(symId);
//	symbols[symId].field = newFieldId;
//
//    return newFieldId;
//}
//
//FunctionID Model::MakeFunction()
//{
//    functions.emplace_back();
//    return { functions.size() - 1 };
//}
//
//FunctionID Model::MakeFunction(ScopeID fnScopeId)
//{
//    assert(IDInRange(fnScopeId));
//
//	FunctionID newFnId{ functions.size() };
//	auto& newFn = functions.emplace_back();
//	newFn.innerScope = fnScopeId;
//	newFn.returnValue = MakeValue();
//
//    return newFnId;
//}
//
//ValueID Model::MakeValue()
//{
//	return MakeValue(IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId));
//}
//
//SymbolIdentifierNodeID NewParseSymbolIdentifiersImpl(TreeCursor& cursor, ParseContext& ctx, 
//                                                     SymbolIdentifierTree& tree,
//                                                     SymbolIdentifierNodeID currentIdent)
//{
//    assert(currentIdent < tree.IdentifierCount());
//
//    auto getDataId = [&tree, &currentIdent] { return tree.identifiers[currentIdent].data; };
//
//    auto node = cursor.CurrentNode();
//    auto type = node.GetType();
//    if (type == NodeName::kIdentifier)
//    {
//        tree.names[getDataId()] = node.GetText();
//        tree.locations[getDataId()] = node.GetSourceLocation();
//    }
//    else if (IsIndexExpressionNodeType(type))
//    {
//        tree.indexAccess[getDataId()] = GetIndexExpressionType(node);
//
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of index expression node");
//            return {};
//        }
//
//        if (NewParseSymbolIdentifiersImpl(cursor, ctx, tree, currentIdent) >= tree.IdentifierCount())
//        {
//            cursor.GoToParent();
//            return {};
//        }
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(cursor, "Failed to go to next sibling of index expression node");
//
//            cursor.GoToParent();
//            return {};
//        }
//
//        currentIdent = tree.AddChildIdentifier(currentIdent);
//
//        NewParseSymbolIdentifiersImpl(cursor, ctx, tree, currentIdent);
//
//        cursor.GoToParent();
//    }
//    else if (type == NodeName::kFunctionCall)
//    {
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of function_call node");
//            return {};
//        }
//
//        currentIdent = NewParseSymbolIdentifiersImpl(cursor, ctx, tree, currentIdent);
//        if (currentIdent >= tree.IdentifierCount())
//        {
//            cursor.GoToParent();
//            return {};
//        }
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(cursor, "Failed to go to next named sibling of function_call child node");
//
//            cursor.GoToParent();
//            return {};
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kArguments)
//        {
//            ctx.AddError(node, std::format("Expected next sibling of function_call "
//                "child node to be arguments, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return {};
//        }
//
//        if (cursor.GoToFirstNamedChild())
//        {
//            do
//            {
//                const auto newArgId = tree.AddArgumentIdentifier(currentIdent);
//
//                NewParseSymbolIdentifiersImpl(cursor, ctx, tree, newArgId);
//
//            } while (cursor.GoToNextNamedSibling());
//        }
//        else
//        {
//            // add an invalid id just so we know that this was invoked with no arguments
//            tree.identifiers[currentIdent].arguments.emplace_back();
//        }
//
//        cursor.GoToParent();
//    }
//    else if (IsLiteralNodeType(type))
//    {
//        const auto [content, typeId] = ParseLiteralNode(node);
//
//        tree.names[getDataId()] = content;
//        tree.locations[getDataId()] = node.GetSourceLocation();
//        tree.literalTypes[getDataId()] = typeId;
//    }
//
//    return currentIdent;
//}
//
//SymbolIdentifierTree NewParseSymbolIdentifiers(TreeCursor& cursor, ParseContext& ctx)
//{
//    SymbolIdentifierTree tree{};
//
//    const SymbolIdentifierNodeID rootIdentId{ 0 };
//
//    auto& rootIdentNode = tree.identifiers.emplace_back();
//    rootIdentNode.data = tree.AddDataEntry();
//
//    if (NewParseSymbolIdentifiersImpl(cursor, ctx, tree, rootIdentId) >= tree.IdentifierCount())
//    {
//        tree.Clear();
//    }
//
//    return tree;
//}
//
//size_t ParseSymbolIdentifiers2Impl(TreeCursor& cursor, ParseContext& ctx,
//                                   SymbolIdentifiers2& idents, size_t index)
//{
//    assert(index < idents.Size());
//
//    auto node = cursor.CurrentNode();
//    auto type = node.GetType();
//    if (type == NodeName::kIdentifier)
//    {
//        idents.names[index] = node.GetText();
//        idents.locations[index] = node.GetSourceLocation();
//
//        return index;
//    }
//    else if (IsIndexExpressionNodeType(type))
//    {
//        idents.indexAccess[index] = GetIndexExpressionType(node);
//
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of index expression node");
//            return Null<size_t>();
//        }
//
//        if (ParseSymbolIdentifiers2Impl(cursor, ctx, idents, index) >= idents.Size())
//        {
//            cursor.GoToParent();
//            return Null<size_t>();
//        }
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(cursor, "Failed to go to next sibling of index expression node");
//
//            cursor.GoToParent();
//            return Null<size_t>();
//        }
//
//        index = idents.AddEntry();
//
//        ParseSymbolIdentifiers2Impl(cursor, ctx, idents, index);
//
//        cursor.GoToParent();
//    }
//    else if (type == NodeName::kFunctionCall)
//    {
//        if (!cursor.GoToFirstChild())
//        {
//            ctx.AddError(node, "Failed to go to first child of function_call node");
//            return Null<size_t>();
//        }
//
//        index = ParseSymbolIdentifiers2Impl(cursor, ctx, idents, index);
//        if (index >= idents.Size())
//        {
//            cursor.GoToParent();
//            return Null<size_t>();
//        }
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(cursor, "Failed to go to next named sibling of function_call child node");
//
//            cursor.GoToParent();
//            return Null<size_t>();
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kArguments)
//        {
//            ctx.AddError(node, std::format("Expected next sibling of function_call "
//                "child node to be arguments, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return Null<size_t>();
//        }
//
//        idents.arguments[index] = node;
//
//        cursor.GoToParent();
//    }
//    else if (IsLiteralNodeType(type))
//    {
//        const auto [content, typeId] = ParseLiteralNode(node);
//
//        idents.names[index] = content;
//        idents.locations[index] = node.GetSourceLocation();
//        idents.literalTypes[index] = typeId;
//    }
//
//    return index;
//}
//
//void AddVariableDeclarations(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kVariableDeclaration);
//
//    const auto declLoc = node.GetSourceLocation();
//    auto declKind = GetDeclarationSymbolKind(node);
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
//	std::vector<ReferenceID> refsToResolve;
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
//        const auto newSymId = ctx.AddSymbol(typedIdentifier, ctx.model.scopes.current, 
//                                            declKind, declLoc.end);
//
//		refsToResolve.emplace_back(ctx.model.GetDeclarationReference(newSymId));
//
//    } while (cursor.GoToNextNamedSibling());
//
//    if (refsToResolve.empty())
//    {
//        // no symbols added
//        cursor.GoToParent(depth);
//        return;
//    }
//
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
//    bool hasSibling = false;
//    if (cursor.GoToFirstChild())
//    {
//        hasSibling = true;
//        ++depth;
//    }
//    else
//    {
//        ctx.AddError(node, "failed to go to first child of expression_list node");
//    }
//
//    // even if no expressions, need to make ref values nil
//    for (const auto refId : refsToResolve)
//    {
//        assert(ctx.IDInRange(refId));
//
//        if (!hasSibling)
//        {
//			const auto& ref = ctx.model.references[refId];
//			assert(ctx.IDInRange(ref.value));
//			auto& val = ctx.model.values[ref.value];
//			val.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//
//            continue;
//        }
//        
//		const auto exprVal = ResolveExpressionValue(cursor, ctx);
//
//        const auto& ref = ctx.model.references[refId];
//        assert(ctx.IDInRange(ref.value));
//        auto& val = ctx.model.values[ref.value];
//
//        if (exprVal)
//        {
//            if (val.IsResolved())
//            {
//                if (!IsTypeHintAndEvaluatedTypeConsistent(val, exprVal))
//                {
//                    ctx.AddError(cursor, "Mismatch between hinted type and evaluated type");
//
//                    val.type = exprVal;
//                }              
//            }
//            else
//            {
//                val.type = exprVal;
//            }
//        }
//        else if (!val.IsResolved())
//        {
//            val.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//        }
//        
//        hasSibling = cursor.GoToNextNamedSibling();
//    }
//
//    cursor.GoToParent(depth);
//    return;
//}
//
//void AddAssignmentStatements(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kAssignmentStatement);
//
//    const auto assignLoc = node.GetSourceLocation();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "failed to go to first named child of assignment_statement node");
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
//    std::vector<IDKey> variableRefs;
//    do 
//    {
//        node = cursor.CurrentNode();
//        const auto type = node.GetType();
//
//        if (type == NodeName::kIdentifier)
//        {
//            const auto text = node.GetText();
//            if (text.empty())
//            {
//                ctx.AddError(node, "identifier text was empty");
//                
//                continue;
//            }
//
//            const auto symRefPair = ctx.model.FindVisibleSymbol(text, ctx.model.scopes.current, 
//                                                                node.GetStartPos());
//            if (!ctx.IDInRange(symRefPair))
//            {
//                variableRefs.emplace_back(IDKey::Create(
//                    ctx.AddUnresolvedSymbol(text, node.GetSourceLocation(), 
//                                            Reference::Activity::Write))
//                );
//            }
//            else
//            {
//                variableRefs.emplace_back(IDKey::Create(symRefPair.reference));
//            }
//        }
//        else if ()
//
//    } while (cursor.GoToNextNamedSibling());
//
//    //std::vector<ReferenceID> refsToResolve;
//    //const ScopeID curScope = ctx.model.scopes.current;
//    //do
//    //{
//    //    node = cursor.CurrentNode();
//
//    //    auto refs = ParseIdentifierReferences(cursor, curScope, assignLoc.end, ctx);
//    //    if (refs.empty())
//    //    {
//    //        continue;
//    //    }
//    //    refs.back().second.activity |= Reference::Activity::Write;
//
//    //    SymRefPair prevSymRefPair{};
//    //    bool lastSymNew = false;
//    //    for (size_t i = 0; i < refs.size(); ++i)
//    //    {
//    //        auto& [symName, ref] = refs[i];
//    //        auto symRefPair = ctx.model.FindVisibleSymbol(symName, curScope, assignLoc.start);
//    //        if (!ctx.IDInRange(symRefPair))
//    //        {
//    //            if (lastSymNew)
//    //            {
//    //                ctx.AddError(node, std::format(
//    //                    "Indexing into non-visible symbol '{}'", symName));
//
//    //                break;
//    //            }
//
//    //            const auto newSymId = ctx.AddSymbol(symName, ref.location, curScope,
//    //                { .kind = Symbol::Kind::Global }, ref.visibleFrom);
//
//    //            if (ctx.IDInRange(prevSymRefPair))
//    //            {
//    //                const auto& prevRef = ctx.model.references[prevSymRefPair.reference];
//    //                assert(ctx.IDInRange(prevRef.value));
//    //                const auto& prevType = ctx.model.values[prevRef.value].type;
//    //                if (prevType.Is<TableID>())
//    //                {
//    //                    ctx.AddField(prevType.Get<TableID>(), newSymId);
//    //                }
//    //            }
//
//    //            symRefPair.symbol = newSymId;
//    //            symRefPair.reference = ctx.model.GetDeclarationReference(newSymId);
//    //            lastSymNew = true;
//    //        }
//    //        else
//    //        {
//    //            if (ref.activity & (Reference::Activity::Write | Reference::Activity::Invocation))
//    //            {
//    //                ctx.AddReference(symRefPair.symbol, ref);
//
//    //                if (ref.activity & Reference::Activity::Invocation)
//    //                {
//    //                    // handle function invocation
//    //                }
//    //            }
//
//    //            lastSymNew = false;
//    //        }
//
//    //        prevSymRefPair = symRefPair;
//    //    }
//
//    //    refsToResolve.emplace_back(prevSymRefPair.reference);
//
//    //} while (cursor.GoToNextNamedSibling());
//
//    //if (refsToResolve.empty())
//    //{
//    //    ctx.AddError(node, "No references to resolve in assignment_statement node");
//
//    //    cursor.GoToParent(depth);
//    //    return;
//    //}
//
//    //cursor.GoToParent(2);
//    //----depth;
//
//    //if (!cursor.GoToNextNamedSibling())
//    //{
//    //    ctx.AddError(node, "failed to go to next named sibling of assignment_statement node");
//
//    //    cursor.GoToParent(depth);
//    //    return;
//    //}
//
//    //node = cursor.CurrentNode();
//    //if (node.GetType() != NodeName::kExpressionList)
//    //{
//    //    ctx.AddError(node, std::format(
//    //        "Expected expression_list node, got '{}'", node.GetType()));
//
//    //    cursor.GoToParent(depth);
//    //    return;
//    //}
//
//    //if (!cursor.GoToFirstChild())
//    //{
//    //    ctx.AddError(node, "failed to go to first child of expression_list node");
//
//    //    cursor.GoToParent(depth);
//    //    return;
//    //}
//    //++depth;
//
//    //bool hasSibling = true;
//    //for (const auto refId : refsToResolve)
//    //{
//    //    assert(ctx.IDInRange(refId));
//
//    //    if (!hasSibling)
//    //    {
//    //        const auto& ref = ctx.model.references[refId];
//    //        assert(ctx.IDInRange(ref.value));
//    //        auto& val = ctx.model.values[ref.value];
//    //        val.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//
//    //        continue;
//    //    }
//
//    //    const auto exprVal = ResolveExpressionValue(cursor, ctx);
//
//    //    const auto& ref = ctx.model.references[refId];
//    //    assert(ctx.IDInRange(ref.value));
//    //    auto& val = ctx.model.values[ref.value];
//    //    val.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//
//    //    hasSibling = cursor.GoToNextNamedSibling();
//    //}
//
//    //cursor.GoToParent(depth);
//}
//
////void AddAssignmentStatements(TreeCursor& cursor, ParseContext& ctx)
////{
////    auto node = cursor.CurrentNode();
////    assert(node.GetType() == NodeName::kAssignmentStatement);
////
////    const auto assignLoc = node.GetSourceLocation();
////
////    if (!cursor.GoToFirstNamedChild())
////    {
////        ctx.AddError(node, "failed to go to first named child of assignment_statement node");
////
////        return;
////    }
////
////    size_t depth = 1;
////
////    node = cursor.CurrentNode();
////    if (node.GetType() != NodeName::kVariableList)
////    {
////        ctx.AddError(node, std::format(
////            "Expected variable_list node, got '{}'", node.GetType()));
////
////        cursor.GoToParent(depth);
////        return;
////    }
////
////    if (!cursor.GoToFirstNamedChild())
////    {
////        ctx.AddError(node, "failed to go to first child of variable_list node");
////
////        cursor.GoToParent(depth);
////        return;
////    }
////    ++depth;
////
////    std::vector<ReferenceID> refsToResolve;
////	const ScopeID curScope = ctx.model.scopes.current;
////    do
////    {
////        node = cursor.CurrentNode();
////        
////		auto refs = ParseIdentifierReferences(cursor, curScope, assignLoc.end, ctx);
////        if (refs.empty())
////        {
////            continue;
////        }
////		refs.back().second.activity |= Reference::Activity::Write;
////
////		SymRefPair prevSymRefPair{};
////        bool lastSymNew = false;
////        for (size_t i = 0; i < refs.size(); ++i)
////        {
////			auto& [symName, ref] = refs[i];
////            auto symRefPair = ctx.model.FindVisibleSymbol(symName, curScope, assignLoc.start);
////            if (!ctx.IDInRange(symRefPair))
////            {
////                if (lastSymNew)
////                {
////					ctx.AddError(node, std::format(
////                        "Indexing into non-visible symbol '{}'", symName));
////
////                    break;
////                }
////
////                const auto newSymId = ctx.AddSymbol(symName, ref.location, curScope,
////                                                   { .kind = Symbol::Kind::Global }, ref.visibleFrom);
////
////                if (ctx.IDInRange(prevSymRefPair))
////                {
////                    const auto& prevRef = ctx.model.references[prevSymRefPair.reference];
////                    assert(ctx.IDInRange(prevRef.value));
////                    const auto& prevType = ctx.model.values[prevRef.value].type;
////                    if (prevType.Is<TableID>())
////                    {
////                        ctx.AddField(prevType.Get<TableID>(), newSymId);
////                    }
////                } 
////
////                symRefPair.symbol = newSymId;
////                symRefPair.reference = ctx.model.GetDeclarationReference(newSymId);
////                lastSymNew = true;
////            }
////            else
////            {
////                if (ref.activity & (Reference::Activity::Write | Reference::Activity::Invocation))
////                {
////					ctx.AddReference(symRefPair.symbol, ref);
////
////                    if (ref.activity & Reference::Activity::Invocation)
////                    {
////						// handle function invocation
////					}
////                }
////
////				lastSymNew = false;
////            }
////
////            prevSymRefPair = symRefPair;
////        }
////
////		refsToResolve.emplace_back(prevSymRefPair.reference);
////
////    } while (cursor.GoToNextNamedSibling());
////
////    if (refsToResolve.empty())
////    {
////		ctx.AddError(node, "No references to resolve in assignment_statement node");
////
////        cursor.GoToParent(depth);
////        return;
////	}
////
////    cursor.GoToParent(2);
////    ----depth;
////
////    if (!cursor.GoToNextNamedSibling())
////    {
////		ctx.AddError(node, "failed to go to next named sibling of assignment_statement node");
////
////        cursor.GoToParent(depth);
////        return;
////    }
////
////	node = cursor.CurrentNode();
////    if (node.GetType() != NodeName::kExpressionList)
////    {
////        ctx.AddError(node, std::format(
////            "Expected expression_list node, got '{}'", node.GetType()));
////
////        cursor.GoToParent(depth);
////        return;
////    }
////
////    if (!cursor.GoToFirstChild())
////    {
////        ctx.AddError(node, "failed to go to first child of expression_list node");
////
////        cursor.GoToParent(depth);
////        return;
////    }
////    ++depth;
////
////    bool hasSibling = true;
////    for (const auto refId : refsToResolve)
////    {
////        assert(ctx.IDInRange(refId));
////
////        if (!hasSibling)
////        {
////            const auto& ref = ctx.model.references[refId];
////            assert(ctx.IDInRange(ref.value));
////            auto& val = ctx.model.values[ref.value];
////            val.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
////
////            continue;
////        }
////
////        const auto exprVal = ResolveExpressionValue(cursor, ctx);
////
////        const auto& ref = ctx.model.references[refId];
////        assert(ctx.IDInRange(ref.value));
////        auto& val = ctx.model.values[ref.value];
////        val.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
////
////        hasSibling = cursor.GoToNextNamedSibling();
////    }
////
////	cursor.GoToParent(depth);
////}
//
//void AddTableFields(TreeCursor& cursor, TableID tblId, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kTableConstructor);
//    assert(ctx.IDInRange(tblId));
//
//    const auto visFrom = node.GetEndPos();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first named child of table_constructor node");
//        return;
//    }
//
//    do
//    {
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kField)
//        {
//            ctx.AddError(node, std::format(
//                "Expected child of table_constructor node to be field, got '{}'", node.GetType()));
//
//            continue;
//        }
//
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(node, "Failed to go to first named child of field node");
//
//            continue;
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kIdentifier)
//        {
//            ctx.AddError(node, std::format(
//                "Expected first child of field node to be identifier, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            continue;
//        }
//
//        const auto identText = node.GetText();
//        if (identText.empty())
//        {
//            ctx.AddError(node, "Identifier text was empty");
//
//            cursor.GoToParent();
//            continue;
//        }
//
//        const auto newSymId = ctx.model.AddFieldSymbol(identText, node.GetSourceLocation(),
//            ctx.model.scopes.current, visFrom, tblId);
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(node, "Failed to go to next named sibling of field node");
//
//            cursor.GoToParent();
//            continue;
//        }
//
//        const auto exprVal = ResolveExpressionValue(cursor, ctx);
//
//        const auto refId = ctx.model.GetDeclarationReference(newSymId);
//        assert(ctx.IDInRange(refId));
//        const auto& ref = ctx.model.references[refId];
//        assert(ctx.IDInRange(ref.value));
//        auto& val = ctx.model.values[ref.value];
//
//        val.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//
//        cursor.GoToParent();
//
//    } while (cursor.GoToNextNamedSibling());
//
//    cursor.GoToParent();
//}
//
//bool AddFunctionDefinition(TreeCursor& cursor, FunctionID fnId, ParseContext& ctx)
//{
//
//}
//
//void AddFunctionDeclaration(TreeCursor& cursor, ParseContext& ctx)
//{
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kFunctionDeclaration);
//
//    const auto declKind = GetDeclarationSymbolKind(node);
//    const auto fnDeclLoc = node.GetSourceLocation();
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first child of function_declaration node");
//
//        return;
//    }
//
//    const FunctionID newFnId = ctx.MakeFunction();
//    ReferenceID fnSymRefId{};
//
//    node = cursor.CurrentNode();
//    const auto type = node.GetType();
//    if (type == NodeName::kIdentifier)
//    {
//        const auto fnName = node.GetText();
//        if (fnName.empty())
//        {
//            ctx.AddError(node, "Function identifier text was empty");
//
//            cursor.GoToParent();
//            return;
//        }
//
//        bool madeRef = false;
//        if (declKind.ImplicitGlobal()) // maybe reassignment
//        {
//            const auto visibleSym = ctx.model.FindVisibleSymbol(fnName, ctx.model.scopes.current,
//                                                                fnDeclLoc.start);
//            if (ctx.IDInRange(visibleSym))
//            {
//                fnSymRefId = ctx.AddReference(visibleSym.symbol, node.GetSourceLocation(),
//                                              ctx.model.scopes.current, fnDeclLoc.end, 
//                                              Reference::Activity::Write, IDKey::Create(newFnId));
//
//                madeRef = true;
//            }
//        }
//        if (!madeRef)
//        {
//            const auto newSymId = ctx.AddSymbol(fnName, node.GetSourceLocation(),
//                                                ctx.model.scopes.current, declKind, fnDeclLoc.end, 
//                                                IDKey::Create(newFnId));
//
//            fnSymRefId = ctx.model.GetDeclarationReference(newSymId);
//        }
//    }
//    else if (IsIndexExpressionNodeType(type))
//    {
//        const auto symIdents = SymbolIdentifiers::Parse(cursor, ctx);
//        if (!symIdents)
//        {
//            cursor.GoToParent();
//            return;
//        }
//
//        const auto visibleSyms = ctx.model.FindVisibleSymbols(symIdents, ctx.model.scopes.current,
//                                                              fnDeclLoc.start);
//        assert(visibleSyms.size() == symIdents.text.size());
//        assert(visibleSyms.size() >= 2);
//
//        const auto tblRefId = visibleSyms[visibleSyms.size() - 2].reference;
//        if (!ctx.IDInRange(tblRefId))
//        {
//            ctx.AddError(cursor, "Unrecognized table symbol being indexed into");
//
//            cursor.GoToParent();
//            return;
//        }
//        
//        const auto& tblRef = ctx.model.references[tblRefId];
//        assert(ctx.IDInRange(tblRef.value));
//        assert(ctx.model.values[tblRef.value].IsTable());
//
//        const auto tblId = ctx.model.values[tblRef.value].type.Get<TableID>();
//        assert(ctx.IDInRange(tblId));
//
//        const auto field = visibleSyms.back();
//        if (ctx.IDInRange(field))
//        {
//            fnSymRefId = ctx.AddReference(field.symbol, node.GetSourceLocation(),
//                                          ctx.model.scopes.current, fnDeclLoc.end,
//                                          Reference::Activity::Write, IDKey::Create(newFnId));
//        }
//        else
//        {
//            // new table field
//            const auto newSymId = ctx.AddFieldSymbol(symIdents.text.back(), symIdents.locations.back(),
//                                                     ctx.model.scopes.current, fnDeclLoc.end, tblId);
//
//            fnSymRefId = ctx.model.GetDeclarationReference(newSymId);
//        }
//    }
//
//    if (!cursor.GoToNextNamedSibling())
//    {
//        ctx.AddError(node, "Failed to go to next sibling on function_declaration child node");
//
//        cursor.GoToParent();
//        return;
//    }
//
//    node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kParameters)
//    {
//        ctx.AddError(node, std::format("Expected parameters node, got '{}'", node.GetType()));
//
//        cursor.GoToParent();
//        return;
//    }
//
//    // make reference visible to function body
//    assert(ctx.IDInRange(fnSymRefId));
//    ctx.model.references[fnSymRefId].visibleFrom = node.GetEndPos();
//
//    const SourceLocation fnScopeLoc{ node.GetStartPos(), fnDeclLoc.end };
//    const auto fnScopeId = ctx.model.scopes.PushScope(fnScopeLoc, newFnId);
//
//    // set fn inner scope as new scope
//    ctx.model.functions[newFnId].innerScope = fnScopeId;
//
//    AddFunctionParameters(cursor, fnScopeId, fnScopeLoc.end, ctx);
//
//    if (cursor.GoToNextNamedSibling())
//    {
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kBlock)
//        {
//            ctx.AddError(node, std::format("Expected next named sibling of function "
//                "declaration node to be block, got '{}'", node.GetType()));
//        }
//        else if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(node, "Failed to go to first named child of block node");
//        }
//        else
//        {
//            ProcessBody(cursor, ctx);
//
//            cursor.GoToParent();
//        }
//    }
//
//    ctx.model.scopes.PopScope();
//
//    cursor.GoToParent();
//}
//
//void AddReturnValue(TreeCursor& cursor, ParseContext& ctx)
//{
//    const auto curScope = ctx.model.scopes.current;
//    assert(ctx.IDInRange(curScope));
//    const auto curFnId = ctx.model.scopes.functionIdentities[curScope];
//
//    ValueID recipientValId = (ctx.IDInRange(curFnId))
//        ? ctx.model.functions[curFnId].returnValue
//        : ctx.scriptReturnValue;
//
//	assert(ctx.IDInRange(recipientValId));
//
//    auto node = cursor.CurrentNode();
//    assert(node.GetType() == NodeName::kReturnStatement);
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first named child of return_statement node");
//
//        return;
//	}
//
//    size_t depth = 1;
//
//	node = cursor.CurrentNode();
//    if (node.GetType() != NodeName::kExpressionList)
//    {
//        ctx.AddError(node, std::format("Expected first child of return_statement node "
//            "to be expression_list, got '{}'", node.GetType()));
//
//        cursor.GoToParent(depth);
//        return;
//	}
//
//    if (!cursor.GoToFirstNamedChild())
//    {
//        ctx.AddError(node, "Failed to go to first named child of expression_list node");
//
//		cursor.GoToParent(depth);
//        return;
//    }
//    ++depth;
//
//    do
//    {
//		const auto exprValType = ResolveExpressionValue(cursor, ctx);
//
//        if (ctx.model.values[recipientValId].IsCompound())
//        {
//            if (exprValType)
//            {
//                const auto compoundValId = ctx.model.values[recipientValId].type.Get<CompoundValueID>();
//                assert(ctx.IDInRange(compoundValId));
//            }
//        }
//        else // simple
//        {
//            if (!ctx.model.values[recipientValId].IsResolved())
//            {
//                ctx.model.values[recipientValId].type = (exprValType)
//                    ? exprValType
//                    : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//            }
//			else if (exprValType && ctx.model.values[recipientValId].type != exprValType)
//            {
//                const auto newCompoundRetValId = ctx.model.ConvertToCompoundValue(recipientValId);
//                assert(ctx.IDInRange(newCompoundRetValId));
//
//                ctx.model.compoundValues[newCompoundRetValId].values.emplace_back(exprValType);
//            }
//        }
//
//    } while (cursor.GoToNextNamedSibling());
//}
//
//IDKey ResolveExpressionValue(TreeCursor& cursor, ParseContext& ctx, bool precedingFnCall = false)
//{
//    auto node = cursor.CurrentNode();
//    const auto type = node.GetType();
//
//    if (type == NodeName::kParenthesizedExpression)
//    {
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, "failed to go to first named child of parenthesized_expression node");
//
//            return {};
//        }
//
//        const auto result = ResolveExpressionValue(cursor, ctx, false);
//        cursor.GoToParent();
//
//        return result;
//    }
//    else if (type == NodeName::kFunctionCall)
//    {
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, "failed to go to first named child of function_call node");
//
//            return {};
//        }
//
//        const auto result = ResolveExpressionValue(cursor, ctx, true);
//        if (!ctx.IDInRange(result))
//        {
//            cursor.GoToParent();
//
//            return result;
//        }
//
//        if (!cursor.GoToNextNamedSibling())
//        {
//            ctx.AddError(cursor, "failed to go to next named sibling of function_call child node");
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        node = cursor.CurrentNode();
//        if (node.GetType() != NodeName::kArguments)
//        {
//            ctx.AddError(node, std::format("Expected next sibling of function_call child node "
//                "to be arguments, got '{}'", node.GetType()));
//
//            cursor.GoToParent();
//            return result;
//        }
//
//        if (result.Is<FunctionID>() || result.Is<InvocationID>())
//        {
//            // handle global syms
//
//            const auto fnId = ctx.GetKnownFunctionIDForFunctionOrInvocation(result);
//            assert(ctx.IDInRange(fnId));
//
//            ctx.AddInvocation(fnId, node);
//
//            const auto& fn = ctx.model.functions[fnId];
//            assert(ctx.IDInRange(fn.returnValue));
//
//            return ctx.model.values[fn.returnValue].type;
//        }
//
//        cursor.GoToParent();
//
//        return result;
//    }
//    else if (type == NodeName::kNumber)
//    {
//        return IDKey::Create<SentinelTypeID>(kNativeNumberLuaTypeId);
//    }
//    else if (type == NodeName::kString)
//    {
//        return IDKey::Create<SentinelTypeID>(kNativeStringLuaTypeId);
//    }
//    else if (type == NodeName::kTrue || type == NodeName::kFalse)
//    {
//        return IDKey::Create<SentinelTypeID>(kNativeBooleanLuaTypeId);
//    }
//    else if (type == NodeName::kNil)
//    {
//        return IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
//    }
//    else if (type == NodeName::kIdentifier)
//    {
//        const auto text = node.GetText();
//        if (text.empty())
//        {
//            ctx.AddError(node, "identifier text was empty");
//            return {};
//        }
//
//        auto [_, refId] = ctx.model.FindVisibleSymbol(text,
//            ctx.model.scopes.current, node.GetStartPos());
//
//        if (!ctx.IDInRange(refId))
//        {
//            return IDKey::Create(ctx.AddUnresolvedSymbol(text, node.GetSourceLocation(), 
//                GetReferenceActivity(Reference::Activity::Read, precedingFnCall),
//                IndexExpressionType::None));
//        }
//
//        const auto& ref = ctx.model.references[refId];
//        assert(ctx.IDInRange(ref.value));
//        const auto& val = ctx.model.values[ref.value];
//
//        if (precedingFnCall && (val.IsFunction() || val.IsInvocation()))
//        {
//            // handle global syms
//            
//            const auto fnId = val.type.Get<FunctionID>();
//            assert(ctx.IDInRange(fnId));
//            const auto& fn = ctx.model.functions[fnId];
//            assert(ctx.IDInRange(fn.returnValue));
//
//            return ctx.model.values[fn.returnValue].type;
//        }
//
//        return ctx.model.values[ref.value].type;
//    }
//    else if (IsIndexExpressionNodeType(type))
//    {
//        const auto symIdents = SymbolIdentifiers::Parse(cursor, ctx);
//        if (!symIdents)
//        {
//            ctx.AddError(node, "Failed to parse symbol identifiers");
//
//            return {};
//        }
//
//        if (!ctx.IsRootSymbolKnown(symIdents, ctx.model.scopes.current))
//        {
//            return IDKey::Create(ctx.AddUnresolvedSymbols(symIdents, Reference::Activity::Read));
//        }
//
//        auto indexSyms = ParsedIndexSymbols::Parse(symIdents, ctx.model.scopes.current,
//                                                   node.GetStartPos(), Reference::Activity::Read,
//                                                   ctx);
//
//        assert(indexSyms.symRefPairs.size() == symIdents.text.size());
//
//        ctx.AddGlobalSymbolsForFunctionCalls(indexSyms, symIdents.locations, 
//                                             ctx.model.scopes.current);
//
//        const auto lastRefId = indexSyms.symRefPairs.back().reference;
//        assert(ctx.IDInRange(lastRefId));
//        const auto& ref = ctx.model.references[lastRefId];
//        assert(ctx.IDInRange(ref.value));
//        const auto& val = ctx.model.values[ref.value];
//
//        const bool isInvokedFn = (indexSyms.activities.back() & Reference::Activity::Invocation)
//                                  && (val.IsFunction() || val.IsInvocation());
//        if (isInvokedFn)
//        {
//            FunctionID fnId{};
//            if (val.IsFunction())
//            {
//                fnId = val.type.Get<FunctionID>();
//            }
//            else
//            {
//                const auto& inv = ctx.tempData.invocations[val.type.Get<InvocationID>()];
//                fnId = inv.function;
//            }
//
//            assert(ctx.IDInRange(fnId));
//            const auto& fn = ctx.model.functions[fnId];
//            assert(ctx.IDInRange(fn.returnValue));
//
//            return ctx.model.values[fn.returnValue].type;
//        }
//
//        return ctx.model.values[ref.value].type;
//    }
//    else if (type == NodeName::kTableConstructor)
//    {
//        const TableID newTblId = ctx.MakeTable();
//
//		AddTableFields(cursor, newTblId, ctx);
//
//        return IDKey::Create(newTblId);
//    }
//    else if (type == NodeName::kFunctionDefinition)
//    {
//        if (!cursor.GoToFirstNamedChild())
//        {
//            ctx.AddError(cursor, "Failed to go to first named child of function_definition node");
//
//            return {};
//        }
//
//        const FunctionID newFnId = ctx.MakeFunction();
//
//        // fill out function
//
//        cursor.GoToParent();
//         
//        if (precedingFnCall)
//        {
//            // handle global symbols
//
//            const auto& fn = ctx.model.functions[newFnId];
//            assert(ctx.IDInRange(fn.returnValue));
//
//            return ctx.model.values[fn.returnValue].type;
//        }
//
//        return IDKey::Create(newFnId);
//    }
//
//    return {};
//}
//
//void ProcessBody(TreeCursor& cursor, ParseContext& ctx)
//{
//    do
//    {
//        auto node = cursor.CurrentNode();
//
//        while (NodeEndsCurrentScope(node, ctx.model.scopes))
//        {
//            ctx.model.scopes.PopScope();
//        }
//
//        if (IsScopeNode(node))
//        {
//            ctx.model.scopes.PushScope(node.GetSourceLocation());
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
//            AddFunctionDeclaration(cursor, ctx);
//            handled = true;
//        }
//        else if (type == NodeName::kAssignmentStatement)
//        {
//            AddAssignmentStatements(cursor, ctx);
//            handled = true;
//        }
//        else if (type == NodeName::kReturnStatement)
//        {
//            AddReturnValue(cursor, ctx);
//            handled = true;
//        }
//
//        if (!handled && cursor.GoToFirstChild())
//        {
//            ProcessBody(cursor, ctx);
//
//            cursor.GoToParent();
//        }
//
//    } while (cursor.GoToNextNamedSibling());
//}
//
//void BuildScopesAndGatherSymbols(TreeCursor& cursor, ParseContext& ctx)
//{
//    do
//    {
//        auto node = cursor.CurrentNode();
//
//        while (NodeEndsCurrentScope(node, ctx.model.scopes))
//        {
//            ctx.model.scopes.PopScope();
//        }
//
//        if (IsScopeNode(node))
//        {
//            ctx.model.scopes.PushScope(node.GetSourceLocation());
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
//        else if (type == NodeName::kAssignmentStatement)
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
//
//    ctx.model.scopes.current = kEnvScopeId;
//}
//
//uint32_t ResolveTypeHint(std::string_view typeHint, ParseContext& ctx)
//{
//    if (typeHint.empty())
//    {
//        return kInvalidLuaTypeId;
//    }
//    if (auto nativeType = GetNativeLuaTypeId(typeHint); 
//        nativeType != kInvalidLuaTypeId)
//    {
//        return nativeType;
//    }
//
//    const auto dataIdx = ctx.userTypeInfo.GetDataIndex(typeHint);
//    if (!dataIdx.IsValid())
//    {
//        return kInvalidLuaTypeId;
//    }
//
//    return ctx.userTypeInfo.GetUserTypeId(dataIdx);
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
//void ParseContext::AddError(SourceLocation loc, std::string_view msg)
//{
//    errors.emplace_back(std::string{ msg }, loc);
//}
//
//
//
//} // ui
//
//#endif