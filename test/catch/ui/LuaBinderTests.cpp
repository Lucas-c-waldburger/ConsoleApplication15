#include "../CatchUtils.h"
#include "../../ui/lua_text_editor/LuaBinder.h"
#include "../../ui/lua_text_editor/LuaSourceParser.h"

#if IMGUI_ENABLED

namespace {

struct BoundDoc
{
    std::string source;
    ui::UniqueTSParserPtr parser;
    ui::UniqueTSTreePtr tree;
    ui::lua::BindResult result;
};

std::unique_ptr<BoundDoc> BindSource(std::string src, const ParsedLuaUserTypeInfo& types)
{
    auto doc = std::make_unique<BoundDoc>();
    doc->source = std::move(src);
    doc->parser = ui::CreateUniqueTSParserPtr();
    REQUIRE(doc->parser);
    REQUIRE(ts_parser_set_language(doc->parser.get(), tree_sitter_lua()));
    doc->tree = ui::CreateUniqueTSTreePtr(doc->parser.get(), nullptr, doc->source);
    REQUIRE(doc->tree);

    ui::TreeNode root(ts_tree_root_node(doc->tree.get()), doc->source);
    doc->result = ui::lua::Bind(root, types);

    return doc;
}

} // unnamed

TEST_CASE("LuaBinder", "[ui][binder]")
{
    ParsedLuaUserTypeInfo types;

    SECTION("local declaration is visible only after the statement")
    {
        auto doc = BindSource("local a = 1\nlocal b = a", types);
        const auto& r = doc->result;

        REQUIRE(r.symbols.size() == 2);
        CHECK(r.symbols[ui::lua::SymbolID{ 0 }].name == "a");
        CHECK(r.symbols[ui::lua::SymbolID{ 0 }].kind == ui::lua::SymbolKind::Local);

        // `a` on the second line binds to the first symbol
        const auto use = doc->source.rfind('a');
        const auto chainId = r.ChainAt(use);
        REQUIRE(chainId);
        CHECK(r.chains[chainId].head == ui::lua::SymbolID{ 0 });
    }

    SECTION("self reference in initializer does not bind to the new local")
    {
        auto doc = BindSource("local a = a", types);
        const auto& r = doc->result;

        const auto chainId = r.ChainAt(doc->source.rfind('a'));
        REQUIRE(chainId);
        CHECK_FALSE(r.chains[chainId].head);
    }

    SECTION("unknown name has no head symbol")
    {
        auto doc = BindSource("local a = foo.bar", types);
        const auto& r = doc->result;

        const auto chainId = r.ChainAt(doc->source.find("foo"));
        REQUIRE(chainId);
        CHECK_FALSE(r.chains[chainId].head);
        CHECK(r.chains[chainId].chain.links.size() == 2);
    }

    SECTION("function parameters and scopes")
    {
        auto doc = BindSource("local function f(x, y)\n  return x\nend\nlocal z = x", types);
        const auto& r = doc->result;

        CHECK(r.scopes.size() >= 3);

        // `x` inside the body binds to the parameter
        const auto inner = doc->source.find("return x") + 7;
        const auto innerChain = r.ChainAt(inner);
        REQUIRE(innerChain);
        const auto head = r.chains[innerChain].head;
        REQUIRE(head);
        CHECK(r.symbols[head].kind == ui::lua::SymbolKind::Parameter);

        // `x` outside the function does not
        const auto outerChain = r.ChainAt(doc->source.rfind('x'));
        REQUIRE(outerChain);
        CHECK_FALSE(r.chains[outerChain].head);
    }

    SECTION("recursive local function sees itself")
    {
        auto doc = BindSource("local function f()\n  f()\nend", types);
        const auto& r = doc->result;

        const auto chainId = r.ChainAt(doc->source.rfind('f'));
        REQUIRE(chainId);
        CHECK(r.chains[chainId].head);
    }

    SECTION("for loop variables are scoped to the loop")
    {
        auto doc = BindSource("for i = 1, 3 do\n  local k = i\nend\nlocal m = i", types);
        const auto& r = doc->result;

        const auto inner = r.ChainAt(doc->source.find("= i") + 2);
        REQUIRE(inner);
        const auto head = r.chains[inner].head;
        REQUIRE(head);
        CHECK(r.symbols[head].kind == ui::lua::SymbolKind::LoopVariable);

        const auto outer = r.ChainAt(doc->source.rfind('i'));
        REQUIRE(outer);
        CHECK_FALSE(r.chains[outer].head);
    }

    SECTION("type hints are erased and unknown hints are reported")
    {
        auto doc = BindSource("local a: number = 1\nlocal b: Nope = 2", types);
        const auto& r = doc->result;

        REQUIRE(r.symbols.size() == 2);
        CHECK(r.symbols[ui::lua::SymbolID{ 0 }].hintTypeId == kNativeNumberLuaTypeId);
        CHECK(r.symbols[ui::lua::SymbolID{ 1 }].hintTypeId == kInvalidLuaTypeId);
        CHECK(r.diagnostics.size() == 1);
        CHECK(r.eraseSpans.size() == 2);

        const auto cleaned = ui::lua::ApplyEraseSpans(doc->source, r.eraseSpans);
        CHECK(cleaned.size() == doc->source.size());
        CHECK(cleaned.find(": number") == std::string::npos);
        CHECK(cleaned.find("Nope") == std::string::npos);
        CHECK(cleaned.find("local a") == 0);
    }

    SECTION("global keyword is erased")
    {
        auto doc = BindSource("global g = 1\nglobal function h() end", types);
        const auto& r = doc->result;

        REQUIRE(r.symbols.size() == 2);
        CHECK(r.symbols[ui::lua::SymbolID{ 0 }].kind == ui::lua::SymbolKind::Global);
        CHECK(r.symbols[ui::lua::SymbolID{ 1 }].kind == ui::lua::SymbolKind::Global);

        const auto cleaned = ui::lua::ApplyEraseSpans(doc->source, r.eraseSpans);
        CHECK(cleaned.find("global") == std::string::npos);
        CHECK(cleaned.find("g = 1") != std::string::npos);
        CHECK(cleaned.find("function h()") != std::string::npos);
    }

    SECTION("assignment targets are writes")
    {
        auto doc = BindSource("local a = 1\na = 2", types);
        const auto& r = doc->result;

        const auto chainId = r.ChainAt(doc->source.rfind('a'));
        REQUIRE(chainId);
        CHECK((r.chains[chainId].activity & ui::lua::Activity::Write) != 0);
    }
}

#endif
