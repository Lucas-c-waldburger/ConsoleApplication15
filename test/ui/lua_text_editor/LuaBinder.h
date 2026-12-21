#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include <string>
#include <string_view>
#include <vector>
#include "LuaChain.h"
#include "StrongIndex.h"
#include "../../scripting/ParsedLuaUserTypeInfo.h"

namespace ui::lua {

using ScopeID = StrongIndex<100>;
using SymbolID = StrongIndex<101>;
using ChainID = StrongIndex<102>;

template <typename T> using ScopeIDVector = StrongIndexVector<ScopeID, T>;
template <typename T> using SymbolIDVector = StrongIndexVector<SymbolID, T>;
template <typename T> using ChainIDVector = StrongIndexVector<ChainID, T>;

enum class SymbolKind
{
    Local,
    Global,
    Parameter,
    LoopVariable
};

struct Activity
{
    static constexpr uint8_t Read = 1 << 0;
    static constexpr uint8_t Write = 1 << 1;
};

namespace detail { struct NilLuaType; }
inline constexpr uint32_t kNilTypeId = TypeInfo<detail::NilLuaType>::hash32;

// A value assigned to a symbol (its initializer or a later `name = value`).
// Either a directly known type (literal) or a chain whose type is resolved later.
struct TypeSource
{
    size_t effectiveFrom = 0;                   // byte offset from which the assignment is in effect
    uint32_t typeId = kInvalidLuaTypeId;
    ChainID chain;                              // set when the value is an access chain
    SourceLocation span;                        // the value expression
};

struct BoundSymbol
{
    std::string_view name;
    SymbolKind kind = SymbolKind::Local;
    SourceLocation span;                        // the declaring identifier
    ScopeID scope;
    size_t visibleFrom = 0;                     // byte offset from which the symbol can be referenced
    uint32_t hintTypeId = kInvalidLuaTypeId;    // from a `name: Type` hint, if any
    SourceLocation hintSpan;                    // `: Type` (empty if no hint)
    std::vector<TypeSource> assignments;        // in source order; the declaration's initializer first
};

struct BoundScope
{
    ScopeID parent;
    SourceLocation span;
    std::vector<SymbolID> symbols;              // in declaration order
};

// A full access chain occurrence (`a`, `a.b`, `e:getPosition()`).
// Only the head link is resolved here; later links are members and are
// resolved against usertype info in a later stage.
// `activity` applies to the chain as a whole (for `a.b = 1` the write is to `b`, not `a`).
struct BoundChain
{
    Chain chain;
    ScopeID scope;
    uint8_t activity = Activity::Read;
    SymbolID head;                              // null if the head name isn't a declared symbol
};

// `a.b = value`: the target chain (more than one link) and the assigned value.
struct MemberAssignment
{
    ChainID target;
    TypeSource value;
};

enum class Severity
{
    Warning,
    Error
};

struct Diagnostic
{
    SourceLocation span;
    Severity severity = Severity::Error;
    std::string message;

    bool operator==(const Diagnostic&) const noexcept = default;
};

struct BindResult
{
    ScopeIDVector<BoundScope> scopes;
    SymbolIDVector<BoundSymbol> symbols;
    ChainIDVector<BoundChain> chains;
    std::vector<MemberAssignment> memberAssignments;
    std::vector<Diagnostic> diagnostics;

    // Sorted, non-overlapping spans that must be blanked before the script is given to Lua
    // (type hints and the `global` keyword).
    std::vector<SourceLocation> eraseSpans;

    // Spans for type hints not including ":" or whitespace (for colorizing)
    std::vector<SourceLocation> typeHintSpans;

    // Innermost scope containing the byte offset (null if there are no scopes).
    ScopeID ScopeAt(size_t byteOffset) const;

    // Latest declaration of `name` visible from `scope` at `byteOffset` (null if none).
    SymbolID FindVisibleSymbol(std::string_view name, ScopeID scope, size_t byteOffset) const;

    // Index of the chain whose link contains `byteOffset` (null if none).
    ChainID ChainAt(size_t byteOffset) const;
};

// Walks a tree rooted at a `chunk` node. `root.source` must outlive the result.
BindResult Bind(const TreeNode& root, const ParsedLuaUserTypeInfo& userTypes);

// Replaces erased spans so the result is valid Lua. With `preserveLayout`, characters are
// replaced by spaces (newlines are kept), so every byte offset and line number stays the same.
std::string ApplyEraseSpans(std::string_view source, const std::vector<SourceLocation>& spans,
                            bool preserveLayout = true);

} // ui::lua

#endif
