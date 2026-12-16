#include "../CatchUtils.h"
#include "../../ui/lua_text_editor/LuaResolver.h"
#include "../../ui/lua_text_editor/LuaSourceParser.h"

#if IMGUI_ENABLED

namespace {

struct ResPoint
{
    float x = 0.f;
    float y = 0.f;
};

struct ResEntity
{
    ResPoint pos;
    int health = 0;

    ResPoint GetPosition() const { return pos; }
    void SetHealth(int h) { health = h; }
};

struct ResolvedDoc
{
    std::string source;
    ui::UniqueTSParserPtr parser;
    ui::UniqueTSTreePtr tree;
    ui::lua::BindResult bound;
    ui::lua::ResolveResult resolved;
};

std::unique_ptr<ResolvedDoc> ResolveSource(std::string src, const ParsedLuaUserTypeInfo& types)
{
    auto doc = std::make_unique<ResolvedDoc>();
    doc->source = std::move(src);
    doc->parser = ui::CreateUniqueTSParserPtr();
    REQUIRE(doc->parser);
    REQUIRE(ts_parser_set_language(doc->parser.get(), tree_sitter_lua()));
    doc->tree = ui::CreateUniqueTSTreePtr(doc->parser.get(), nullptr, doc->source);
    REQUIRE(doc->tree);

    ui::TreeNode root(ts_tree_root_node(doc->tree.get()), doc->source);
    doc->bound = ui::lua::Bind(root, types);
    doc->resolved = ui::lua::Resolve(doc->bound, types);

    return doc;
}

bool HasDiagnostic(const ui::lua::ResolveResult& r, std::string_view fragment)
{
    for (const auto& d : r.diagnostics)
    {
        if (d.message.find(fragment) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

} // unnamed

TEST_CASE("LuaResolver", "[ui][resolver]")
{
    ParsedLuaUserTypeInfo types;
    types.ParseUserTypeArgs<ResPoint>("ResPoint", "x", &ResPoint::x, "y", &ResPoint::y);
    types.ParseUserTypeArgs<ResEntity>("ResEntity",
        "pos", &ResEntity::pos,
        "health", &ResEntity::health,
        "getPosition", &ResEntity::GetPosition,
        "setHealth", &ResEntity::SetHealth);
    types.Commit();

    const auto entityId = types.GetUserTypeId(types.GetDataIndex("ResEntity"));
    const auto pointId = types.GetUserTypeId(types.GetDataIndex("ResPoint"));

    SECTION("type hint gives the head type and members chain through result types")
    {
        auto doc = ResolveSource("local e: ResEntity = nil\nlocal p = e:getPosition()\nlocal v = p.x", types);
        const auto& r = *doc;

        CHECK(r.resolved.diagnostics.empty());

        const auto id = r.bound.ChainAt(r.source.find("e:getPosition") + 3);
        REQUIRE(id);
        const auto& rc = r.resolved.chains[id];
        REQUIRE(rc.links.size() == 2);
        CHECK(rc.links[0].typeId == entityId);
        CHECK(rc.links[1].isMember);
        CHECK(rc.links[1].memberKind == LuaUsertypeMemberKind::Method);
        CHECK(rc.links[1].parentTypeId == entityId);
        CHECK(rc.FinalType() == pointId);
    }

    SECTION("type flows through an assigned chain")
    {
        auto doc = ResolveSource("local e: ResEntity = nil\nlocal p = e.pos\nlocal v = p.x", types);
        const auto& r = *doc;

        CHECK(r.resolved.diagnostics.empty());

        const auto id = r.bound.ChainAt(r.source.rfind("p.x"));
        REQUIRE(id);
        CHECK(r.resolved.chains[id].links[0].typeId == pointId);
        CHECK(r.resolved.chains[id].FinalType() == kNativeNumberLuaTypeId);
    }

    SECTION("unknown member")
    {
        auto doc = ResolveSource("local e: ResEntity = nil\nlocal v = e.nope", types);
        CHECK(HasDiagnostic(doc->resolved, "Unknown member 'nope'"));
    }

    SECTION("wrong accessor")
    {
        auto doc = ResolveSource("local e: ResEntity = nil\ne.getPosition()\ne:health()", types);
        CHECK(HasDiagnostic(doc->resolved, "Use ':' to call method 'getPosition'"));
        CHECK(HasDiagnostic(doc->resolved, "'health' is not a method"));
    }

    SECTION("calling a field")
    {
        auto doc = ResolveSource("local e: ResEntity = nil\ne.health()", types);
        CHECK(HasDiagnostic(doc->resolved, "'health' is not callable"));
    }

    SECTION("indexing a primitive")
    {
        auto doc = ResolveSource("local n = 5\nlocal v = n.x", types);
        CHECK(HasDiagnostic(doc->resolved, "Cannot index into a 'number' value"));
    }

    SECTION("later assignments change the type")
    {
        auto doc = ResolveSource("local a = 1\na = \"s\"\nlocal b = a", types);
        const auto& r = *doc;

        const auto sym = ui::lua::SymbolID{ 0 };
        CHECK(ui::lua::TypeOfSymbolAt(r.bound, types, sym, r.source.find("a = 1") + 1) == 
              kInvalidLuaTypeId); // before the declaration finishes
        CHECK(ui::lua::TypeOfSymbolAt(r.bound, types, sym, r.source.find("a = \"s\"")) ==
              kNativeNumberLuaTypeId);
        CHECK(ui::lua::TypeOfSymbolAt(r.bound, types, sym, r.source.rfind("a")) ==
              kNativeStringLuaTypeId);
    }

    SECTION("unknown globals warn, standard globals and writes do not")
    {
        auto doc = ResolveSource("print(1)\nlocal v = mystery\nnewGlobal = 1", types);
        CHECK(HasDiagnostic(doc->resolved, "Unrecognized symbol 'mystery'"));
        CHECK_FALSE(HasDiagnostic(doc->resolved, "'print'"));
        CHECK_FALSE(HasDiagnostic(doc->resolved, "'newGlobal'"));
    }

    SECTION("hint mismatch")
    {
        auto doc = ResolveSource("local n: number = \"text\"", types);
        CHECK(HasDiagnostic(doc->resolved, "Cannot assign 'string' to 'n' declared as 'number'"));
    }

    SECTION("member assignment type mismatch")
    {
        auto doc = ResolveSource("local p: ResPoint = nil\np.x = \"hello\"\np.y = 5\np.x = nil\np.y = foo()", types);
        CHECK(HasDiagnostic(doc->resolved, "Cannot assign 'string' to 'x' of type 'number'"));
        CHECK(doc->resolved.diagnostics.size() == 1);
    }

    SECTION("nil and unresolved values never conflict with a hint")
    {
        auto doc = ResolveSource("local n: number = nil\nlocal m: number = something()", types);
        CHECK_FALSE(HasDiagnostic(doc->resolved, "Cannot assign"));
    }

    SECTION("unresolved types suppress member diagnostics")
    {
        auto doc = ResolveSource("local x = unknownThing()\nlocal v = x.whatever", types);
        CHECK_FALSE(HasDiagnostic(doc->resolved, "Unknown member"));
    }
}

#endif
