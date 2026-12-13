#include "../CatchUtils.h"
#include "../../ui/lua_text_editor/LuaChain.h"
#include "../../ui/lua_text_editor/LuaSourceParser.h"

#if IMGUI_ENABLED

namespace {

// Finds the first expression-statement chain: parses `src` as `x = <src>` and lowers the value.
ui::Chain LowerExpr(std::string_view expr)
{
    static std::string source;
    source = "local _ = ";
    source += expr;

    auto parser = ui::CreateUniqueTSParserPtr();
    REQUIRE(parser);
    REQUIRE(ts_parser_set_language(parser.get(), tree_sitter_lua()));

    // Leaked on purpose per call; nodes reference the tree and only live for this helper's result,
    // and Chain stores string_views into `source`, which is static.
    auto* tree = ts_parser_parse_string(parser.get(), nullptr, source.data(),
                                        static_cast<uint32_t>(source.size()));
    REQUIRE(tree);

    ui::TreeNode root(ts_tree_root_node(tree), source);

    // chunk -> variable_declaration -> assignment_statement -> expression_list -> value
    auto node = root;
    for (const char* type : { "variable_declaration", "assignment_statement", "expression_list" })
    {
        ui::TreeNode next;
        for (size_t i = 0; i < node.GetNamedChildCount(); ++i)
        {
            if (node.GetNamedChild(i).GetType() == type)
            {
                next = node.GetNamedChild(i);
                break;
            }
        }
        REQUIRE(next);
        node = next;
    }

    auto result = ui::Chain::Lower(node.GetNamedChild(0));
    ts_tree_delete(tree);

    return result;
}

} // unnamed

TEST_CASE("LuaChain lowering", "[ui][chain]")
{
    SECTION("identifier")
    {
        const auto c = LowerExpr("a");
        REQUIRE(c.links.size() == 1);
        CHECK(c.links[0].name == "a");
        CHECK(c.links[0].access == ui::IndexExpressionType::None);
        CHECK_FALSE(c.links[0].invoked);
    }

    SECTION("dot access")
    {
        const auto c = LowerExpr("a.b");
        REQUIRE(c.links.size() == 2);
        CHECK(c.links[0].name == "a");
        CHECK(c.links[1].name == "b");
        CHECK(c.links[1].access == ui::IndexExpressionType::Dot);
    }

    SECTION("method call")
    {
        const auto c = LowerExpr("a:b()");
        REQUIRE(c.links.size() == 2);
        CHECK(c.links[1].name == "b");
        CHECK(c.links[1].access == ui::IndexExpressionType::Method);
        CHECK(c.links[1].invoked);
        CHECK(c.links[1].argCount == 0);
    }

    SECTION("call then dot")
    {
        const auto c = LowerExpr("a.b(c).d");
        REQUIRE(c.links.size() == 3);
        CHECK(c.links[1].invoked);
        CHECK(c.links[1].argCount == 1);
        CHECK(c.links[2].name == "d");
        CHECK(c.links[2].access == ui::IndexExpressionType::Dot);
        CHECK_FALSE(c.links[2].invoked);
    }

    SECTION("bracket string key")
    {
        const auto c = LowerExpr("a[\"x\"]");
        REQUIRE(c.links.size() == 2);
        CHECK(c.links[1].name == "x");
        CHECK(c.links[1].access == ui::IndexExpressionType::Bracket);
        CHECK_FALSE(c.links[1].dynamic);
    }

    SECTION("bracket dynamic key")
    {
        const auto c = LowerExpr("a[i]");
        REQUIRE(c.links.size() == 2);
        CHECK(c.links[1].dynamic);
    }

    SECTION("LinkAt")
    {
        const auto c = LowerExpr("e:getPosition()");
        REQUIRE(c.links.size() == 2);
        CHECK(c.LinkAt(c.links[1].span.start + 2) == 1);
        CHECK(c.LinkAt(c.links[0].span.start) == 0);
    }

    SECTION("non-chain expression")
    {
        CHECK(LowerExpr("1 + 2").Empty());
    }
}

#endif
