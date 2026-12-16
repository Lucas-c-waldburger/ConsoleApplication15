#include "LuaResolver.h"

#if IMGUI_ENABLED
#include <algorithm>
#include <format>

namespace ui::lua {

namespace {

constexpr int kMaxDepth = 16;

bool IsStandardGlobal(std::string_view name)
{
    static constexpr std::string_view kNames[] = {
        "_G", "_ENV", "_VERSION", "assert", "collectgarbage", "dofile", "error", "getmetatable",
        "ipairs", "load", "loadfile", "next", "pairs", "pcall", "print", "rawequal", "rawget",
        "rawlen", "rawset", "require", "select", "setmetatable", "tonumber", "tostring", "type",
        "xpcall", "coroutine", "debug", "io", "math", "os", "package", "string", "table", "utf8",
        "self"
    };

    return std::find(std::begin(kNames), std::end(kNames), name) != std::end(kNames);
}

bool IsPrimitiveType(uint32_t typeId)
{
    return typeId == kNativeNumberLuaTypeId || typeId == kNativeBooleanLuaTypeId;
}

class Resolver
{
public:
    Resolver(const BindResult& bound, const ParsedLuaUserTypeInfo& userTypes) :
        b_(bound), ut_(userTypes) {}

    uint32_t SymbolTypeAt(SymbolID id, size_t offset, int depth) const
    {
        if (!id || id.value >= b_.symbols.size() || depth > kMaxDepth)
        {
            return kInvalidLuaTypeId;
        }

        const auto& sym = b_.symbols[id];
        if (sym.hintTypeId != kInvalidLuaTypeId)
        {
            return sym.hintTypeId;
        }

        const TypeSource* latest = nullptr;
        for (const auto& a : sym.assignments)
        {
            if (a.effectiveFrom <= offset)
            {
                latest = &a;
            }
        }

        return latest ? SourceType(*latest, depth) : kInvalidLuaTypeId;
    }

    ResolvedChain ResolveChain(ChainID id, int depth, ResolveResult* emit) const
    {
        ResolvedChain result;

        const auto& bc = b_.chains[id];
        const auto& links = bc.chain.links;
        result.links.resize(links.size());

        if (links.empty())
        {
            return result;
        }

        // head
        {
            const auto& link = links.front();
            auto& rl = result.links.front();

            if (bc.head)
            {
                rl.typeId = SymbolTypeAt(bc.head, link.span.start, depth);
            }
            else if (const auto idx = ut_.GetDataIndex(link.name); idx.IsValid())
            {
                rl.typeId = ut_.GetUserTypeId(idx);
            }
            else if (emit && !IsStandardGlobal(link.name) && 
                     !IsGlobalDeclaredAnywhere(link.name) &&
                     !(links.size() == 1 && (bc.activity & Activity::Write)))
            {
                Report(*emit, link.span, Severity::Warning,
                       std::format("Unrecognized symbol '{}'", link.name));
            }

            if (link.invoked)
            {
                rl.typeId = kInvalidLuaTypeId; // call results of plain functions are unknown
            }
        }

        for (size_t i = 1; i < links.size(); ++i)
        {
            ResolveLink(links[i], result.links[i - 1].typeId, result.links[i], emit);
        }

        return result;
    }

    void CheckHints(ResolveResult& out) const
    {
        for (size_t i = 0; i < b_.symbols.size(); ++i)
        {
            const SymbolID id{ static_cast<uint32_t>(i) };
            const auto& sym = b_.symbols[id];

            if (sym.hintTypeId == kInvalidLuaTypeId)
            {
                continue;
            }

            for (const auto& a : sym.assignments)
            {
                const auto assigned = SourceType(a, 0);
                if (assigned == kInvalidLuaTypeId || assigned == sym.hintTypeId)
                {
                    continue;
                }

                Report(out, a.span, Severity::Error,
                       std::format("Cannot assign '{}' to '{}' declared as '{}'",
                                   TypeName(ut_, assigned), sym.name, 
                                   TypeName(ut_, sym.hintTypeId)));
            }
        }
    }

    void CheckMemberAssignments(ResolveResult& out) const
    {
        for (const auto& ma : b_.memberAssignments)
        {
            if (ma.target.value >= out.chains.size())
            {
                continue;
            }

            const auto& rc = out.chains[ma.target];
            if (rc.links.empty())
            {
                continue;
            }

            const auto& last = rc.links.back();
            if (!last.isMember || IsMemberKindCallable(last.memberKind) ||
                last.typeId == kInvalidLuaTypeId)
            {
                continue;
            }

            const auto assigned = SourceType(ma.value, 0);
            if (assigned == kInvalidLuaTypeId || assigned == last.typeId)
            {
                continue;
            }
            if (ut_.GetDataIndex(assigned).IsValid() && ut_.GetDataIndex(last.typeId).IsValid())
            {
                continue; // inheritance isn't tracked
            }

            const auto& link = b_.chains[ma.target].chain.links.back();
            Report(out, ma.value.span, Severity::Error,
                   std::format("Cannot assign '{}' to '{}' of type '{}'",
                               TypeName(ut_, assigned), link.name, TypeName(ut_, last.typeId)));
        }
    }

private:
    // Globals are looked up
    bool IsGlobalDeclaredAnywhere(std::string_view name) const
    {
        for (const auto& sym : b_.symbols)
        {
            if (sym.kind == SymbolKind::Global && sym.name == name)
            {
                return true;
            }
        }
        return false;
    }

    uint32_t SourceType(const TypeSource& src, int depth) const
    {
        if (src.typeId == kNilTypeId)
        {
            return kInvalidLuaTypeId; // nil is compatible with every hint
        }
        if (src.typeId != kInvalidLuaTypeId)
        {
            return src.typeId;
        }
        if (src.chain && depth < kMaxDepth)
        {
            return ResolveChain(src.chain, depth + 1, nullptr).FinalType();
        }

        return kInvalidLuaTypeId;
    }

    static void Report(ResolveResult& out, SourceLocation span, Severity sev, std::string msg)
    {
        out.diagnostics.push_back(Diagnostic{ span, sev, std::move(msg) });
    }

    void ResolveLink(const ChainLink& link, uint32_t curType, ResolvedLink& out, 
                     ResolveResult* emit) const
    {
        out.typeId = kInvalidLuaTypeId;

        if (curType == kInvalidLuaTypeId || link.dynamic)
        {
            return;
        }

        if (IsPrimitiveType(curType))
        {
            if (emit)
            {
                Report(*emit, link.span, Severity::Error,
                       std::format("Cannot index into a '{}' value", TypeName(ut_, curType)));
            }
            return;
        }

        const auto typeIdx = ut_.GetDataIndex(curType);
        if (!typeIdx.IsValid())
        {
            return; // string, table, function, or an unregistered type: dynamic, so no checks
        }

        out.parentTypeId = curType;

        const auto member = FindMember(ut_, curType, link.name);
        if (!member.found)
        {
            if (emit)
            {
                Report(*emit, link.span, Severity::Error,
                       std::format("Unknown member '{}' on type '{}'", link.name,
                                   TypeName(ut_, curType)));
            }
            return;
        }

        const auto kind = member.kind;
        const uint32_t resultId = member.resultTypeId;

        out.isMember = true;
        out.memberKind = kind;

        const bool callable = IsMemberKindCallable(kind);

        if (emit)
        {
            if (link.access == IndexExpressionType::Method && !callable)
            {
                Report(*emit, link.span, Severity::Error,
                       std::format("'{}' is not a method; use '.' to access it", link.name));
            }
            else if (link.access == IndexExpressionType::Dot && 
                     IsMemberKindMethodAccessed(kind) && link.invoked)
            {
                Report(*emit, link.span, Severity::Error,
                       std::format("Use ':' to call method '{}'", link.name));
            }
            else if (link.invoked && !callable && resultId != kNativeFunctionLuaTypeId)
            {
                Report(*emit, link.span, Severity::Error,
                       std::format("'{}' is not callable", link.name));
            }
        }

        if (emit && link.invoked && callable &&
            !(link.access == IndexExpressionType::Dot && IsMemberKindMethodAccessed(kind)) &&
            !(link.access == IndexExpressionType::Method && kind == LuaUsertypeMemberKind::Constructor))
        {
            CheckArguments(link, member, *emit);
        }

        out.typeId = MemberValueType(member, link.invoked);
    }

    // A parameter type we can compare against: a native Lua type or a registered usertype.
    bool IsKnownParamType(uint32_t id) const
    {
        return id == kNativeNumberLuaTypeId || id == kNativeStringLuaTypeId ||
               id == kNativeBooleanLuaTypeId || id == kNativeTableLuaTypeId ||
               id == kNativeFunctionLuaTypeId || ut_.GetDataIndex(id).IsValid();
    }

    // Only definite mismatches are reported: unknown types and inheritance between
    // registered usertypes (not tracked) are always treated as compatible.
    bool ArgCompatible(uint32_t expected, uint32_t actual) const
    {
        if (expected == kInvalidLuaTypeId || actual == kInvalidLuaTypeId || expected == actual)
        {
            return true;
        }

        const auto isStringOrNumber = [](uint32_t t) {
            return t == kNativeNumberLuaTypeId || t == kNativeStringLuaTypeId;
        };
        if (isStringOrNumber(expected) && isStringOrNumber(actual))
        {
            return true; // Lua coerces between them
        }

        return ut_.GetDataIndex(expected).IsValid() && ut_.GetDataIndex(actual).IsValid();
    }

    uint32_t ArgumentType(const ChainLink& link, size_t i) const
    {
        if (i < link.argLiteralTypes.size() && link.argLiteralTypes[i] != kInvalidLuaTypeId)
        {
            return link.argLiteralTypes[i];
        }

        if (i < link.argSpans.size())
        {
            for (size_t c = 0; c < b_.chains.size(); ++c)
            {
                const ChainID id{ static_cast<uint32_t>(c) };
                if (b_.chains[id].chain.whole == link.argSpans[i])
                {
                    return ResolveChain(id, 1, nullptr).FinalType();
                }
            }
        }

        return kInvalidLuaTypeId;
    }

    void CheckArguments(const ChainLink& link, const MemberInfo& member, ResolveResult& out) const
    {
        if (member.signatures.empty())
        {
            return;
        }

        for (const auto& sig : member.signatures)
        {
            for (const auto id : sig)
            {
                if (!IsKnownParamType(id))
                {
                    return; // optional, variadic or otherwise opaque parameter: can't judge
                }
            }
        }

        std::vector<const std::vector<uint32_t>*> sameCount;
        for (const auto& sig : member.signatures)
        {
            if (sig.size() == link.argCount)
            {
                sameCount.push_back(&sig);
            }
        }

        if (sameCount.empty())
        {
            if (member.signatures.size() == 1)
            {
                Report(out, link.argsSpan, Severity::Error,
                       std::format("'{}' expects {} argument(s) but got {}", link.name,
                                   member.signatures.front().size(), link.argCount));
            }
            else
            {
                Report(out, link.argsSpan, Severity::Error,
                       std::format("No overload of '{}' takes {} argument(s)", link.name,
                                   link.argCount));
            }
            return;
        }

        std::vector<uint32_t> actual(link.argCount);
        for (size_t i = 0; i < actual.size(); ++i)
        {
            actual[i] = ArgumentType(link, i);
        }

        size_t firstBad = 0;
        for (const auto* sig : sameCount)
        {
            size_t bad = actual.size();
            for (size_t i = 0; i < actual.size(); ++i)
            {
                if (!ArgCompatible((*sig)[i], actual[i]))
                {
                    bad = i;
                    break;
                }
            }

            if (bad == actual.size())
            {
                return; // this signature fits
            }
            if (sig == sameCount.front())
            {
                firstBad = bad;
            }
        }

        const auto& expected = *sameCount.front();
        if (firstBad < link.argSpans.size())
        {
            Report(out, link.argSpans[firstBad], Severity::Error,
                   std::format("Argument {} of '{}' expects '{}' but got '{}'", firstBad + 1,
                               link.name, TypeName(ut_, expected[firstBad]),
                               TypeName(ut_, actual[firstBad])));
        }
    }

    const BindResult& b_;
    const ParsedLuaUserTypeInfo& ut_;
};

} // unnamed

std::string TypeName(const ParsedLuaUserTypeInfo& userTypes, uint32_t typeId)
{
    if (typeId == kNativeNumberLuaTypeId) { return "number"; }
    if (typeId == kNativeStringLuaTypeId) { return "string"; }
    if (typeId == kNativeBooleanLuaTypeId) { return "boolean"; }
    if (typeId == kNativeTableLuaTypeId) { return "table"; }
    if (typeId == kNativeFunctionLuaTypeId) { return "function"; }
    if (typeId == kNilTypeId) { return "nil"; }

    if (const auto idx = userTypes.GetDataIndex(typeId); idx.IsValid())
    {
        return userTypes.GetUserTypeName(idx);
    }

    return "unknown";
}

MemberInfo FindMember(const ParsedLuaUserTypeInfo& userTypes, uint32_t typeId, std::string_view name)
{
    MemberInfo info;

    const auto typeIdx = userTypes.GetDataIndex(typeId);
    if (!typeIdx.IsValid())
    {
        return info;
    }

    const auto& names = userTypes.GetUserTypeFieldNames(typeIdx);
    const auto& kinds = userTypes.GetUserTypeFieldMemberKinds(typeIdx);
    const auto& results = userTypes.GetUserTypeFieldResultTypeIds(typeIdx);
    const auto& args = userTypes.GetUserTypeFieldArgumentTypeIds(typeIdx);

    for (size_t m = 0; m < names.size(); ++m)
    {
        if (names[m] != name)
        {
            continue;
        }

        if (!info.found)
        {
            info.found = true;
            info.kind = m < kinds.size() ? kinds[m] : LuaUsertypeMemberKind::Field;
            info.resultTypeId = m < results.size() ? results[m] : kInvalidLuaTypeId;
        }

        if (m < args.size())
        {
            info.signatures.push_back(args[m]);
        }
    }

    return info;
}

uint32_t MemberValueType(const MemberInfo& member, bool invoked)
{
    if (!member.found)
    {
        return kInvalidLuaTypeId;
    }

    if (IsMemberKindCallable(member.kind))
    {
        return invoked ? member.resultTypeId : kNativeFunctionLuaTypeId;
    }

    return invoked ? kInvalidLuaTypeId : member.resultTypeId;
}

uint32_t TypeOfSymbolAt(const BindResult& bound, const ParsedLuaUserTypeInfo& userTypes,
                        SymbolID symbol, size_t byteOffset)
{
    return Resolver(bound, userTypes).SymbolTypeAt(symbol, byteOffset, 0);
}

ResolveResult Resolve(const BindResult& bound, const ParsedLuaUserTypeInfo& userTypes)
{
    ResolveResult result;
    const Resolver resolver(bound, userTypes);

    for (size_t i = 0; i < bound.chains.size(); ++i)
    {
        const ChainID id{ static_cast<uint32_t>(i) };
        result.chains.push_back(resolver.ResolveChain(id, 0, &result));
    }

    resolver.CheckHints(result);
    resolver.CheckMemberAssignments(result);

    std::stable_sort(result.diagnostics.begin(), result.diagnostics.end(),
                     [](const Diagnostic& a, const Diagnostic& b) { 
                         return a.span.start < b.span.start; 
                     });

    return result;
}

} // ui::lua

#endif
