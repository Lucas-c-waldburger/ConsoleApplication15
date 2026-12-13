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

TEST_CASE("LuaDocument", "[ui][document]")
{
    const auto types = MakeTypes();
    ui::lua::Document doc;

    SECTION("chain under the cursor reports the whole symbol and link types")
    {
        const std::string src = "local e: DocEntity = nil\nlocal p = e:getPosition()";
        doc.Parse(src, types);

        const size_t cursor = src.find("getPosition") + 3;
        const auto info = doc.ChainAt(cursor);
        REQUIRE(info);

        CHECK(info.linkIndex == 1);
        CHECK(src.substr(info.whole.start, info.whole.Length()) == "e:getPosition()");
        CHECK(info.parentTypeName == "DocEntity");
        CHECK(info.typeName == "DocPoint");

        const auto headInfo = doc.ChainAt(src.rfind("e:"));
        REQUIRE(headInfo);
        CHECK(headInfo.linkIndex == 0);
        CHECK(headInfo.typeName == "DocEntity");
    }

    SECTION("no chain between symbols")
    {
        const std::string src = "local a = 1";
        doc.Parse(src, types);
        CHECK_FALSE(doc.ChainAt(0));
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

        const auto items = doc.CompleteAt(src.size());
        CHECK(HasItem(items, "pos"));
        CHECK(HasItem(items, "health"));
        CHECK_FALSE(HasItem(items, "getPosition"));
    }

    SECTION("member completion after colon lists methods and filters by prefix")
    {
        const std::string src = "local e: DocEntity = nil\ne:get";
        doc.Parse(src, types);

        const auto items = doc.CompleteAt(src.size());
        CHECK(HasItem(items, "getPosition"));
        CHECK_FALSE(HasItem(items, "setHealth"));
        CHECK_FALSE(HasItem(items, "health"));
    }

    SECTION("completion follows member types")
    {
        const std::string src = "local e: DocEntity = nil\nlocal v = e.pos.";
        doc.Parse(src, types);

        const auto items = doc.CompleteAt(src.size());
        CHECK(HasItem(items, "x"));
        CHECK(HasItem(items, "y"));
    }

    SECTION("plain completion lists visible symbols and usertypes")
    {
        const std::string src = "local alpha = 1\nlocal beta = 2\nlocal v = a";
        doc.Parse(src, types);

        const auto items = doc.CompleteAt(src.size());
        CHECK(HasItem(items, "alpha"));
        CHECK_FALSE(HasItem(items, "beta"));

        doc.Parse("local x = D", types);
        const auto typeItems = doc.CompleteAt(std::string("local x = D").size());
        CHECK(HasItem(typeItems, "DocEntity"));
        CHECK(HasItem(typeItems, "DocPoint"));
    }

    SECTION("symbols declared later are not suggested")
    {
        const std::string src = "local v = a\nlocal alpha = 1";
        doc.Parse(src, types);

        const auto items = doc.CompleteAt(std::string("local v = a").size());
        CHECK_FALSE(HasItem(items, "alpha"));
    }
}

#endif
