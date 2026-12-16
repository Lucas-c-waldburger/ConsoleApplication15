#include "../CatchUtils.h"
#include "../../ui/lua_text_editor/LuaDocument.h"

#if IMGUI_ENABLED

namespace {

struct DocPoint
{
    float x = 0.f;
    float y = 0.f;
};

struct DocEntity
{
    DocPoint pos;
    int health = 0;

    DocPoint GetPosition() const { return pos; }
    void SetHealth(int h) { health = h; }
};

ParsedLuaUserTypeInfo MakeTypes()
{
    ParsedLuaUserTypeInfo types;
    types.ParseUserTypeArgs<DocPoint>("DocPoint", "x", &DocPoint::x, "y", &DocPoint::y);
    types.ParseUserTypeArgs<DocEntity>("DocEntity",
        "pos", &DocEntity::pos,
        "health", &DocEntity::health,
        "getPosition", &DocEntity::GetPosition,
        "setHealth", &DocEntity::SetHealth);
    types.Commit();

    return types;
}

bool HasItem(const std::vector<ui::lua::CompletionItem>& items, std::string_view name)
{
    for (const auto& i : items)
    {
        if (i.name == name) { return true; }
    }
    return false;
}

} // unnamed

TEST_CASE("LuaDocument overloads", "[ui][document]")
{
    ParsedLuaUserTypeInfo types;
    types.ParseUserTypeArgs<DocEntity>("DocEntity",
        "health", &DocEntity::health,
        "heal", sol::overload([](DocEntity& e, int n) { e.health += n; },
                              [](DocEntity& e) { e.health += 1; }),
        "hurt", &DocEntity::SetHealth);
    types.Commit();

    SECTION("FindMember returns every overload signature")
    {
        const auto member = ui::lua::FindMember(types, TypeInfo<DocEntity>::hash32, "heal");
        REQUIRE(member.found);
        CHECK(member.kind == LuaUsertypeMemberKind::Overload);
        REQUIRE(member.signatures.size() == 2);
        CHECK(member.signatures[0].size() == 1);
        CHECK(member.signatures[1].empty());

        const auto single = ui::lua::FindMember(types, TypeInfo<DocEntity>::hash32, "hurt");
        REQUIRE(single.found);
        CHECK(single.signatures.size() == 1);

        CHECK_FALSE(ui::lua::FindMember(types, TypeInfo<DocEntity>::hash32, "nope").found);
    }

    SECTION("completion lists an overloaded method once")
    {
        ui::lua::Document doc;
        const std::string src = "local e: DocEntity = nil\ne:";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        size_t healCount = 0;
        for (const auto& i : items)
        {
            if (i.name == "heal") { ++healCount; }
        }

        CHECK(healCount == 1);
        CHECK(HasItem(items, "hurt"));
    }
}

TEST_CASE("LuaDocument argument checks", "[ui][document]")
{
    ParsedLuaUserTypeInfo types;
    types.ParseUserTypeArgs<DocPoint>("DocPoint", "x", &DocPoint::x, "y", &DocPoint::y);
    types.ParseUserTypeArgs<DocEntity>("DocEntity",
        "pos", &DocEntity::pos,
        "getPosition", &DocEntity::GetPosition,
        "setHealth", &DocEntity::SetHealth,
        "heal", sol::overload([](DocEntity& e, int n) { e.health += n; },
                              [](DocEntity& e) { e.health += 1; }));
    types.Commit();

    ui::lua::Document doc;
    const std::string prefix = "local e: DocEntity = nil\n";

    const auto errorCount = [&](const std::string& call) {
        const std::string src = prefix + call;
        doc.Parse(src, types);
        return doc.DiagnosticsIn(0, src.size()).size();
    };

    SECTION("correct calls produce no diagnostics")
    {
        CHECK(errorCount("e:setHealth(1)") == 0);
        CHECK(errorCount("e:getPosition()") == 0);
        CHECK(errorCount("e:heal()") == 0);
        CHECK(errorCount("e:heal(2)") == 0);
    }

    SECTION("wrong argument count is reported on the argument list")
    {
        const std::string src = prefix + "e:setHealth(1, 2)";
        doc.Parse(src, types);

        const auto hits = doc.DiagnosticsAt(src.find("(1, 2)") + 1);
        REQUIRE(hits.size() == 1);
        CHECK(hits[0]->message.find("expects 1 argument(s) but got 2") != std::string::npos);

        CHECK(errorCount("e:setHealth()") == 1);
        CHECK(errorCount("e:getPosition(1)") == 1);
    }

    SECTION("literal argument types are checked")
    {
        const std::string src = prefix + "e:setHealth(true)";
        doc.Parse(src, types);

        const auto hits = doc.DiagnosticsAt(src.find("true") + 1);
        REQUIRE(hits.size() == 1);
        CHECK(hits[0]->message.find("expects 'number' but got 'boolean'") != std::string::npos);

        // numbers and strings coerce
        CHECK(errorCount("e:setHealth(\"5\")") == 0);
    }

    SECTION("argument types come from resolved chains")
    {
        CHECK(errorCount("local p = e:getPosition()\ne:setHealth(p)") == 1);
        CHECK(errorCount("local n: number = 1\ne:setHealth(n)") == 0);
        CHECK(errorCount("e:setHealth(unknownThing)") == 1); // only the unrecognized symbol warning
    }

    SECTION("overloads accept any matching signature")
    {
        CHECK(errorCount("e:heal(1, 2)") == 1);

        const std::string src = prefix + "e:heal(1, 2)";
        doc.Parse(src, types);
        const auto hits = doc.DiagnosticsAt(src.find("(1, 2)") + 1);
        REQUIRE(hits.size() == 1);
        CHECK(hits[0]->message.find("No overload of 'heal'") != std::string::npos);
    }

    SECTION("wrong accessor is not also reported as an argument error")
    {
        CHECK(errorCount("e.setHealth(1, 2)") == 1);
    }
}

TEST_CASE("LuaDocument", "[ui][document]")
{
    const auto types = MakeTypes();
    ui::lua::Document doc;

    SECTION("chain under the cursor reports the whole symbol and link types")
    {
        const std::string src = "local e: DocEntity = nil\nlocal p = e:getPosition()";
        doc.Parse(src, types);

        const size_t cursor = src.find("getPosition") + 3;
        const auto info = doc.ChainAt(cursor, types);
        REQUIRE(info);

        CHECK(info.linkIndex == 1);
        CHECK(src.substr(info.whole.start, info.whole.Length()) == "e:getPosition()");
        CHECK(info.parentTypeName == "DocEntity");
        CHECK(info.typeName == "DocPoint");

        const auto headInfo = doc.ChainAt(src.rfind("e:"), types);
        REQUIRE(headInfo);
        CHECK(headInfo.linkIndex == 0);
        CHECK(headInfo.typeName == "DocEntity");
    }

    SECTION("no chain between symbols")
    {
        const std::string src = "local a = 1";
        doc.Parse(src, types);
        CHECK_FALSE(doc.ChainAt(0, types));
    }

    SECTION("diagnostics queries")
    {
        const std::string src = "local e: DocEntity = nil\nlocal v = e.nope";
        doc.Parse(src, types);

        const auto at = src.find("nope") + 1;
        const auto hits = doc.DiagnosticsAt(at);
        REQUIRE(hits.size() == 1);
        CHECK(hits[0]->message.find("Unknown member 'nope'") != std::string::npos);

        CHECK(doc.DiagnosticsIn(0, 10).empty());
        CHECK(doc.DiagnosticsIn(0, src.size()).size() == 1);
    }

    SECTION("executable source strips hints and keeps layout")
    {
        const std::string src = "global g: number = 1\nlocal e: DocEntity = nil";
        doc.Parse(src, types);

        const auto& exe = doc.ExecutableSource();
        CHECK(exe.size() == src.size());
        CHECK(exe.find("global") == std::string::npos);
        CHECK(exe.find("DocEntity") == std::string::npos);
        CHECK(exe.find("local e") != std::string::npos);
    }

    SECTION("member completion after dot lists fields only")
    {
        const std::string src = "local e: DocEntity = nil\ne.";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        CHECK(HasItem(items, "pos"));
        CHECK(HasItem(items, "health"));
        CHECK_FALSE(HasItem(items, "getPosition"));
    }

    SECTION("member completion after colon lists methods and filters by prefix")
    {
        const std::string src = "local e: DocEntity = nil\ne:get";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        CHECK(HasItem(items, "getPosition"));
        CHECK_FALSE(HasItem(items, "setHealth"));
        CHECK_FALSE(HasItem(items, "health"));
    }

    SECTION("completion follows member types")
    {
        const std::string src = "local e: DocEntity = nil\nlocal v = e.pos.";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        CHECK(HasItem(items, "x"));
        CHECK(HasItem(items, "y"));
    }

    SECTION("plain completion lists visible symbols and usertypes")
    {
        const std::string src = "local alpha = 1\nlocal beta = 2\nlocal v = a";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        CHECK(HasItem(items, "alpha"));
        CHECK_FALSE(HasItem(items, "beta"));

        doc.Parse("local x = D", types);
        const auto typeItems = doc.CompletionsAt(std::string("local x = D").size(), types).items;
        CHECK(HasItem(typeItems, "DocEntity"));
        CHECK(HasItem(typeItems, "DocPoint"));
    }

    SECTION("plain completion needs at least one typed character")
    {
        const std::string src = "local alpha = 1\n";
        doc.Parse(src, types);

        CHECK(doc.CompletionsAt(src.size(), types).items.empty());

        const std::string withSpace = "local alpha = 1\nlocal v = ";
        doc.Parse(withSpace, types);
        CHECK(doc.CompletionsAt(withSpace.size(), types).items.empty());

        // member completion is unaffected: `e.` lists members before anything is typed
        const std::string member = "local e: DocEntity = nil\ne.";
        doc.Parse(member, types);
        CHECK_FALSE(doc.CompletionsAt(member.size(), types).items.empty());
    }

    SECTION("symbols declared later are not suggested")
    {
        const std::string src = "local v = a\nlocal alpha = 1";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(std::string("local v = a").size(), types).items;
        CHECK_FALSE(HasItem(items, "alpha"));
    }

    SECTION("implicit global from assignment is suggested and not reported")
    {
        const std::string src = "counter = 1\nlocal v = counter";
        doc.Parse(src, types);

        CHECK(doc.DiagnosticsIn(0, src.size()).empty());

        const std::string partial = "counter = 1\nlocal v = c";
        doc.Parse(partial, types);
        CHECK(HasItem(doc.CompletionsAt(partial.size(), types).items, "counter"));
    }

    SECTION("function declared later does not produce an unrecognized symbol warning")
    {
        const std::string src = "local function run()\n  helper()\nend\nfunction helper() end";
        doc.Parse(src, types);

        CHECK(doc.DiagnosticsIn(0, src.size()).empty());
    }

    SECTION("function name() declares an implicit global")
    {
        const std::string src = "function helper() end\nlocal v = he";
        doc.Parse(src, types);

        CHECK(HasItem(doc.CompletionsAt(src.size(), types).items, "helper"));
    }

    SECTION("locals are suggested inside an unfinished function body")
    {
        const std::string src = "local iouter = 1\nfunction f(iparam)\n  local iinner = 2\n  local v = i";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        CHECK(HasItem(items, "iinner"));
        CHECK(HasItem(items, "iouter"));
        CHECK(HasItem(items, "iparam"));
    }

    SECTION("member completion works inside an unfinished block")
    {
        const std::string src = "local e: DocEntity = nil\nfunction f()\n  e.";
        doc.Parse(src, types);

        const auto items = doc.CompletionsAt(src.size(), types).items;
        CHECK(HasItem(items, "health"));
    }

    SECTION("unknown names are still reported")
    {
        const std::string src = "local v = missing";
        doc.Parse(src, types);

        CHECK(doc.DiagnosticsIn(0, src.size()).size() == 1);
    }
}

#endif
