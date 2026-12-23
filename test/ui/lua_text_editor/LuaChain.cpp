#include "LuaChain.h"

#if IMGUI_ENABLED
#include "../../scripting/parser/NodeName.h"

namespace ui {

namespace {

TreeNode GetFieldOrNamed(const TreeNode& node, std::string_view field, size_t namedIdx)
{
    if (auto child = node.GetChildField(field))
    {
        return child;
    }

    return node.GetNamedChild(namedIdx);
}

bool LowerImpl(const TreeNode& node, Chain& chain)
{
    const auto type = node.GetType();

    if (type == NodeName::kIdentifier)
    {
        ChainLink link;
        link.name = node.GetText();
        link.span = node.GetSourceLocation();
        chain.links.emplace_back(link);

        return true;
    }

    if (type == NodeName::kParenthesizedExpression)
    {
        const auto inner = node.GetNamedChild(0);
        return inner && LowerImpl(inner, chain);
    }

    if (type == NodeName::kFunctionCall)
    {
        const auto callee = GetFieldOrNamed(node, "name", 0);
        if (!callee || !LowerImpl(callee, chain) || chain.links.empty())
        {
            return false;
        }

        auto& last = chain.links.back();
        last.invoked = true;

        if (const auto args = node.GetChildField("arguments"))
        {
            last.argsSpan = args.GetSourceLocation();
            last.argSpans.clear();
            last.argLiteralTypes.clear();

            for (const auto& arg : args.GatherNamedChildren())
            {
                const auto argType = arg.GetType();
                if (argType == "comment")
                {
                    continue;
                }

                uint32_t literal = kInvalidLuaTypeId;
                if (argType == NodeName::kNumber) { literal = kNativeNumberLuaTypeId; }
                else if (argType == NodeName::kString) { literal = kNativeStringLuaTypeId; }
                else if (argType == NodeName::kTrue || argType == NodeName::kFalse)
                {
                    literal = kNativeBooleanLuaTypeId;
                }

                last.argSpans.push_back(arg.GetSourceLocation());
                last.argLiteralTypes.push_back(literal);
            }

            last.argCount = last.argSpans.size();
        }

        return true;
    }

    if (IsIndexExpressionNodeType(type))
    {
        const auto indexType = (type == NodeName::kDotIndexExpression) ? IndexExpressionType::Dot :
                               (type == NodeName::kMethodIndexExpression) ? IndexExpressionType::Method :
                               IndexExpressionType::Bracket;

        const auto lhs = GetFieldOrNamed(node, "table", 0);
        if (!lhs || !LowerImpl(lhs, chain))
        {
            return false;
        }

        const auto rhs = (indexType == IndexExpressionType::Method)
            ? GetFieldOrNamed(node, "method", 1)
            : GetFieldOrNamed(node, "field", 1);
        if (!rhs)
        {
            return false;
        }

        ChainLink link;
        link.access = indexType;
        link.span = rhs.GetSourceLocation();

        if (rhs.GetType() == NodeName::kIdentifier)
        {
            link.name = rhs.GetText();
            link.dynamic = (indexType == IndexExpressionType::Bracket);
        }
        else if (indexType == IndexExpressionType::Bracket &&
                 rhs.GetType() == NodeName::kString)
        {
            const auto content = rhs.GetNamedChild(0);
            link.name = (content && content.GetType() == NodeName::kStringContent)
                ? content.GetText()
                : std::string_view{};
        }
        else if (indexType == IndexExpressionType::Bracket)
        {
            link.name = rhs.GetText();
            link.dynamic = true;
        }
        else
        {
            return false;
        }

        chain.links.emplace_back(link);

        return true;
    }

    return false;
}

} // unnamed

int Chain::LinkAt(size_t byteOffset) const noexcept
{
    for (size_t i = 0; i < links.size(); ++i)
    {
        if (links[i].span.Contains(byteOffset))
        {
            return static_cast<int>(i);
        }
    }

    return -1;
}

Chain Chain::Lower(const TreeNode& node)
{
    Chain chain;
    if (!LowerImpl(node, chain))
    {
        return {};
    }

    chain.whole = node.GetSourceLocation();

    return chain;
}

} // ui

#endif
