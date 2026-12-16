#include "LuaDocument.h"

#if IMGUI_ENABLED
#include <algorithm>

namespace ui::lua {

namespace {

bool IsIdentChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

CompletionItem::Kind ToCompletionKind(SymbolKind kind)
{
    switch (kind)
    {
    case SymbolKind::Global: return CompletionItem::Kind::Global;
    case SymbolKind::Parameter: return CompletionItem::Kind::Parameter;
    case SymbolKind::LoopVariable: return CompletionItem::Kind::LoopVariable;
    default: return CompletionItem::Kind::Local;
    }
}

struct TextChain
{
    std::vector<std::string_view> names;        // head first
    size_t prefixStart = 0;                     // start of the partially typed word
    char accessor = 0;                          // '.' or ':' if completing a member, else 0
};

// Reads `a.b:c` backwards from the cursor. Works on incomplete text such as `e:getP`.
TextChain ScanChainBefore(std::string_view src, size_t offset)
{
    TextChain result;
    offset = std::min(offset, src.size());

    size_t pos = offset;
    while (pos > 0 && IsIdentChar(src[pos - 1]))
    {
        --pos;
    }
    result.prefixStart = pos;

    if (pos == 0 || (src[pos - 1] != '.' && src[pos - 1] != ':'))
    {
        return result;
    }

    // `..` is concatenation and `::` is a label, not member access
    if (pos >= 2 && src[pos - 2] == src[pos - 1])
    {
        return result;
    }

    result.accessor = src[pos - 1];
    --pos;

    std::vector<std::string_view> reversed;
    while (true)
    {
        size_t end = pos;
        while (pos > 0 && IsIdentChar(src[pos - 1]))
        {
            --pos;
        }

        if (pos == end)
        {
            result.accessor = 0; // `(x).` or `f().`: not handled
            return result;
        }

        reversed.push_back(src.substr(pos, end - pos));

        if (pos > 0 && src[pos - 1] == '.' && !(pos >= 2 && src[pos - 2] == '.'))
        {
            --pos;
            continue;
        }

        break;
    }

    result.names.assign(reversed.rbegin(), reversed.rend());
    return result;
}

} // unnamed

void Document::Clear()
{
    bound_ = {};
    resolved_ = {};
    diagnostics_.clear();
    executable_.clear();
    syntaxErrors_ = false;
}

void Document::Parse(std::string source, const ParsedLuaUserTypeInfo& userTypes)
{
    Clear();

    source_ = std::move(source);

    parser_ = CreateUniqueTSParserPtr();
    ts_parser_set_language(parser_.get(), tree_sitter_lua());

    tree_ = CreateUniqueTSTreePtr(parser_.get(), nullptr, source_);
    if (!tree_)
    {
        return;
    }

    const TreeNode root(ts_tree_root_node(tree_.get()), source_);
    syntaxErrors_ = root.HasErrors();

    bound_ = Bind(root, userTypes);
    resolved_ = Resolve(bound_, userTypes);
    executable_ = ApplyEraseSpans(source_, bound_.eraseSpans);

    diagnostics_ = bound_.diagnostics;
    diagnostics_.insert(diagnostics_.end(), resolved_.diagnostics.begin(), resolved_.diagnostics.end());
    std::stable_sort(diagnostics_.begin(), diagnostics_.end(),
                     [](const Diagnostic& a, const Diagnostic& b) { return a.span.start < b.span.start; });
}

ChainInfo Document::ChainAt(size_t byteOffset, const ParsedLuaUserTypeInfo& userTypes) const
{
    ChainInfo info;

    // Pick the innermost chain: nested chains (arguments) are inside outer ones.
    ChainID best{};
    size_t bestLength = std::numeric_limits<size_t>::max();

    for (size_t i = 0; i < bound_.chains.size(); ++i)
    {
        const ChainID id{ static_cast<uint32_t>(i) };
        const auto& chain = bound_.chains[id].chain;

        if (chain.LinkAt(byteOffset) >= 0 && chain.whole.Length() <= bestLength)
        {
            best = id;
            bestLength = chain.whole.Length();
        }
    }

    if (!best)
    {
        return info;
    }

    info.id = best;
    info.bound = &bound_.chains[best];
    info.resolved = &resolved_.chains[best];
    info.whole = info.bound->chain.whole;
    info.linkIndex = info.bound->chain.LinkAt(byteOffset);

    if (info.linkIndex >= 0 && static_cast<size_t>(info.linkIndex) < info.resolved->links.size())
    {
        const auto& link = info.resolved->links[info.linkIndex];
        info.typeName = TypeName(userTypes, link.typeId);
        info.parentTypeName = link.isMember ? TypeName(userTypes, link.parentTypeId) : std::string{};
    }

    return info;
}

std::vector<const Diagnostic*> Document::DiagnosticsAt(size_t byteOffset) const
{
    std::vector<const Diagnostic*> result;
    for (const auto& d : diagnostics_)
    {
        if (d.span.start > byteOffset)
        {
            break;
        }
        if (d.span.Contains(byteOffset))
        {
            result.push_back(&d);
        }
    }

    return result;
}

std::vector<const Diagnostic*> Document::DiagnosticsIn(size_t begin, size_t end) const
{
    std::vector<const Diagnostic*> result;
    const SourceLocation range{ begin, end };

    for (const auto& d : diagnostics_)
    {
        if (d.span.start >= end)
        {
            break;
        }
        if (d.span.Overlaps(range))
        {
            result.push_back(&d);
        }
    }

    return result;
}

Completions Document::CompletionsAt(size_t byteOffset, const ParsedLuaUserTypeInfo& userTypes) const
{
    Completions result;

    const auto text = ScanChainBefore(source_, byteOffset);

	result.prefixStart = text.prefixStart;

	// The cursor is inside or right before an existing word (`p.n|ew()`): that word is already
	// written, so there is nothing left to complete.
	if (byteOffset < source_.size() && IsIdentChar(source_[byteOffset]))
	{
		return result;
	}

    const std::string_view typed = std::string_view(source_).substr(
        text.prefixStart, std::min(byteOffset, source_.size()) - text.prefixStart);

    const auto startsWithTyped = [&](std::string_view name) {
        return name.size() >= typed.size() && name.substr(0, typed.size()) == typed;
    };

    if (text.accessor != 0 && !text.names.empty())
    {
        const auto scope = bound_.ScopeAt(text.prefixStart);
        uint32_t type = kInvalidLuaTypeId;

        const auto head = bound_.FindVisibleSymbol(text.names.front(), scope, text.prefixStart);
        if (head)
        {
            type = TypeOfSymbolAt(bound_, userTypes, head, text.prefixStart);
        }
        else if (const auto idx = userTypes.GetDataIndex(text.names.front()); idx.IsValid())
        {
            type = userTypes.GetUserTypeId(idx);
        }

        for (size_t i = 1; i < text.names.size() && type != kInvalidLuaTypeId; ++i)
        {
            type = MemberValueType(FindMember(userTypes, type, text.names[i]), false);
        }

        const auto idx = userTypes.GetDataIndex(type);
        if (!idx.IsValid())
        {
            return result;
        }

        const auto& names = userTypes.GetUserTypeFieldNames(idx);
        const auto& kinds = userTypes.GetUserTypeFieldMemberKinds(idx);
        const auto& results = userTypes.GetUserTypeFieldResultTypeIds(idx);

        for (size_t m = 0; m < names.size() && m < kinds.size(); ++m)
        {
            const bool isMethod = IsMemberKindMethodAccessed(kinds[m]);
            if ((text.accessor == ':') != isMethod || !startsWithTyped(names[m]))
            {
                continue;
            }

            // overloads are registered once per signature; list each name once
            const bool duplicate = std::any_of(result.items.begin(), result.items.end(),
                [&](const CompletionItem& i) { return i.name == names[m]; });
            if (duplicate)
            {
                continue;
            }

            CompletionItem item;
            item.name = names[m];
            item.kind = isMethod ? CompletionItem::Kind::Method : CompletionItem::Kind::Field;
			item.typeId = m < results.size() ? results[m] : kInvalidLuaTypeId;
            item.typeName = TypeName(userTypes, item.typeId);
            result.items.push_back(std::move(item));
        }

        return result;
    }

    if (text.accessor != 0)
    {
        return result;
    }

    // plain identifiers need at least one typed character before suggesting anything
    if (typed.empty())
    {
        return result;
    }

    // plain identifier: visible symbols, innermost scope first, then usertype names
    std::vector<std::string_view> seen;
    for (auto scope = bound_.ScopeAt(byteOffset); scope && scope.value < bound_.scopes.size();
         scope = bound_.scopes[scope].parent)
    {
        const auto& symbols = bound_.scopes[scope].symbols;
        for (auto it = symbols.rbegin(); it != symbols.rend(); ++it)
        {
            const auto& sym = bound_.symbols[*it];
            if (sym.visibleFrom > byteOffset || !startsWithTyped(sym.name) ||
                std::find(seen.begin(), seen.end(), sym.name) != seen.end())
            {
                continue;
            }

            seen.push_back(sym.name);

            CompletionItem item;
            item.name = std::string{ sym.name };
            item.kind = ToCompletionKind(sym.kind);
            item.typeId = TypeOfSymbolAt(bound_, userTypes, *it, byteOffset);
            item.typeName = TypeName(userTypes, item.typeId);
            result.items.push_back(std::move(item));
        }
    }

    for (const auto& name : userTypes.GetAllUserTypeNames())
    {
        if (startsWithTyped(name))
        {
            CompletionItem item;
            item.name = name;
            item.kind = CompletionItem::Kind::UserType;
            item.typeName = name;
            result.items.push_back(std::move(item));
        }
    }

    return result;
}

} // ui::lua

#endif
