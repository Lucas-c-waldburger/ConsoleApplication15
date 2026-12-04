#include "LuaSourceDocumentExpiriments3.h"

#if IMGUI_ENABLED
#include "../../core/Literals.h"

namespace ui {

namespace {

bool IsParsableIdentifiersNodeType(const std::string_view type)
{
    return type == NodeName::kIdentifier || IsIndexExpressionNodeType(type);
}

constexpr bool IsUserTypeID(IDKey idKey)
{
    if (!idKey.Is<SentinelTypeID>())
    {
        return false;
	}
	const auto typeId = idKey.Get<SentinelTypeID>().value;

	return !IsNativeLuaType(typeId) && typeId != kUnresolvedLuaTypeId && 
           typeId != kNilLuaTypeId;
}

bool NodeEndsCurrentScope(const TreeNode& node, const ScopeTree& tree)
{
    return tree.current > 0 &&
           tree.current < tree.locations.size() &&
           node.GetStartPos() > tree.locations[tree.current].end;
}

bool IsScopeNode(const TreeNode& node)
{
    const auto type = node.GetType();
    return type == NodeName::kChunk || type == NodeName::kBlock;
}

Symbol::Kind GetDeclarationSymbolKind(const TreeNode& node)
{
    const auto type = node.GetType();
    assert((type == NodeName::kVariableDeclaration ||
            type == NodeName::kFunctionDeclaration));

    auto visNode = node.GetChild(0);

    return (visNode && visNode.GetText() == kLocalName)
        ? Symbol::Kind::Local
        : Symbol::Kind::Global;
}

IndexExpressionType GetIndexExpressionType(const TreeNode& node)
{
    const auto type = node.GetType();
    if (type == NodeName::kDotIndexExpression)
    {
        return IndexExpressionType::Dot;
    }
    if (type == NodeName::kMethodIndexExpression)
    {
        return IndexExpressionType::Method;
    }
    if (type == NodeName::kBracketIndexExpression)
    {
        return IndexExpressionType::Bracket;
    }

    return IndexExpressionType::None;
}

static bool ParseSymbolIdentifiersImpl(TreeCursor& cursor,
    SymbolIdentifiers& parsedIdentifiers,
    ParseContext& ctx, bool wasInvoked)
{
    auto node = cursor.CurrentNode();
    if (node.GetType() == NodeName::kIdentifier)
    {
        parsedIdentifiers.text.emplace_back(node.GetText());
        parsedIdentifiers.locations.emplace_back(node.GetSourceLocation());
        parsedIdentifiers.invocations.emplace_back(wasInvoked);

        return true;
    }
    else if (IsIndexExpressionNode(node))
    {
        const auto indexType = GetIndexExpressionType(node);

        if (!cursor.GoToFirstChild())
        {
            ctx.AddError(node, "Failed to go to first child of index expression node");
            return false;
        }

        if (!ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, ctx, false))
        {
            cursor.GoToParent();
            return false;
        }

        if (!cursor.GoToNextNamedSibling())
        {
            ctx.AddError(cursor, "Failed to go to next sibling of index expression node");

            cursor.GoToParent();
            return false;
        }

        node = cursor.CurrentNode();
        if (node.GetType() != NodeName::kIdentifier)
        {
            ctx.AddError(node, std::format("Expected next sibling of index "
                "expression node to be identifier, got '{}'", node.GetType()));

            cursor.GoToParent();
            return false;
        }

        parsedIdentifiers.indexTypes.emplace_back(indexType);
        parsedIdentifiers.text.emplace_back(node.GetText());
        parsedIdentifiers.locations.emplace_back(node.GetSourceLocation());
        parsedIdentifiers.invocations.emplace_back(wasInvoked);

        cursor.GoToParent();

        return true;
    }
    else if (node.GetType() == NodeName::kFunctionCall)
    {
        if (!cursor.GoToFirstChild())
        {
            ctx.AddError(node, "Failed to go to first child of function_call node");
            return false;
        }

        const bool success = ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, ctx, true);

        cursor.GoToParent();

        return success;
    }

    return false;
}

bool ParseIdentifierReferencesImpl(TreeCursor& cursor, 
                                   std::vector<std::pair<std::string_view, Reference>>& refs,
                                   ScopeID curScope, size_t visFrom,
                                   bool isFunctionCall, ParseContext& ctx)
{
    auto node = cursor.CurrentNode();
    const auto type = node.GetType();
    if (type == NodeName::kIdentifier)
    {
        refs.emplace_back(
            node.GetText(),
            Reference{
                .location = node.GetSourceLocation(),
                .scope = curScope,
                .visibleFrom = visFrom,
                .activity = (isFunctionCall 
                    ? static_cast<uint8_t>(Reference::Activity::Invocation) 
                    : 0_u8)
            }
        );

        return true;
    }
    else if (IsIndexExpressionNodeType(type))
    {
        if (!cursor.GoToFirstChild())
        {
            ctx.AddError(node, "Failed to go to first child of index expression node");
            return false;
        }

        if (!ParseIdentifierReferencesImpl(cursor, refs, curScope, visFrom, false, ctx))
        {
            cursor.GoToParent();
            return false;
        }

        if (!cursor.GoToNextNamedSibling())
        {
            ctx.AddError(cursor, "Failed to go to next sibling of index expression node");

            cursor.GoToParent();
            return false;
        }

        node = cursor.CurrentNode();
        if (node.GetType() != NodeName::kIdentifier)
        {
            ctx.AddError(node, std::format("Expected next sibling of index "
                "expression node to be identifier, got '{}'", node.GetType()));

            cursor.GoToParent();
            return false;
        }

        refs.emplace_back(
            node.GetText(),
            Reference{
                .location = node.GetSourceLocation(),
                .scope = curScope,
                .visibleFrom = visFrom,
                .activity = (isFunctionCall
                    ? static_cast<uint8_t>(Reference::Activity::Invocation)
                    : 0_u8)
            }
        );

        cursor.GoToParent();

        return true;
    }
    else if (node.GetType() == NodeName::kFunctionCall)
    {
        if (!cursor.GoToFirstChild())
        {
            ctx.AddError(node, "Failed to go to first child of function_call node");
            return false;
        }

        const bool success =
            ParseIdentifierReferencesImpl(cursor, refs, curScope, visFrom, true, ctx);

        cursor.GoToParent();

        return success;
    }

    return false;
}


std::vector<std::pair<std::string_view, Reference>> 
ParseIdentifierReferences(TreeCursor& cursor, ScopeID curScope, size_t visFrom, ParseContext& ctx)
{
    std::vector<std::pair<std::string_view, Reference>> refs;
    if (!ParseIdentifierReferencesImpl(cursor, refs, curScope, visFrom, false, ctx))
    {
        refs.clear();
	}

    return refs;
}

bool AddFunctionInternals(TreeCursor& cursor, FunctionID fnId, ScopeID curScope, size_t fnScopeEnd, 
                          ParseContext& ctx)
{
	assert(ctx.IDInRange(fnId));

    auto node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kParameters)
    {
        ctx.AddError(node, std::format("Expected parameters node, got '{}'", node.GetType()));

        return true;
    }

    const SourceLocation fnScopeLoc{ node.GetStartPos(), fnScopeEnd };
    const auto fnScopeId = ctx.model.scopes.PushScope(fnScopeLoc);
	ctx.model.functions[fnId].innerScope = fnScopeId;

    if (node.GetNamedChildCount() > 0)
    {
        const auto paramsVisFrom = node.GetEndPos();

        if (cursor.GoToFirstNamedChild())
        {
            do
            {
                node = cursor.CurrentNode();
                if (node.GetType() != NodeName::kTypedIdentifier)
                {
                    ctx.AddError(node, std::format(
                        "Expected typed_identifier node, got '{}'", node.GetType()));

                    continue;
                }

                auto typedIdent = TypedIdentifier::Parse(cursor, ctx);
                if (!typedIdent)
                {
                    continue;
                }

                const auto paramSymId = ctx.AddSymbol(typedIdent, fnScopeId,
                    Symbol::Kind::Parameter, paramsVisFrom);


            } while (cursor.GoToNextNamedSibling());

            cursor.GoToParent();
        }
        else
        {
            ctx.AddError(node, "failed to go to first named child of parameters node");
        }
    }

    if (!cursor.GoToNextNamedSibling())
    {
        return true;
    }

    node = cursor.CurrentNode();
    if (node.GetType() == NodeName::kBlock)
    {
        if (symKind == SymbolKind::Local) // has body, make fn symbol visible to its contents
        {
            ctx.symbols[fnSymId].declaration.visibility.visibleFrom = node.GetStartPos();
        }

        return false; // enter body as same function scope next pass
    }

    return true;
}

} // unnamed

ParsedCompoundSymbols ParsedCompoundSymbols::Parse(TreeCursor& cursor, ScopeID curScope,
    size_t byteOffset, ParseContext& ctx)
{
    assert(ctx.IDInRange(curScope));

    const auto symIdents = SymbolIdentifiers::Parse(cursor, ctx);
    if (!symIdents)
    {
        return {};
    }

    if (symIdents.text.empty())
    {
        return {};
    }

    assert(symIdents.text.size() == symIdents.locations.size());
    assert(symIdents.text.size() == symIdents.invocations.size());
    assert(symIdents.indexTypes.size() == symIdents.text.size() - 1);

	ParsedCompoundSymbols result{};
    result.symRefPairs.reserve(symIdents.text.size());
    result.invocations.reserve(symIdents.text.size());

    result.symRefPairs.emplace_back(
        ctx.model.FindVisibleSymbol(symIdents.text.front(), curScope, byteOffset));
	result.invocations.emplace_back(symIdents.invocations.front());

    if (!ctx.IDInRange(result.symRefPairs.front()))
    {
        return {};
	}

    for (size_t i = 1; i < symIdents.text.size(); ++i)
    {
		const auto& lastSymRefPair = result.symRefPairs.back();
        if (!ctx.IDInRange(lastSymRefPair))
        {
            break;
        }

		const auto fieldName = symIdents.text[i];

        const auto& ref = ctx.model.references[lastSymRefPair.reference];
        assert(ctx.IDInRange(ref.value));
        const auto& val = ctx.model.values[ref.value];

        if (!val.type.Is<TableID>())
        {
            return {};
        }

        const auto tblId = val.type.Get<TableID>();
        if (!ctx.IDInRange(tblId))
        {
            return {};
        }

        const auto& tbl = ctx.model.tables[tblId];

        for (const auto& fieldId : tbl.fields)
        {
            assert(ctx.IDInRange(fieldId));
            const auto& field = ctx.model.fields[fieldId];
            assert(ctx.IDInRange(field.symbol));
            const auto& fieldSym = ctx.model.symbols[field.symbol];
            if (fieldSym.name != fieldName)
            {
                continue;
            }

            const auto fieldRefId = ctx.model.FindLastVisibleReference(field.symbol, curScope, byteOffset);
            if (!ctx.IDInRange(fieldRefId))
            {
                return {};
            }

            result.symRefPairs.emplace_back(field.symbol, fieldRefId);
			result.invocations.emplace_back(symIdents.invocations[i]);

            break;
        }
    }

    return result;
}

size_t ScopeTree::Size() const
{
    const size_t sz = nodes.size();
    assert(sz == locations.size());
    assert(sz == declarations.size());

    return sz;
}

ScopeID ScopeTree::PushScope(SourceLocation scopeLoc)
{
    const ScopeID newId{ Size() };

    if (current < Size())
    {
        assert(current < newId);
        nodes[current].children.emplace_back(newId);
    }

    locations.emplace_back(scopeLoc);
    declarations.emplace_back();

    auto& scopeNode = nodes.emplace_back();
    scopeNode.parent = current;

    current = newId;

    return newId;
}

bool ScopeTree::PopScope()
{
    if (current < Size() && nodes[current].parent < Size())
    {
        current = nodes[current].parent;
        return true;
    }
    return false;
}

SymbolIdentifiers SymbolIdentifiers::Parse(TreeCursor& cursor, ParseContext& ctx)
{
    SymbolIdentifiers parsedIdentifiers{};

    if (!ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, ctx, false))
    {
        parsedIdentifiers.text.clear();
        parsedIdentifiers.indexTypes.clear();
    }

    return parsedIdentifiers;
}

TypedIdentifier TypedIdentifier::Parse(TreeCursor& cursor, ParseContext& ctx)
{
    assert(cursor.CurrentNode().GetType() == NodeName::kTypedIdentifier);

    TypedIdentifier result{};

    if (!cursor.GoToFirstChild())
    {
        ctx.AddError(cursor, "Failed to go to first child of typed_identifier node");

        return result;
    }

    auto node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kIdentifier)
    {
        ctx.AddError(node, std::format("Expected first child of typed_identifier node "
            "to be identifier, got '{}'", node.GetType()));

        cursor.GoToParent();
        return result;
    }

    result.nameSpan = node.GetSourceLocation();

    auto identText = node.GetText();
    if (identText.empty())
    {
        ctx.AddError(node, "Identifier node text was empty");

        cursor.GoToParent();
        return result;
    }

    result.symbolName = identText;
    result.nameSpan = node.GetSourceLocation();

    if (!cursor.GoToNextSibling())
    {
        cursor.GoToParent();
        return result;
    }

    node = cursor.CurrentNode();
    if (node.GetText() != ":")
    {
        ctx.AddError(node, std::format(
            "Expected ':' node after identifier, got {}", node.GetText()));

        cursor.GoToParent();
        return result;
    }

    result.typeSpan.start = node.GetStartPos();
    result.typeSpan.end = result.typeSpan.start + 1;

    if (!cursor.GoToNextSibling())
    {
        ctx.AddError(cursor, "failed to go to next sibling after ':' node");

        cursor.GoToParent();
        return result;
    }

    node = cursor.CurrentNode();
    result.typeSpan.end = node.GetEndPos();

    if (node.GetType() != NodeName::kIdentifier)
    {
        ctx.AddError(node, std::format("Expected second child of typed_identifier node "
            "to be identifier, got '{}'", node.GetType()));

        cursor.GoToParent();
        return result;
    }

    auto typeText = node.GetText();
    if (typeText.empty())
    {
        ctx.AddError(node, "identifier text was empty");
    }
    else
    {
        result.typeName = typeText;
    }

    cursor.GoToParent();
    return result;
}

bool ParseContext::IsLatestSymbol(SymbolID symId) const
{
	return !model.symbols.empty() && symId.value == model.symbols.size() - 1;
}

SymbolID Model::AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
                          Symbol::Kind kind, size_t visibleFrom)
{
    scope = (kind == Symbol::Kind::Global) ? kEnvScopeId : scope;
    visibleFrom = (kind == Symbol::Kind::Global)
        ? scopes.locations[kEnvScopeId].start
        : visibleFrom;

    const SymbolID newSymId{ symbols.size() };

    const ReferenceSlotID newRefSlotId{ referenceSlots.size() };
    auto& newRefSlot = referenceSlots.emplace_back();

    const ReferenceID newRefId{ references.size() };
    auto& newRef = references.emplace_back();
    newRef.activity = Reference::Activity::Write;
    newRef.location = loc;
    newRef.scope = scope;
    newRef.visibleFrom = visibleFrom;

    const ValueID newValId{ values.size() };
    auto& newVal = values.emplace_back();
    newVal.type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);

    newRef.value = newValId;
    newRefSlot.emplace_back(newRefId);

    auto& newSym = symbols.emplace_back();
    newSym.name = name;
    newSym.kind = kind;
    newSym.referenceSlot = newRefSlotId;

    scopes.declarations[scope].emplace_back(newSymId);

    return newSymId;
}

SymbolID Model::AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
                               size_t visibleFrom, TableID tblId)
{
    if (!IDInRange(tblId))
    {
        return {};
    }

    const SymbolID newSymId{ symbols.size() };

    const ReferenceSlotID newRefSlotId{ referenceSlots.size() };
    auto& newRefSlot = referenceSlots.emplace_back();

    const ReferenceID newRefId{ references.size() };
    auto& newRef = references.emplace_back();
    newRef.activity = Reference::Activity::Write;
    newRef.location = loc;
    newRef.scope = scope;
    newRef.visibleFrom = visibleFrom;

    const ValueID newValId{ values.size() };
    auto& newVal = values.emplace_back();
    newVal.type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);

    newRef.value = newValId;
    newRefSlot.emplace_back(newRefId);

    FieldID newFieldId{ fields.size() };
    auto& newField = fields.emplace_back();
    newField.table = tblId;
    newField.symbol = newSymId;

    auto& newSym = symbols.emplace_back();
    newSym.name = name;
    newSym.kind = Symbol::Kind::Field;
    newSym.referenceSlot = newRefSlotId;
	newSym.field = newFieldId;

    tables[tblId].fields.emplace_back(newFieldId);

    return newSymId;
}

ReferenceID Model::AddReference(SymbolID symId, Reference ref)
{
    if (!IDInRange(symId))
    {
        return {};
	}

    auto& sym = symbols[symId];
    assert(IDInRange(sym.referenceSlot));
    auto& refIds = referenceSlots[sym.referenceSlot];
    const ReferenceID newRefId{ references.size() };

    if (!IDInRange(ref.value))
    {
        ref.value = MakeValue();
    }

    references.emplace_back(std::move(ref));
    refIds.emplace_back(newRefId);

	return newRefId;
}

ReferenceID Model::GetDeclarationReference(SymbolID symId) const
{
    if (symId >= symbols.size())
    {
        return {};
    }

    auto& sym = symbols[symId];
    assert(sym.referenceSlot < referenceSlots.size());

    const auto& refs = referenceSlots[sym.referenceSlot];
    assert(!refs.empty());

    return refs.front();
}

bool Model::IsDeclarationReference(SymbolID symId, ReferenceID refId) const
{
    if (!IDInRange(symId) || !IDInRange(refId))
    {
        return false;
	}

    const auto& sym = symbols[symId];
    assert(IDInRange(sym.referenceSlot));
    const auto& refSlot = referenceSlots[sym.referenceSlot];
    assert(!refSlot.empty());

	return refSlot.front() == refId;
}


SymbolID ParseContext::AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
                                 Symbol::Kind kind, size_t visibleFrom)
{
	return model.AddSymbol(name, loc, scope, kind, visibleFrom);
}

SymbolID ParseContext::AddSymbol(const TypedIdentifier& typedIdentifier, ScopeID scope,
                                 Symbol::Kind kind, size_t visibleFrom)
{
    const auto symId = model.AddSymbol(typedIdentifier.symbolName, typedIdentifier.nameSpan,
                                       scope, kind, visibleFrom);
    if (typedIdentifier.HasType())
    {
        tempData.declaredTypes.emplace_back(typedIdentifier.typeName, typedIdentifier.typeSpan);
        eraseSpans.emplace_back(typedIdentifier.nameSpan.end, typedIdentifier.typeSpan.end);
    }

    return symId;
}

//SymbolID Model::FindVisibleSymbol(std::string_view symName, ScopeID curScope, 
//                                  size_t byteOffset) const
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
//            const auto declRefId = GetDeclarationReference(symId);
//            assert(declRefId < references.size());
//            const auto& declRef = references[declRefId];
//
//            if (declRef.visibleFrom < byteOffset)
//            {
//                return symId;
//            }
//        }
//
//        curScope = scopes.nodes[curScope].parent;
//    }
//
//    return {};
//}

SymRefPair Model::FindVisibleSymbol(const SymbolIdentifiers& symIdents, ScopeID curScope,
                                    size_t byteOffset) const
{
    assert(curScope < scopes.Size());

    if (symIdents.text.empty())
    {
        return {};
    }

    assert(symIdents.text.size() == symIdents.locations.size());
    assert(symIdents.text.size() == symIdents.invocations.size());
    assert(symIdents.indexTypes.size() == symIdents.text.size() - 1);

    auto symRefPair = FindVisibleSymbol(symIdents.text.front(), curScope, byteOffset);

    for (size_t i = 1; i < symIdents.text.size(); ++i)
    {   
        if (!IDInRange(symRefPair))
        {
            break;
        }

		const auto fieldName = symIdents.text[i];

		assert(IDInRange(symRefPair));
		const auto& ref = references[symRefPair.reference];
		assert(IDInRange(ref.value));
		const auto& val = values[ref.value];

        if (!val.type.Is<TableID>())
        {
            return {};
		}

        const auto tblId = val.type.Get<TableID>();
        if (!IDInRange(tblId))
        {
            return {};
        }

        const auto& tbl = tables[tblId];

		symRefPair = {};

        for (const auto& fieldId : tbl.fields)
        {
            assert(IDInRange(fieldId));
            const auto& field = fields[fieldId];
            assert(IDInRange(field.symbol));
            const auto& fieldSym = symbols[field.symbol];

            if (fieldSym.name != fieldName)
            {
                continue;
            }

            const auto fieldRefId = FindLastVisibleReference(field.symbol, curScope, byteOffset);
            if (!IDInRange(fieldRefId))
            {
                return {};
            }

            symRefPair.symbol = field.symbol;
            symRefPair.reference = fieldRefId;

            break;
		}
	}

    return symRefPair;
}

ReferenceID Model::FindLastVisibleReference(SymbolID symId, ScopeID curScope, 
                                            size_t byteOffset) const
{
    if (!IDInRange(symId) || !IDInRange(curScope))
    {
        return {};
    }

	const auto& sym = symbols[symId];
	assert(IDInRange(sym.referenceSlot));
	const auto& refSlot = referenceSlots[sym.referenceSlot];
	assert(!refSlot.empty());

    for (size_t i = refSlot.size(); i-- > 0;)
    {
        const auto refId = refSlot[i];
        assert(IDInRange(refId));
        const auto& ref = references[refId];
		assert(IDInRange(ref.scope));
        const auto scopeEnd = scopes.locations[ref.scope].end;

        if (byteOffset >= ref.visibleFrom && byteOffset < scopeEnd)
        {
            return refId;
        }
	}

    return {};
}

SymRefPair Model::FindVisibleSymbol(std::string_view symName, ScopeID curScope, 
                                   size_t byteOffset) const
{
    while (curScope < scopes.Size())
    {
        const auto& decls = scopes.declarations[curScope];

        for (size_t i = decls.size(); i-- > 0;)
        {
            const auto symId = decls[i];
            assert(symId < symbols.size());
            const auto& sym = symbols[decls[i]];

            if (sym.name != symName)
            {
                continue;
            }

            assert(IDInRange(sym.referenceSlot));
            const auto& refSlot = referenceSlots[sym.referenceSlot];
            assert(!refSlot.empty());

            for (size_t j = refSlot.size(); j-- > 0;)
            {
                const auto refId = refSlot[j];
                assert(IDInRange(refId));
                const auto& ref = references[refId];
                assert(IDInRange(ref.scope));
                const auto scopeEnd = scopes.locations[ref.scope].end;

                if (byteOffset >= ref.visibleFrom && byteOffset < scopeEnd)
                {
                    return { .symbol = symId, .reference = refId };
                }
            }
        }

        curScope = scopes.nodes[curScope].parent;
    }

    return {};
}

ReferenceID ParseContext::AddReference(SymbolID symId, Reference ref)
{
    return model.AddReference(symId, std::move(ref));
}   

ValueID Model::MakeValue(IDKey key)
{
    const ValueID newValId{ values.size() };
    auto& newVal = values.emplace_back();
    newVal.type = key;

	return newValId;
}

TableID Model::MakeTable()
{
	tables.emplace_back();
    return { tables.size() - 1 };
}

FieldID Model::AddField(TableID tblId, SymbolID symId)
{
    if (!IDInRange(tblId) || !IDInRange(symId))
    {
        return {};
	}

	FieldID newFieldId{ fields.size() };
	auto& newField = fields.emplace_back();
	newField.table = tblId;
	newField.symbol = symId;

	tables[tblId].fields.emplace_back(symId);
	symbols[symId].field = newFieldId;

    return newFieldId;
}

FunctionID Model::MakeFunction()
{
    functions.emplace_back();
    return { functions.size() - 1 };
}

FunctionID Model::MakeFunction(ScopeID fnScopeId)
{
    assert(IDInRange(fnScopeId));

	FunctionID newFnId{ functions.size() };
	auto& newFn = functions.emplace_back();
	newFn.innerScope = fnScopeId;
	newFn.returnValue = MakeValue();

    return newFnId;
}

ValueID Model::MakeValue()
{
	return MakeValue(IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId));
}

void AddVariableDeclarations(TreeCursor& cursor, ParseContext& ctx)
{
    auto node = cursor.CurrentNode();
    assert(node.GetType() == NodeName::kVariableDeclaration);

    const auto declLoc = node.GetSourceLocation();
    auto symKind = GetDeclarationSymbolKind(node);

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "failed to go to first named child of variable_declaration node");

        return;
    }

    size_t depth = 1;

    node = cursor.CurrentNode();
    if (node.GetType() == NodeName::kAssignmentStatement)
    {
        if (!cursor.GoToFirstChild())
        {
            ctx.AddError(node, "failed to go to first child of assignment_statement node");

            cursor.GoToParent(depth);
            return;
        }
        ++depth;
    }

    node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kVariableList)
    {
        ctx.AddError(node, std::format(
            "Expected variable_list node, got '{}'", node.GetType()));

        cursor.GoToParent(depth);
        return;
    }

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "failed to go to first child of variable_list node");

        cursor.GoToParent(depth);
        return;
    }
    ++depth;

	std::vector<ReferenceID> refsToResolve;
    do
    {
        node = cursor.CurrentNode();
        if (node.GetType() != NodeName::kTypedIdentifier)
        {
            ctx.AddError(node, std::format(
                "Expected typed_identifier node, got '{}'", node.GetType()));

            continue;
        }

        auto typedIdentifier = TypedIdentifier::Parse(cursor, ctx);
        if (!typedIdentifier)
        {
            continue;
        }

        const auto newSymId = ctx.AddSymbol(typedIdentifier, ctx.model.scopes.current, 
                                            symKind, declLoc.end);

		refsToResolve.emplace_back(ctx.model.GetDeclarationReference(newSymId));

    } while (cursor.GoToNextNamedSibling());

    if (refsToResolve.empty())
    {
        // no symbols added
        cursor.GoToParent(depth);
        return;
    }

    // check if any are tables
    cursor.GoToParent();
    --depth;

    if (!cursor.GoToNextNamedSibling())
    {
        cursor.GoToParent(depth);
        return;
    }

    node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kExpressionList)
    {
        ctx.AddError(node, std::format(
            "Expected expression_list node, got '{}'", node.GetType()));

        cursor.GoToParent(depth);
        return;
    }

    bool hasSibling = false;
    if (cursor.GoToFirstChild())
    {
        hasSibling = true;
        ++depth;
    }
    else
    {
        ctx.AddError(node, "failed to go to first child of expression_list node");
    }

    // even if no expressions, need to make ref values nil
    for (const auto refId : refsToResolve)
    {
        assert(ctx.IDInRange(refId));

        if (!hasSibling)
        {
			const auto& ref = ctx.model.references[refId];
			assert(ctx.IDInRange(ref.value));
			auto& val = ctx.model.values[ref.value];
			val.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);

            continue;
        }
        
		const auto exprVal = ResolveExpressionValue(cursor, ctx);

        const auto& ref = ctx.model.references[refId];
        assert(ctx.IDInRange(ref.value));
        auto& val = ctx.model.values[ref.value];
        val.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);

        hasSibling = cursor.GoToNextNamedSibling();
    }

    cursor.GoToParent(depth);
    return;
}

void AddAssignmentStatements(TreeCursor& cursor, ParseContext& ctx)
{
    auto node = cursor.CurrentNode();
    assert(node.GetType() == NodeName::kAssignmentStatement);

    const auto assignLoc = node.GetSourceLocation();

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "failed to go to first named child of assignment_statement node");

        return;
    }

    size_t depth = 1;

    node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kVariableList)
    {
        ctx.AddError(node, std::format(
            "Expected variable_list node, got '{}'", node.GetType()));

        cursor.GoToParent(depth);
        return;
    }

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "failed to go to first child of variable_list node");

        cursor.GoToParent(depth);
        return;
    }
    ++depth;

    std::vector<ReferenceID> refsToResolve;
	const ScopeID curScope = ctx.model.scopes.current;
    do
    {
        node = cursor.CurrentNode();
        
		auto refs = ParseIdentifierReferences(cursor, curScope, assignLoc.end, ctx);
        if (refs.empty())
        {
            continue;
        }
		refs.back().second.activity |= Reference::Activity::Write;

		SymRefPair prevSymRefPair{};
        bool lastSymNew = false;
        for (size_t i = 0; i < refs.size(); ++i)
        {
			auto& [symName, ref] = refs[i];
            auto symRefPair = ctx.model.FindVisibleSymbol(symName, curScope, assignLoc.start);
            if (!ctx.IDInRange(symRefPair))
            {
                if (lastSymNew)
                {
					ctx.AddError(node, std::format(
                        "Indexing into non-visible symbol '{}'", symName));

                    break;
                }

                const auto newSymId = ctx.AddSymbol(symName, ref.location, curScope,
					                                Symbol::Kind::Global, ref.visibleFrom);

                if (ctx.IDInRange(prevSymRefPair))
                {
                    const auto& prevRef = ctx.model.references[prevSymRefPair.reference];
                    assert(ctx.IDInRange(prevRef.value));
                    const auto& prevType = ctx.model.values[prevRef.value].type;
                    if (prevType.Is<TableID>())
                    {
                        ctx.AddField(prevType.Get<TableID>(), newSymId);
                    }
                } 

                symRefPair.symbol = newSymId;
                symRefPair.reference = ctx.model.GetDeclarationReference(newSymId);
                lastSymNew = true;
            }
            else
            {
                if (ref.activity & (Reference::Activity::Write | Reference::Activity::Invocation))
                {
					ctx.AddReference(symRefPair.symbol, ref);

                    if (ref.activity & Reference::Activity::Invocation)
                    {
						// handle function invocation
					}
                }

				lastSymNew = false;
            }

            prevSymRefPair = symRefPair;
        }

		refsToResolve.emplace_back(prevSymRefPair.reference);

    } while (cursor.GoToNextNamedSibling());

    if (refsToResolve.empty())
    {
		ctx.AddError(node, "No references to resolve in assignment_statement node");

        cursor.GoToParent(depth);
        return;
	}

    cursor.GoToParent(2);
    ----depth;

    if (!cursor.GoToNextNamedSibling())
    {
		ctx.AddError(node, "failed to go to next named sibling of assignment_statement node");

        cursor.GoToParent(depth);
        return;
    }

	node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kExpressionList)
    {
        ctx.AddError(node, std::format(
            "Expected expression_list node, got '{}'", node.GetType()));

        cursor.GoToParent(depth);
        return;
    }

    if (!cursor.GoToFirstChild())
    {
        ctx.AddError(node, "failed to go to first child of expression_list node");

        cursor.GoToParent(depth);
        return;
    }
    ++depth;

    bool hasSibling = true;
    for (const auto refId : refsToResolve)
    {
        assert(ctx.IDInRange(refId));

        if (!hasSibling)
        {
            const auto& ref = ctx.model.references[refId];
            assert(ctx.IDInRange(ref.value));
            auto& val = ctx.model.values[ref.value];
            val.type = IDKey::Create<SentinelTypeID>(kNilLuaTypeId);

            continue;
        }

        const auto exprVal = ResolveExpressionValue(cursor, ctx);

        const auto& ref = ctx.model.references[refId];
        assert(ctx.IDInRange(ref.value));
        auto& val = ctx.model.values[ref.value];
        val.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);

        hasSibling = cursor.GoToNextNamedSibling();
    }

	cursor.GoToParent(depth);
}

void AddTableFields(TreeCursor& cursor, TableID tblId, ParseContext& ctx)
{
    auto node = cursor.CurrentNode();
    assert(node.GetType() == NodeName::kTableConstructor);
    assert(ctx.IDInRange(tblId));

    const auto visFrom = node.GetEndPos();

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "Failed to go to first named child of table_constructor node");
        return;
    }

    do
    {
        node = cursor.CurrentNode();
        if (node.GetType() != NodeName::kField)
        {
            ctx.AddError(node, std::format(
                "Expected child of table_constructor node to be field, got '{}'", node.GetType()));

            continue;
        }

        if (!cursor.GoToFirstNamedChild())
        {
            ctx.AddError(node, "Failed to go to first named child of field node");

            continue;
        }

        node = cursor.CurrentNode();
        if (node.GetType() != NodeName::kIdentifier)
        {
            ctx.AddError(node, std::format(
                "Expected first child of field node to be identifier, got '{}'", node.GetType()));

            cursor.GoToParent();
            continue;
        }

        const auto identText = node.GetText();
        if (identText.empty())
        {
            ctx.AddError(node, "Identifier text was empty");

            cursor.GoToParent();
            continue;
        }

        const auto newSymId = ctx.model.AddFieldSymbol(identText, node.GetSourceLocation(),
            ctx.model.scopes.current, visFrom, tblId);

        if (!cursor.GoToNextNamedSibling())
        {
            ctx.AddError(node, "Failed to go to next named sibling of field node");

            cursor.GoToParent();
            continue;
        }

        const auto exprVal = ResolveExpressionValue(cursor, ctx);

        const auto refId = ctx.model.GetDeclarationReference(newSymId);
        assert(ctx.IDInRange(refId));
        const auto& ref = ctx.model.references[refId];
        assert(ctx.IDInRange(ref.value));
        auto& val = ctx.model.values[ref.value];

        val.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);

        cursor.GoToParent();

    } while (cursor.GoToNextNamedSibling());

    cursor.GoToParent();
}

bool AddFunctionDefinition(TreeCursor& cursor, FunctionID fnId, ParseContext& ctx)
{

}

void AddReturnValue(TreeCursor& cursor, FunctionID curFnId, ParseContext& ctx)
{
	assert(ctx.IDInRange(curFnId));

    auto node = cursor.CurrentNode();
    assert(node.GetType() == NodeName::kReturnStatement);

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "Failed to go to first named child of return_statement node");

        return;
	}

    size_t depth = 1;

	node = cursor.CurrentNode();
    if (node.GetType() != NodeName::kExpressionList)
    {
        ctx.AddError(node, std::format("Expected first child of return_statement node "
            "to be expression_list, got '{}'", node.GetType()));

        cursor.GoToParent(depth);
        return;
	}

    if (!cursor.GoToFirstNamedChild())
    {
        ctx.AddError(node, "Failed to go to first named child of expression_list node");

		cursor.GoToParent(depth);
        return;
    }
    ++depth;

    do
    {
		const auto exprVal = ResolveExpressionValue(cursor, ctx);

		auto& fn = ctx.model.functions[curFnId];
        assert(ctx.IDInRange(fn.returnValue));
        auto& retVal = ctx.model.values[fn.returnValue];

        if (retVal.IsCompound() && exprVal)
        {
			const auto compoundValId = retVal.type.Get<CompoundValueID>();
            assert(ctx.IDInRange(compoundValId));
        }

		retVal.type = (exprVal) ? exprVal : IDKey::Create<SentinelTypeID>(kNilLuaTypeId);

    } while (cursor.GoToNextNamedSibling());
}

IDKey ResolveExpressionValue(TreeCursor& cursor, ParseContext& ctx, bool precedingFnCall = false)
{
    auto node = cursor.CurrentNode();
    const auto type = node.GetType();

    if (type == NodeName::kParenthesizedExpression ||
        type == NodeName::kFunctionCall)
    {
        if (!cursor.GoToFirstNamedChild())
        {
            ctx.AddError(cursor, std::format(
                "failed to go to first named child of {} node", type));

            return;
        }

        const auto result = ResolveExpressionValue(cursor, ctx, type == NodeName::kFunctionCall);
        cursor.GoToParent();

        return result;
    }
    else if (type == NodeName::kNumber)
    {
        return IDKey::Create<SentinelTypeID>(kNativeNumberLuaTypeId);
    }
    else if (type == NodeName::kString)
    {
        return IDKey::Create<SentinelTypeID>(kNativeStringLuaTypeId);
    }
    else if (type == NodeName::kTrue || type == NodeName::kFalse)
    {
        return IDKey::Create<SentinelTypeID>(kNativeBooleanLuaTypeId);
    }
    else if (type == NodeName::kNil)
    {
        return IDKey::Create<SentinelTypeID>(kNilLuaTypeId);
    }
    else if (type == NodeName::kIdentifier)
    {
        const auto text = node.GetText();
        if (text.empty())
        {
            ctx.AddError(node, "identifier text was empty");
            return {};
        }

        const auto [_, refId] = ctx.model.FindVisibleSymbol(text,
            ctx.model.scopes.current, node.GetStartPos());
        if (!ctx.IDInRange(refId))
        {
            ctx.AddError(node, std::format(
                "No visible symbol found for identifier '{}'", text));

            return {};
        }

        const auto& ref = ctx.model.references[refId];
        assert(ctx.IDInRange(ref.value));
        const auto& val = ctx.model.values[ref.value];

        if (precedingFnCall && val.type.Is<FunctionID>())
        {
            // handle global syms

            const auto fnId = val.type.Get<FunctionID>();
            assert(ctx.IDInRange(fnId));
            const auto& fn = ctx.model.functions[fnId];
            assert(ctx.IDInRange(fn.returnValue));

            return ctx.model.values[fn.returnValue].type;
        }

        return ctx.model.values[ref.value].type;
    }
    else if (IsIndexExpressionNodeType(type))
    {
        const auto compoundSyms = ParsedCompoundSymbols::Parse(cursor, ctx.model.scopes.current,
            node.GetStartPos(), ctx);
        if (compoundSyms.symRefPairs.empty())
        {
            ctx.AddError(node, "Failed to parse compound symbol identifiers");

            return {};
        }

        for (const bool invoked : compoundSyms.invocations)
        {
            if (invoked)
            {
                // handle global syms
            }
        }

        const auto lastRefId = compoundSyms.symRefPairs.back().reference;
        assert(ctx.IDInRange(lastRefId));
        const auto& ref = ctx.model.references[lastRefId];
        assert(ctx.IDInRange(ref.value));
        const auto& val = ctx.model.values[ref.value];

        if (compoundSyms.invocations.back() && val.type.Is<FunctionID>())
        {
            const auto fnId = val.type.Get<FunctionID>();
            assert(ctx.IDInRange(fnId));
            const auto& fn = ctx.model.functions[fnId];
            assert(ctx.IDInRange(fn.returnValue));

            return ctx.model.values[fn.returnValue].type;
        }

        return ctx.model.values[ref.value].type;
    }
    else if (type == NodeName::kTableConstructor)
    {
        const TableID newTblId = ctx.MakeTable();

		AddTableFields(cursor, newTblId, ctx);

        return IDKey::Create(newTblId);
    }
    else if (type == NodeName::kFunctionDefinition)
    {
        if (!cursor.GoToFirstNamedChild())
        {
            ctx.AddError(cursor, "Failed to go to first named child of function_definition node");

            return {};
        }

        const FunctionID newFnId = ctx.MakeFunction();

        // fill out function

        cursor.GoToParent();

        if (precedingFnCall)
        {
            // handle global symbols

            const auto& fn = ctx.model.functions[newFnId];
            assert(ctx.IDInRange(fn.returnValue));

            return ctx.model.values[fn.returnValue].type;
        }

        return IDKey::Create(newFnId);
    }

    return {};
}

void ProcessBody(TreeCursor& cursor, ParseContext& ctx)
{
    do
    {
        auto node = cursor.CurrentNode();

        while (NodeEndsCurrentScope(node, ctx.model.scopes))
        {
            ctx.model.scopes.PopScope();
        }

        if (IsScopeNode(node))
        {
            ctx.model.scopes.PushScope(node.GetSourceLocation());
        }

        bool handled = false;

        const auto type = node.GetType();
        if (type == NodeName::kVariableDeclaration)
        {
            AddVariableDeclarations(cursor, ctx);
            handled = true;
        }
        else if (type == NodeName::kFunctionDeclaration)
        {
            handled = AddFunctionDeclaration(cursor, ctx);
        }
        else if (type == NodeName::kAssignmentStatement)
        {

        }
        else if (type == NodeName::kReturnStatement)
        {

        }

        if (!handled && cursor.GoToFirstChild())
        {
            BuildScopesAndGatherDeclarations(cursor, ctx);

            cursor.GoToParent();
        }

    } while (cursor.GoToNextNamedSibling());
}

void BuildScopesAndGatherSymbols(TreeCursor& cursor, ParseContext& ctx)
{
    do
    {
        auto node = cursor.CurrentNode();

        while (NodeEndsCurrentScope(node, ctx.model.scopes))
        {
            ctx.model.scopes.PopScope();
        }

        if (IsScopeNode(node))
        {
            ctx.model.scopes.PushScope(node.GetSourceLocation());
        }

        bool handled = false; 

        const auto type = node.GetType();
        if (type == NodeName::kVariableDeclaration)
        {
            AddVariableDeclarations(cursor, ctx);
            handled = true;
        }
        else if (type == NodeName::kFunctionDeclaration)
        {
            handled = AddFunctionDeclaration(cursor, ctx);
        }

        else if (type == NodeName::kAssignmentStatement)
        {

        }

        if (!handled && cursor.GoToFirstChild())
        {
            BuildScopesAndGatherDeclarations(cursor, ctx);

            cursor.GoToParent();
        }

    } while (cursor.GoToNextNamedSibling());

    ctx.scopes.current = kEnvScopeId;
}

} // ui

#endif