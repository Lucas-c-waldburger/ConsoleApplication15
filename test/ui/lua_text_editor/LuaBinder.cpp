#include "LuaBinder.h"

#if IMGUI_ENABLED
#include "../../scripting/parser/NodeName.h"
#include "../../scripting/parser/TreeNode.h"
#include <algorithm>
#include <format>
#include <limits>

namespace ui::lua {

namespace {

constexpr std::string_view kImplicitVariableDeclaration = "implicit_variable_declaration";
constexpr std::string_view kForGenericClause = "for_generic_clause";
constexpr std::string_view kForNumericClause = "for_numeric_clause";

void NormalizeSpans(std::vector<SourceLocation>& spans)
{
    std::erase_if(spans, [](const SourceLocation& s) { return s.end <= s.start; });
    std::sort(spans.begin(), spans.end());

    std::vector<SourceLocation> merged;
    for (const auto& s : spans)
    {
        if (!merged.empty() && s.start <= merged.back().end)
        {
            merged.back().end = std::max(merged.back().end, s.end);
        }
        else
        {
            merged.push_back(s);
        }
    }
    spans = std::move(merged);
}

bool IsChainNodeType(std::string_view type)
{
    return type == NodeName::kIdentifier || type == NodeName::kFunctionCall || IsIndexExpressionNodeType(type);
}

class Binder
{
public:
    Binder(const ParsedLuaUserTypeInfo& userTypes, BindResult& out) : ut_(userTypes), out_(out) {}

    ScopeID PushScope(SourceLocation span)
    {
        const ScopeID id{ static_cast<uint32_t>(out_.scopes.size()) };
        BoundScope scope;
        scope.parent = cur_;
        scope.span = span;
        out_.scopes.push_back(std::move(scope));
        cur_ = id;
        return id;
    }

    void PopScope()
    {
        if (cur_)
        {
            cur_ = out_.scopes[cur_].parent;
        }
    }

    SymbolID Declare(std::string_view name, SymbolKind kind, SourceLocation span, size_t visibleFrom,
                     uint32_t hintTypeId = kInvalidLuaTypeId, SourceLocation hintSpan = {})
    {
        if (!cur_)
        {
            return {};
        }

        const SymbolID id{ static_cast<uint32_t>(out_.symbols.size()) };
        BoundSymbol sym;
        sym.name = name;
        sym.kind = kind;
        sym.span = span;
        sym.scope = cur_;
        sym.visibleFrom = visibleFrom;
        sym.hintTypeId = hintTypeId;
        sym.hintSpan = hintSpan;
        out_.symbols.push_back(std::move(sym));
        out_.scopes[cur_].symbols.push_back(id);
        return id;
    }

    SymbolID DeclareImplicitGlobal(std::string_view name, SourceLocation span, size_t visibleFrom)
    {
        if (out_.scopes.empty())
        {
            return {};
        }

        const auto saved = cur_;
        cur_ = ScopeID{ 0 };
        const auto id = Declare(name, SymbolKind::Global, span, visibleFrom);
        cur_ = saved;
        return id;
    }

    void Error(SourceLocation span, std::string message)
    {
        out_.diagnostics.push_back({ span, Severity::Error, std::move(message) });
    }

    void Erase(SourceLocation span)
    {
        out_.eraseSpans.push_back(span);
    }

    void AddTypeHintSpan(SourceLocation span)
    {
        out_.typeHintSpans.push_back(span);
	}

    uint32_t ResolveTypeHint(const TreeNode& typeNode)
    {
        const auto text = typeNode.GetText();

        if (text == "number") { return kNativeNumberLuaTypeId; }
        if (text == "boolean") { return kNativeBooleanLuaTypeId; }
        if (text == "string") { return kNativeStringLuaTypeId; }
        if (text == "table") { return kNativeTableLuaTypeId; }
        if (text == "function") { return kNativeFunctionLuaTypeId; }

        if (const auto idx = ut_.GetDataIndex(text); idx.IsValid())
        {
            return ut_.GetUserTypeId(idx);
        }

        Error(typeNode.GetSourceLocation(), std::format("Unknown type '{}'", text));
        return kInvalidLuaTypeId;
    }

    SymbolID DeclareTyped(const TreeNode& node, SymbolKind kind, size_t visibleFrom)
    {
        if (node.GetType() == NodeName::kIdentifier)
        {
            return Declare(node.GetText(), kind, node.GetSourceLocation(), visibleFrom);
        }

        const auto ident = node.GetChildField("identifier");
        if (!ident)
        {
            return {};
        }

        uint32_t hint = kInvalidLuaTypeId;
        SourceLocation hintSpan;
        if (const auto type = node.GetChildField("type"))
        {
            hint = ResolveTypeHint(type);
            hintSpan = { ident.GetEndPos(), type.GetEndPos() };
            Erase(hintSpan);
			AddTypeHintSpan(type.GetSourceLocation());
        }

        return Declare(ident.GetText(), kind, ident.GetSourceLocation(), visibleFrom, hint, hintSpan);
    }

    void VisitChildren(const TreeNode& node)
    {
        const auto count = node.GetNamedChildCount();
        for (size_t i = 0; i < count; ++i)
        {
            Visit(node.GetNamedChild(i));
        }
    }

    void Visit(const TreeNode& node)
    {
        if (!node)
        {
            return;
        }

        const auto type = node.GetType();

        if (type == NodeName::kChunk || type == NodeName::kBlock)
        {
            SourceLocation span = node.GetSourceLocation();
            if (type == NodeName::kChunk)
            {
                span = { 0, node.source.size() };
            }
            else if (const auto next = ts_node_next_sibling(node.node); !ts_node_is_null(next))
            {
                span.end = std::max<size_t>(span.end, ts_node_start_byte(next));
            }

            PushScope(span);
            VisitChildren(node);
            PopScope();
        }
        else if (type == NodeName::kVariableDeclaration)
        {
            VisitVariableDeclaration(node);
        }
        else if (type == kImplicitVariableDeclaration)
        {
            Erase(node.GetSourceLocation());
        }
        else if (type == NodeName::kParameters)
        {
            // only reached for incomplete functions (error recovery); complete ones are handled by VisitFunctionBody
            for (const auto& p : node.GatherNamedChildren())
            {
                const auto pType = p.GetType();
                if (pType == NodeName::kTypedIdentifier || pType == NodeName::kIdentifier)
                {
                    DeclareTyped(p, SymbolKind::Parameter, node.GetEndPos());
                }
            }
        }
        else if (type == NodeName::kFunctionDeclaration)
        {
            VisitFunctionDeclaration(node);
        }
        else if (type == NodeName::kFunctionDefinition)
        {
            VisitFunctionBody(node, false);
        }
        else if (type == NodeName::kAssignmentStatement)
        {
            VisitAssignment(node);
        }
        else if (type == NodeName::kForStatement)
        {
            VisitFor(node);
        }
        else if (type == NodeName::kField)
        {
            VisitTableField(node);
        }
        else if (IsChainNodeType(type))
        {
            VisitChainExpression(node, Activity::Read);
        }
        else
        {
            VisitChildren(node);
        }
    }

    TypeSource MakeTypeSource(const TreeNode& expr, size_t effectiveFrom)
    {
        TypeSource ts;
        ts.effectiveFrom = effectiveFrom;
        ts.span = expr.GetSourceLocation();

        const auto type = expr.GetType();
        if (type == NodeName::kNumber) { ts.typeId = kNativeNumberLuaTypeId; }
        else if (type == NodeName::kString) { ts.typeId = kNativeStringLuaTypeId; }
        else if (type == NodeName::kTrue || type == NodeName::kFalse) { ts.typeId = kNativeBooleanLuaTypeId; }
        else if (type == NodeName::kNil) { ts.typeId = kNilTypeId; }
        else if (type == NodeName::kTableConstructor) { ts.typeId = kNativeTableLuaTypeId; }
        else if (type == NodeName::kFunctionDefinition) { ts.typeId = kNativeFunctionLuaTypeId; }
        else
        {
            for (size_t i = out_.chains.size(); i-- > 0;)
            {
                const ChainID id{ static_cast<uint32_t>(i) };
                if (out_.chains[id].chain.whole == ts.span)
                {
                    ts.chain = id;
                    break;
                }
            }
        }

        return ts;
    }

    void VisitVariableDeclaration(const TreeNode& node)
    {
        const bool isGlobal = node.GetChild(0).GetText() == NodeName::kGlobal;
        const auto kind = isGlobal ? SymbolKind::Global : SymbolKind::Local;

        TreeNode nameList;
        TreeNode exprList;
        bool hasInitializer = false;

        for (const auto& child : node.GatherNamedChildren())
        {
            const auto type = child.GetType();
            if (type == NodeName::kVariableList)
            {
                nameList = child;
            }
            else if (type == NodeName::kAssignmentStatement)
            {
                hasInitializer = true;
                for (const auto& sub : child.GatherNamedChildren())
                {
                    if (sub.GetType() == NodeName::kVariableList) { nameList = sub; }
                    else if (sub.GetType() == NodeName::kExpressionList) { exprList = sub; }
                }
            }
        }

        if (isGlobal)
        {
            Erase(hasInitializer ? node.GetChild(0).GetSourceLocation() : node.GetSourceLocation());
        }

        std::vector<TreeNode> values;
        if (exprList)
        {
            Visit(exprList);
            values = exprList.GatherNamedChildren();
        }

        if (!nameList)
        {
            return;
        }

        const size_t end = node.GetEndPos();
        size_t index = 0;
        for (const auto& nameNode : nameList.GatherNamedChildren())
        {
            const auto type = nameNode.GetType();
            if (type != NodeName::kTypedIdentifier && type != NodeName::kIdentifier)
            {
                continue;
            }

            const auto id = DeclareTyped(nameNode, kind, end);
            if (id && index < values.size())
            {
                out_.symbols[id].assignments.push_back(MakeTypeSource(values[index], end));
            }
            ++index;
        }
    }

    void VisitFunctionDeclaration(const TreeNode& node)
    {
        const auto keyword = node.GetChild(0).GetText();
        const bool isLocal = keyword == NodeName::kLocal;
        const bool isGlobal = keyword == NodeName::kGlobal;
        const auto nameNode = node.GetChildField("name");

        if (!nameNode)
        {
            VisitFunctionBody(node, false);
            return;
        }

        if (isLocal || isGlobal)
        {
            if (isGlobal)
            {
                Erase(node.GetChild(0).GetSourceLocation());
            }

            const auto id = Declare(nameNode.GetText(), isLocal ? SymbolKind::Local : SymbolKind::Global,
                                    nameNode.GetSourceLocation(), nameNode.GetStartPos());
            if (id)
            {
                TypeSource ts;
                ts.effectiveFrom = nameNode.GetStartPos();
                ts.typeId = kNativeFunctionLuaTypeId;
                ts.span = node.GetSourceLocation();
                out_.symbols[id].assignments.push_back(ts);
            }

            VisitFunctionBody(node, false);
            return;
        }

        const size_t chainsBefore = out_.chains.size();
        VisitChainExpression(nameNode, Activity::Write);

        if (nameNode.GetType() == NodeName::kIdentifier && out_.chains.size() > chainsBefore)
        {
            auto& bc = out_.chains.back();
            if (!bc.head)
            {
                bc.head = DeclareImplicitGlobal(nameNode.GetText(), nameNode.GetSourceLocation(), nameNode.GetEndPos());
            }

            if (bc.head)
            {
                TypeSource ts;
                ts.effectiveFrom = nameNode.GetEndPos();
                ts.typeId = kNativeFunctionLuaTypeId;
                ts.span = node.GetSourceLocation();
                out_.symbols[bc.head].assignments.push_back(ts);
            }
        }

        VisitFunctionBody(node, nameNode.GetType() == NodeName::kMethodIndexExpression);
    }

    void VisitFunctionBody(const TreeNode& node, bool implicitSelf)
    {
        PushScope(node.GetSourceLocation());

        const auto params = node.GetChildField("parameters");
        const size_t visibleFrom = params ? params.GetEndPos() : node.GetStartPos();

        if (implicitSelf)
        {
            Declare("self", SymbolKind::Parameter, { node.GetStartPos(), node.GetStartPos() }, visibleFrom);
        }

        if (params)
        {
            for (const auto& p : params.GatherNamedChildren())
            {
                const auto type = p.GetType();
                if (type == NodeName::kTypedIdentifier || type == NodeName::kIdentifier)
                {
                    DeclareTyped(p, SymbolKind::Parameter, visibleFrom);
                }
            }
        }

        Visit(node.GetChildField("body"));
        PopScope();
    }

    void VisitAssignment(const TreeNode& node)
    {
        TreeNode targetList;
        TreeNode exprList;
        for (const auto& child : node.GatherNamedChildren())
        {
            if (child.GetType() == NodeName::kVariableList) { targetList = child; }
            else if (child.GetType() == NodeName::kExpressionList) { exprList = child; }
        }

        std::vector<TreeNode> values;
        if (exprList)
        {
            Visit(exprList);
            values = exprList.GatherNamedChildren();
        }

        if (!targetList)
        {
            return;
        }

        const size_t end = node.GetEndPos();
        size_t index = 0;
        for (const auto& target : targetList.GatherNamedChildren())
        {
            const size_t chainsBefore = out_.chains.size();
            VisitChainExpression(target, Activity::Write);

            if (out_.chains.size() > chainsBefore)
            {
                auto& bc = out_.chains.back();
                if (bc.chain.links.size() == 1 && !bc.chain.links.front().invoked &&
                    bc.chain.whole == target.GetSourceLocation())
                {
                    const auto& link = bc.chain.links.front();
                    if (!bc.head)
                    {
                        bc.head = DeclareImplicitGlobal(link.name, link.span, end);
                    }

                    if (bc.head && index < values.size())
                    {
                        const auto head = bc.head;
                        out_.symbols[head].assignments.push_back(MakeTypeSource(values[index], end));
                    }
                }
                else if (bc.chain.links.size() > 1 && !bc.chain.links.back().invoked &&
                         bc.chain.whole == target.GetSourceLocation() && index < values.size())
                {
                    const ChainID targetId{ static_cast<uint32_t>(out_.chains.size() - 1) };
                    out_.memberAssignments.push_back({ targetId, MakeTypeSource(values[index], end) });
                }
            }
            ++index;
        }
    }

    void VisitFor(const TreeNode& node)
    {
        PushScope(node.GetSourceLocation());

        const auto clause = node.GetChildField("clause");
        if (clause)
        {
            const auto type = clause.GetType();
            const size_t clauseEnd = clause.GetEndPos();

            if (type == kForNumericClause)
            {
                Visit(clause.GetChildField("start"));
                Visit(clause.GetChildField("end"));
                Visit(clause.GetChildField("step"));
                if (const auto name = clause.GetChildField("name"))
                {
                    DeclareTyped(name, SymbolKind::LoopVariable, clauseEnd);
                }
            }
            else if (type == kForGenericClause)
            {
                for (const auto& child : clause.GatherNamedChildren())
                {
                    if (child.GetType() == NodeName::kExpressionList)
                    {
                        Visit(child);
                    }
                }
                for (const auto& child : clause.GatherNamedChildren())
                {
                    if (child.GetType() == NodeName::kVariableList)
                    {
                        for (const auto& name : child.GatherNamedChildren())
                        {
                            DeclareTyped(name, SymbolKind::LoopVariable, clauseEnd);
                        }
                    }
                }
            }
        }

        Visit(node.GetChildField("body"));
        PopScope();
    }

    void VisitTableField(const TreeNode& node)
    {
        const auto name = node.GetChildField("name");
        const auto value = node.GetChildField("value");
        if (name && value && name.GetType() == NodeName::kIdentifier &&
            name.GetStartPos() == node.GetStartPos())
        {
            Visit(value);
            return;
        }

        VisitChildren(node);
    }

    void VisitChainExpression(const TreeNode& node, uint8_t activity)
    {
        auto chain = Chain::Lower(node);
        if (chain.Empty())
        {
            VisitChildren(node);
            return;
        }

        BoundChain bc;
        bc.scope = cur_;
        bc.activity = activity;
        const auto& first = chain.links.front();
        bc.head = out_.FindVisibleSymbol(first.name, cur_, first.span.start);
        bc.chain = std::move(chain);
        out_.chains.push_back(std::move(bc));

        VisitChainOperands(node);
    }

    void VisitOperand(const TreeNode& node)
    {
        if (!node)
        {
            return;
        }

        if (IsChainNodeType(node.GetType()))
        {
            VisitChainOperands(node);
        }
        else
        {
            Visit(node);
        }
    }

    void VisitChainOperands(const TreeNode& node)
    {
        const auto type = node.GetType();
        if (type == NodeName::kFunctionCall)
        {
            if (const auto args = node.GetChildField("arguments"))
            {
                if (args.GetType() == NodeName::kArguments)
                {
                    VisitChildren(args);
                }
                else
                {
                    Visit(args);
                }
            }
            VisitOperand(node.GetChildField("name"));
        }
        else if (type == NodeName::kDotIndexExpression || type == NodeName::kMethodIndexExpression)
        {
            VisitOperand(node.GetChildField("table"));
        }
        else if (type == NodeName::kBracketIndexExpression)
        {
            VisitOperand(node.GetChildField("table"));
            if (const auto key = node.GetChildField("field"); key && key.GetType() != NodeName::kString)
            {
                Visit(key);
            }
        }
    }

private:
    const ParsedLuaUserTypeInfo& ut_;
    BindResult& out_;
    ScopeID cur_;
};

} // anonymous

ScopeID BindResult::ScopeAt(size_t byteOffset) const
{
    ScopeID best;
    size_t bestLength = std::numeric_limits<size_t>::max();

    for (size_t i = 0; i < scopes.size(); ++i)
    {
        const ScopeID id{ static_cast<uint32_t>(i) };
        const auto& span = scopes[id].span;
        if (span.Contains(byteOffset) && span.Length() <= bestLength)
        {
            best = id;
            bestLength = span.Length();
        }
    }

    return best;
}

SymbolID BindResult::FindVisibleSymbol(std::string_view name, ScopeID scope, size_t byteOffset) const
{
    for (auto s = scope; s && s.value < scopes.size(); s = scopes[s].parent)
    {
        const auto& syms = scopes[s].symbols;
        for (size_t i = syms.size(); i-- > 0;)
        {
            const auto& sym = symbols[syms[i]];
            if (sym.name == name && sym.visibleFrom <= byteOffset)
            {
                return syms[i];
            }
        }
    }

    return {};
}

ChainID BindResult::ChainAt(size_t byteOffset) const
{
    for (size_t i = 0; i < chains.size(); ++i)
    {
        const ChainID id{ static_cast<uint32_t>(i) };
        if (chains[id].chain.LinkAt(byteOffset) >= 0)
        {
            return id;
        }
    }

    return {};
}

BindResult Bind(const TreeNode& root, const ParsedLuaUserTypeInfo& userTypes)
{
    BindResult result;
    Binder binder(userTypes, result);

    if (root.GetType() != NodeName::kChunk)
    {
        binder.PushScope({ 0, root.source.size() });
    }

    binder.Visit(root);
    NormalizeSpans(result.eraseSpans);
    return result;
}

std::string ApplyEraseSpans(std::string_view source, const std::vector<SourceLocation>& spans, bool preserveLayout)
{
    std::string result(source);

    if (preserveLayout)
    {
        for (const auto& span : spans)
        {
            const size_t end = std::min(span.end, result.size());
            for (size_t i = span.start; i < end; ++i)
            {
                if (result[i] != '\n' && result[i] != '\r')
                {
                    result[i] = ' ';
                }
            }
        }
        return result;
    }

    for (auto it = spans.rbegin(); it != spans.rend(); ++it)
    {
        if (it->start < result.size() && it->end > it->start)
        {
            result.erase(it->start, std::min(it->end, result.size()) - it->start);
        }
    }
    return result;
}

} // ui::lua

#endif
