#include "../CatchUtils.h"
#include "../../../scripting/schema/ComponentSchemaManager.h"
#include <string>

namespace {

struct SchemaTestVec
{
    float x = 0.0f;
    float y = 0.0f;
};

struct SchemaFixture
{
    lua::ComponentSchemaManager manager;
    lua::ComponentSchemaID schema = Null<lua::ComponentSchemaID>();

    SchemaFixture()
    {
        schema = manager.NewSchema("Test", 4);
        REQUIRE(schema != Null<lua::ComponentSchemaID>());
        REQUIRE(manager.AddField(schema, "i", TypeInfo<int64_t>::hash32) == 0);
        REQUIRE(manager.AddField(schema, "d", TypeInfo<double>::hash32) == 1);
        REQUIRE(manager.AddField(schema, "s", TypeInfo<std::string>::hash32) == 2);
        REQUIRE(manager.AddField(schema, "b", TypeInfo<bool>::hash32) == 3);
    }
};

} // unnamed

TEST_CASE("ComponentSchemaManager schema creation", "[scripting][schema]")
{
    SchemaFixture f;

    CHECK(f.manager.GetSchemaID("Test") == f.schema);
    CHECK(f.manager.GetSchemaID("Nope") == Null<lua::ComponentSchemaID>());
    CHECK(f.manager.GetFieldCount(f.schema) == 4);
    CHECK(f.manager.GetFieldName(f.schema, 2) == "s");
    CHECK(f.manager.GetFieldIndex(f.schema, "d") == 1);
    CHECK(f.manager.GetFieldIndex(f.schema, "zzz") == Null<size_t>());
    CHECK(f.manager.GetFieldType(f.schema, 0) == TypeInfo<int64_t>::hash32);
    CHECK(f.manager.GetFieldType(f.schema, 99) == kInvalidLuaTypeId);
    CHECK(f.manager.AddField(f.schema, "bad", kInvalidLuaTypeId) == Null<size_t>());
}

TEST_CASE("ComponentSchemaManager defaults, set and get", "[scripting][schema]")
{
    SchemaFixture f;
    REQUIRE(f.manager.SetDefaultValue(f.schema, 0, int64_t{ 7 }));
    REQUIRE(f.manager.SetDefaultValue(f.schema, 2, std::string{ "hello" }));
    REQUIRE(f.manager.SetDefaultValue(f.schema, 3, true));

    const auto id = f.manager.NewInstance(f.schema);
    REQUIRE(id != Null<lua::ComponentSchemaInstanceID>());
    REQUIRE(f.manager.IsInstanceValid(id));

    SECTION("defaults are applied")
    {
        REQUIRE(f.manager.GetValue<int64_t>(id, 0));
        CHECK(*f.manager.GetValue<int64_t>(id, 0) == 7);
        CHECK(*f.manager.GetValue<std::string>(id, 2) == "hello");
        CHECK(*f.manager.GetValue<bool>(id, 3) == true);
        CHECK(*f.manager.GetValue<double>(id, 1) == 0.0);
    }

    SECTION("set then get")
    {
        CHECK(f.manager.SetValue(id, 0, int64_t{ 42 }));
        CHECK(f.manager.SetValue(id, 1, 2.5));
        CHECK(f.manager.SetValue(id, 2, std::string{ "world" }));
        CHECK(f.manager.SetValue(id, 3, false));

        CHECK(*f.manager.GetValue<int64_t>(id, 0) == 42);
        CHECK(*f.manager.GetValue<double>(id, 1) == 2.5);
        CHECK(*f.manager.GetValue<std::string>(id, 2) == "world");
        CHECK(*f.manager.GetValue<bool>(id, 3) == false);
    }

    SECTION("type mismatch and bad index are rejected")
    {
        CHECK_FALSE(f.manager.SetValue(id, 0, 2.5));
        CHECK_FALSE(f.manager.SetValue(id, 99, int64_t{ 1 }));
        CHECK(f.manager.GetValue<double>(id, 0) == nullptr);
        CHECK(f.manager.GetValue<int64_t>(id, 99) == nullptr);
    }

    SECTION("defaults changed later do not affect existing instances")
    {
        REQUIRE(f.manager.SetDefaultValue(f.schema, 0, int64_t{ 100 }));
        CHECK(*f.manager.GetValue<int64_t>(id, 0) == 7);

        const auto id2 = f.manager.NewInstance(f.schema);
        CHECK(*f.manager.GetValue<int64_t>(id2, 0) == 100);
    }
}

TEST_CASE("ComponentSchemaManager user type fields", "[scripting][schema]")
{
    lua::ComponentSchemaManager manager;
    const auto schema = manager.NewSchema("Vec");
    REQUIRE(manager.AddField(schema, "v", TypeInfo<SchemaTestVec>::hash32) == 0);

    const auto id = manager.NewInstance(schema);
    REQUIRE(id != Null<lua::ComponentSchemaInstanceID>());

    CHECK(manager.GetValue<SchemaTestVec>(id, 0) == nullptr);

    REQUIRE(manager.SetValue(id, 0, SchemaTestVec{ 1.0f, 2.0f }));
    const auto* v = manager.GetValue<SchemaTestVec>(id, 0);
    REQUIRE(v);
    CHECK(v->x == 1.0f);
    CHECK(v->y == 2.0f);

    REQUIRE(manager.SetValue(id, 0, SchemaTestVec{ 3.0f, 4.0f }));
    CHECK(manager.GetValue<SchemaTestVec>(id, 0)->x == 3.0f);
}

TEST_CASE("ComponentSchemaManager erase", "[scripting][schema]")
{
    SchemaFixture f;

    const auto a = f.manager.NewInstance(f.schema);
    const auto b = f.manager.NewInstance(f.schema);
    const auto c = f.manager.NewInstance(f.schema);
    REQUIRE(f.manager.SetValue(a, 0, int64_t{ 1 }));
    REQUIRE(f.manager.SetValue(b, 0, int64_t{ 2 }));
    REQUIRE(f.manager.SetValue(c, 0, int64_t{ 3 }));
    REQUIRE(f.manager.SetValue(a, 2, std::string{ "a" }));
    REQUIRE(f.manager.SetValue(b, 2, std::string{ "b" }));
    REQUIRE(f.manager.SetValue(c, 2, std::string{ "c" }));

    SECTION("erase middle keeps others intact")
    {
        REQUIRE(f.manager.EraseInstance(b));
        CHECK_FALSE(f.manager.IsInstanceValid(b));
        CHECK(f.manager.GetValue<int64_t>(b, 0) == nullptr);
        CHECK_FALSE(f.manager.EraseInstance(b));

        CHECK(*f.manager.GetValue<int64_t>(a, 0) == 1);
        CHECK(*f.manager.GetValue<int64_t>(c, 0) == 3);
        CHECK(*f.manager.GetValue<std::string>(a, 2) == "a");
        CHECK(*f.manager.GetValue<std::string>(c, 2) == "c");
    }

    SECTION("erase last keeps others intact")
    {
        REQUIRE(f.manager.EraseInstance(c));
        CHECK_FALSE(f.manager.IsInstanceValid(c));
        CHECK(*f.manager.GetValue<int64_t>(a, 0) == 1);
        CHECK(*f.manager.GetValue<int64_t>(b, 0) == 2);
    }

    SECTION("erase first keeps others intact")
    {
        REQUIRE(f.manager.EraseInstance(a));
        CHECK(*f.manager.GetValue<int64_t>(b, 0) == 2);
        CHECK(*f.manager.GetValue<int64_t>(c, 0) == 3);
        CHECK(*f.manager.GetValue<std::string>(c, 2) == "c");
    }

    SECTION("erase all then reuse")
    {
        REQUIRE(f.manager.EraseInstance(a));
        REQUIRE(f.manager.EraseInstance(b));
        REQUIRE(f.manager.EraseInstance(c));

        const auto d = f.manager.NewInstance(f.schema);
        REQUIRE(f.manager.IsInstanceValid(d));
        CHECK(*f.manager.GetValue<int64_t>(d, 0) == 0);
    }
}

TEST_CASE("ComponentSchemaManager stale ids and slot reuse", "[scripting][schema]")
{
    SchemaFixture f;

    const auto a = f.manager.NewInstance(f.schema);
    REQUIRE(f.manager.EraseInstance(a));

    const auto b = f.manager.NewInstance(f.schema);
    REQUIRE(f.manager.IsInstanceValid(b));
    CHECK(b != a);
    CHECK_FALSE(f.manager.IsInstanceValid(a));
    CHECK(f.manager.GetValue<int64_t>(a, 0) == nullptr);
    CHECK_FALSE(f.manager.SetValue(a, 0, int64_t{ 5 }));

    REQUIRE(f.manager.SetValue(b, 0, int64_t{ 9 }));
    CHECK(*f.manager.GetValue<int64_t>(b, 0) == 9);
}

TEST_CASE("ComponentSchemaManager multiple schemas", "[scripting][schema]")
{
    lua::ComponentSchemaManager manager;
    const auto s0 = manager.NewSchema("A");
    const auto s1 = manager.NewSchema("B");
    manager.AddField(s0, "x", TypeInfo<int64_t>::hash32);
    manager.AddField(s1, "y", TypeInfo<std::string>::hash32);

    const auto a = manager.NewInstance(s0);
    const auto b = manager.NewInstance(s1);
    REQUIRE(manager.SetValue(a, 0, int64_t{ 11 }));
    REQUIRE(manager.SetValue(b, 0, std::string{ "bee" }));

    REQUIRE(manager.EraseInstance(a));
    CHECK(*manager.GetValue<std::string>(b, 0) == "bee");
    CHECK(manager.GetValue<int64_t>(b, 0) == nullptr);
}

TEST_CASE("ComponentSchemaManager zero-field schema", "[scripting][schema]")
{
    lua::ComponentSchemaManager manager;
    const auto s = manager.NewSchema("Empty");

    const auto a = manager.NewInstance(s);
    const auto b = manager.NewInstance(s);
    REQUIRE(manager.IsInstanceValid(a));
    REQUIRE(manager.IsInstanceValid(b));

    REQUIRE(manager.EraseInstance(a));
    CHECK(manager.IsInstanceValid(b));
    REQUIRE(manager.EraseInstance(b));
    CHECK_FALSE(manager.IsInstanceValid(b));
}

TEST_CASE("ComponentSchemaManager invalid schema", "[scripting][schema]")
{
    lua::ComponentSchemaManager manager;
    CHECK(manager.NewInstance(0) == Null<lua::ComponentSchemaInstanceID>());
    CHECK_FALSE(manager.IsInstanceValid(0));
}

TEST_CASE("ComponentSchemaManager reset", "[scripting][schema]")
{
    SchemaFixture f;
    const auto id = f.manager.NewInstance(f.schema);
    REQUIRE(f.manager.IsInstanceValid(id));

    f.manager.Reset();
    CHECK_FALSE(f.manager.IsInstanceValid(id));
    CHECK(f.manager.GetSchemaID("Test") == Null<lua::ComponentSchemaID>());
    CHECK(f.manager.GetFieldCount(f.schema) == 0);

    const auto s = f.manager.NewSchema("Again");
    CHECK(s == 0);
}

//TEST_CASE("ComponentSchemaInstanceView", "[scripting][schema]")
//{
//    SchemaFixture f;
//    const auto id = f.manager.NewInstance(f.schema);
//    auto view = f.manager.GetInstanceView(id);
//    REQUIRE(view.IsValid());
//
//    CHECK(view.SetField(0, 5));
//    CHECK(view.SetField(1, 1.5f));
//    CHECK(view.SetField(2, std::string{ "text" }));
//    CHECK(view.SetField(3, true));
//
//    CHECK(*view.GetField<int64_t>(0) == 5);
//    CHECK(*view.GetField<double>(1) == 1.5);
//    CHECK(*view.GetField<std::string>(2) == "text");
//    CHECK(*view.GetField<bool>(3) == true);
//    CHECK(view.FieldTypeIs<int64_t>(0));
//    CHECK_FALSE(view.FieldTypeIs<double>(0));
//
//    f.manager.EraseInstance(id);
//    CHECK_FALSE(view.IsValid());
//    CHECK(view.GetField<int64_t>(0) == nullptr);
//
//    lua::ComponentSchemaInstanceView empty;
//    CHECK_FALSE(empty.IsValid());
//    CHECK(empty.GetField<int64_t>(0) == nullptr);
//    CHECK_FALSE(f.manager.GetInstanceView(id).IsValid());
//}
