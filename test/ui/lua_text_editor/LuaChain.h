#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include <vector>
#include <string_view>
#include "../../scripting/parser/ParseUtilities.h"
#include "../../scripting/parser/SourceLocation.h"
#include "../../scripting/parser/TreeNode.h"

namespace ui {

using namespace lua;

// One element of an access chain such as `a.b:c(x)["d"]`.
struct ChainLink
{
    std::string_view name;                          // identifier text, string key content, or raw text if dynamic
    SourceLocation span;                            // span of this link's own token
    IndexExpressionType access = IndexExpressionType::None; // how it is reached from the previous link
    bool invoked = false;                           // directly followed by a call
    bool dynamic = false;                           // bracket index that isn't a string literal (a[i])
    size_t argCount = 0;                            // valid when invoked
    SourceLocation argsSpan;                        // valid when invoked
    std::vector<SourceLocation> argSpans;           // valid when invoked; one per argument
    std::vector<uint32_t> argLiteralTypes;          // parallel to argSpans; kInvalidLuaTypeId unless a number/string/boolean literal
};

struct Chain
{
    std::vector<ChainLink> links;
    SourceLocation whole;

    bool Empty() const noexcept { return links.empty(); }
    explicit operator bool() const noexcept { return !links.empty(); }

    // Index of the link whose token contains the byte offset, or -1.
    int LinkAt(size_t byteOffset) const noexcept;

    // Lowers an identifier, index expression or function call node.
    // Returns an empty chain if the node isn't a pure access chain.
    static Chain Lower(const TreeNode& node);
};

} // ui

#endif
