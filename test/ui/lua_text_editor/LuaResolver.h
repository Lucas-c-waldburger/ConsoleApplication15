#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include <string>
#include <vector>
#include "LuaBinder.h"

namespace ui::lua {

struct ResolvedLink
{
    uint32_t typeId = kInvalidLuaTypeId;        // type of the chain up to and including this link
    uint32_t parentTypeId = kInvalidLuaTypeId;  // usertype this link was looked up on (members only)
    bool isMember = false;                      // matched a registered usertype member
    LuaUsertypeMemberKind memberKind = LuaUsertypeMemberKind::Field; // valid if isMember
};

struct ResolvedChain
{
    std::vector<ResolvedLink> links;            // one per ChainLink

    uint32_t FinalType() const noexcept
    {
        return links.empty() ? kInvalidLuaTypeId : links.back().typeId;
    }
};

struct ResolveResult
{
    ChainIDVector<ResolvedChain> chains;        // parallel to BindResult::chains
    std::vector<Diagnostic> diagnostics;        // resolver diagnostics only; sorted by start
};

// Resolves the type of every chain and reports problems. An unresolved type never produces a
// diagnostic by itself; it only suppresses diagnostics further along the chain.
ResolveResult Resolve(const BindResult& bound, const ParsedLuaUserTypeInfo& userTypes);

// Type of a symbol at a byte offset: its type hint if it has one, otherwise the latest
// assignment in effect at that offset. kInvalidLuaTypeId if unknown.
uint32_t TypeOfSymbolAt(const BindResult& bound, const ParsedLuaUserTypeInfo& userTypes,
                        SymbolID symbol, size_t byteOffset);

// Display name for a type id ("number", a usertype name, or "unknown").
std::string TypeName(const ParsedLuaUserTypeInfo& userTypes, uint32_t typeId);

struct MemberInfo
{
    bool found = false;
    LuaUsertypeMemberKind kind = LuaUsertypeMemberKind::Field;
    uint32_t resultTypeId = kInvalidLuaTypeId;
    std::vector<std::vector<uint32_t>> signatures; // one entry per registration of this name (overloads)
};

// Looks up `name` on a registered usertype. Overloads are registered once per signature; the
// kind and result type come from the first one and `signatures` holds all of them.
MemberInfo FindMember(const ParsedLuaUserTypeInfo& userTypes, uint32_t typeId, std::string_view name);

// Type produced by reading a member, optionally invoking it to get return type.
uint32_t MemberValueType(const MemberInfo& member, bool invoked);

} // ui::lua

#endif
