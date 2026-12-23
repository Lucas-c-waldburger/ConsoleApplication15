#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include <memory>
#include <span>
#include <string>
#include <vector>
#include "LuaResolver.h"
#include "../../scripting/parser/TreePointers.h"

namespace ui::lua {

struct ChainInfo
{
    ChainID id;
    int linkIndex = -1;                         // link under the cursor, -1 if between links
    const BoundChain* bound = nullptr;
    const ResolvedChain* resolved = nullptr;
    SourceLocation whole;                       // the full symbol, e.g. `e:getPosition()`
    std::string typeName;                       // type of the chain up to the cursor link
    std::string parentTypeName;                 // usertype the cursor link is a member of, if any

    explicit operator bool() const noexcept { return bound != nullptr; }
};

struct CompletionItem
{
    enum class Kind
    {
        Local,
        Global,
        Parameter,
        LoopVariable,
        Field,
        Method,
        UserType
    };

    std::string name;
    std::string typeName;
    Kind kind = Kind::Local;
	uint32_t typeId = kInvalidLuaTypeId;
};

struct Completions
{
    std::vector<CompletionItem> items;
    size_t prefixStart = 0;
};

// Parsed, bound and resolved view of one Lua source text.
// All queries use byte offsets into the original (un-erased) source text.
class Document
{
public:
    Document() = default;
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;
    // Non-movable: bound/resolved data holds string_views into source_.
    Document(Document&&) = delete;
    Document& operator=(Document&&) = delete;

    // Re-parses from scratch. `userTypes` must outlive the document.
    void Parse(std::string source, const ParsedLuaUserTypeInfo& userTypes);

    const std::string& Source() const noexcept { return source_; }

    // Valid Lua with type hints and `global` removed; same size and layout as Source().
    std::string ExecutableSource() const noexcept { return executable_; }

    bool HasSyntaxErrors() const noexcept { return syntaxErrors_; }

    const BindResult& Bound() const noexcept { return bound_; }
    const ResolveResult& Resolved() const noexcept { return resolved_; }

    // Binder and resolver diagnostics combined, sorted by start.
    const std::vector<Diagnostic>& Diagnostics() const noexcept { return diagnostics_; }

    // The access chain containing the byte offset, with types for the link under it.
    ChainInfo ChainAt(size_t byteOffset, const ParsedLuaUserTypeInfo& userTypes) const;

    // Diagnostics whose span contains the offset.
    std::vector<const Diagnostic*> DiagnosticsAt(size_t byteOffset) const;

    // Diagnostics overlapping [begin, end), for drawing squiggles in a visible range.
    std::vector<const Diagnostic*> DiagnosticsIn(size_t begin, size_t end) const;

    // Suggestions for the text before the cursor: after `x.` or `x:` the members of x's type,
    // otherwise the symbols visible at the offset and registered usertype names.
    //std::vector<CompletionItem> CompletionsAt(size_t byteOffset) const;
    Completions CompletionsAt(size_t byteOffset, const ParsedLuaUserTypeInfo& userTypes) const;

    void Clear();

private:
    std::string source_;
    std::string executable_;
    bool syntaxErrors_ = false;

    UniqueTSParserPtr parser_;
    UniqueTSTreePtr tree_;

    BindResult bound_;
    ResolveResult resolved_;
    std::vector<Diagnostic> diagnostics_;
};

} // ui::lua

#endif
