#include "../CatchUtils.h"
#include "../../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "../../ui/lua_text_editor/LuaSourceDocumentExpiriments3.h"
#include "../../ui/lua_text_editor/LuaSourceParser.h"
#include "../../../file/FilePathUtility.h"
#include "../../../core/TypeInfo.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

namespace test {
namespace {

struct TestPoint {};
struct TestEntity
{
    TestPoint getPosition() const { return {}; }
    float health = 0.0f;
    void reset() {}
};

std::string LoadTestScript(std::string_view scriptFilename)
{
    namespace fs = std::filesystem;
    const auto path = FilePathUtility::GetRootPath() /
        fs::path("test/catch/test_scripts") / fs::path(scriptFilename);

    REQUIRE(fs::exists(path));
    REQUIRE(fs::is_regular_file(path));

    std::ifstream file(path, std::ios::in | std::ios::binary | std::ios::ate);
    REQUIRE(file.is_open());

    const auto size = file.tellg();
    REQUIRE(size >= 0);
    file.seekg(0, std::ios::beg);

    std::string content(static_cast<size_t>(size), '\0');
    REQUIRE(file.read(content.data(), size));
    return content;
}

void RegisterTestTypes(ParsedLuaUserTypeInfo& types)
{
    types.ParseUserTypeArgs<TestPoint>("SDL_FPoint");
    types.ParseUserTypeArgs<TestEntity>(
        "Entity",
        "getPosition", &TestEntity::getPosition,
        "health", &TestEntity::health,
        "reset", &TestEntity::reset);
    types.Commit();
}

ui::LuaSourceDocumentExpiriments3 ParseDocument(
    const std::string& source, const ParsedLuaUserTypeInfo& types)
{
    auto parser = ui::CreateUniqueTSParserPtr();
    REQUIRE(parser);
    REQUIRE(ts_parser_set_language(parser.get(), tree_sitter_lua()));

    auto tree = ui::CreateUniqueTSTreePtr(parser.get(), nullptr, source);
    REQUIRE(tree);

    auto cursor = ui::TreeCursor(ts_tree_root_node(tree.get()), source);
    REQUIRE(cursor);

    return ui::LuaSourceDocumentExpiriments3::Parse(cursor, types);
}

const ui::LuaSourceDocumentExpiriments3::Declaration* FindDeclaration(
    const ui::LuaSourceDocumentExpiriments3& document, std::string_view name)
{
    for (const auto& declaration : document.Declarations())
        if (declaration.name == name) return &declaration;
    return nullptr;
}

const ui::LuaSourceDocumentExpiriments3::Chain* FindChainContaining(
    const ui::LuaSourceDocumentExpiriments3& document, size_t offset)
{
    const ui::LuaSourceDocumentExpiriments3::Chain* result = nullptr;
    for (const auto& chain : document.Chains())
    {
        if (!chain.Contains(offset)) continue;
        if (!result || chain.location.Length() < result->location.Length()) result = &chain;
    }
    return result;
}

} // namespace

TEST_CASE("Lua semantic document loads a test script", "[ui][lua][semantic]")
{
    const auto source = LoadTestScript("semantic_document_test.lua");
    REQUIRE_FALSE(source.empty());
    CHECK(source.find("entity:getPosition()") != std::string::npos);
}

TEST_CASE("Lua semantic document collects declarations and literal types", "[ui][lua][semantic]")
{
    const std::string source =
        "local count = 42\n"
        "local label = 'hello'\n"
        "local enabled = true\n"
        "local nothing = nil\n";
    ParsedLuaUserTypeInfo types;
    const auto document = ParseDocument(source, types);

    const auto* count = FindDeclaration(document, "count");
    const auto* label = FindDeclaration(document, "label");
    const auto* enabled = FindDeclaration(document, "enabled");
    const auto* nothing = FindDeclaration(document, "nothing");

    REQUIRE(count);
    REQUIRE(label);
    REQUIRE(enabled);
    REQUIRE(nothing);
    CHECK(count->type.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::Number);
    CHECK(label->type.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::String);
    CHECK(enabled->type.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::Boolean);
    CHECK(nothing->type.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::Nil);
}

TEST_CASE("Lua semantic document resolves usertype members and return types", "[ui][lua][semantic]")
{
    const std::string source =
        "local entity: Entity\n"
        "local point = entity:getPosition()\n"
        "entity.health = 10\n"
        "entity:reset()\n";
    ParsedLuaUserTypeInfo types;
    RegisterTestTypes(types);
    const auto document = ParseDocument(source, types);

    const auto position = source.find("getPosition");
    REQUIRE(position != std::string::npos);
    const auto positionQuery = document.QueryAtByte(position);
    REQUIRE(positionQuery);
    REQUIRE(positionQuery.activeMember);
    CHECK(positionQuery.activeMember->name == "getPosition");
    CHECK(positionQuery.activeMember->invoked);
    CHECK(positionQuery.activeMember->memberKind == LuaUsertypeMemberKind::Method);
    CHECK(positionQuery.activeMember->returnType.id == TypeInfo<TestPoint>::hash32);
    CHECK(positionQuery.activeMember->returnType.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::UserType);
    CHECK(positionQuery.diagnostics.empty());

    const auto health = source.find("health");
    REQUIRE(health != std::string::npos);
    const auto healthQuery = document.QueryAtByte(health);
    REQUIRE(healthQuery);
    REQUIRE(healthQuery.activeMember);
    CHECK(healthQuery.activeMember->memberKind == LuaUsertypeMemberKind::Field);
    CHECK(healthQuery.activeMember->type.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::Number);

    const auto reset = source.find("reset");
    REQUIRE(reset != std::string::npos);
    const auto resetQuery = document.QueryAtByte(reset);
    REQUIRE(resetQuery);
    REQUIRE(resetQuery.activeMember);
    CHECK(resetQuery.activeMember->invoked);
    CHECK(resetQuery.activeMember->returnType.kind == ui::LuaSourceDocumentExpiriments3::TypeKind::Unknown);
}

TEST_CASE("Lua semantic document diagnoses invalid member access", "[ui][lua][semantic]")
{
    const std::string source =
        "local entity: Entity\n"
        "entity.getPosition()\n"
        "entity:health()\n"
        "entity:missing()\n";
    ParsedLuaUserTypeInfo types;
    RegisterTestTypes(types);
    const auto document = ParseDocument(source, types);

    const auto dotMethod = source.find("getPosition");
    REQUIRE(dotMethod != std::string::npos);
    const auto dotQuery = document.QueryAtByte(dotMethod);
    REQUIRE(dotQuery);
    REQUIRE(dotQuery.activeMember);
    CHECK_FALSE(dotQuery.activeMember->diagnostics.empty());
    CHECK(dotQuery.activeMember->diagnostics.front().code ==
          ui::LuaSourceDocumentExpiriments3::DiagnosticCode::InvalidAccessOperator);

    const auto fieldCall = source.find("health");
    REQUIRE(fieldCall != std::string::npos);
    const auto fieldQuery = document.QueryAtByte(fieldCall);
    REQUIRE(fieldQuery);
    REQUIRE(fieldQuery.activeMember);
    CHECK_FALSE(fieldQuery.activeMember->diagnostics.empty());
    CHECK(fieldQuery.activeMember->diagnostics.back().code ==
          ui::LuaSourceDocumentExpiriments3::DiagnosticCode::ValueNotCallable);

    const auto missing = source.find("missing");
    REQUIRE(missing != std::string::npos);
    const auto missingQuery = document.QueryAtByte(missing);
    REQUIRE(missingQuery);
    REQUIRE(missingQuery.activeMember);
    CHECK_FALSE(missingQuery.activeMember->diagnostics.empty());
    CHECK(missingQuery.activeMember->diagnostics.front().code ==
          ui::LuaSourceDocumentExpiriments3::DiagnosticCode::UnknownMember);
}

TEST_CASE("Lua semantic document diagnoses unknown symbols and types", "[ui][lua][semantic]")
{
    const std::string source =
        "local entity: MissingType\n"
        "unknownEntity:getPosition()\n";
    ParsedLuaUserTypeInfo types;
    const auto document = ParseDocument(source, types);

    CHECK(std::any_of(document.Diagnostics().begin(), document.Diagnostics().end(),
        [](const auto& diagnostic) {
            return diagnostic.code == ui::LuaSourceDocumentExpiriments3::DiagnosticCode::UnknownType;
        }));
    CHECK(std::any_of(document.Diagnostics().begin(), document.Diagnostics().end(),
        [](const auto& diagnostic) {
            return diagnostic.code == ui::LuaSourceDocumentExpiriments3::DiagnosticCode::UnknownSymbol;
        }));
}

TEST_CASE("Lua semantic document selects the smallest chain at a cursor", "[ui][lua][semantic]")
{
    const std::string source =
        "local entity: Entity\n"
        "entity:getPosition()\n";
    ParsedLuaUserTypeInfo types;
    RegisterTestTypes(types);
    const auto document = ParseDocument(source, types);

    const auto offset = source.find("getPosition");
    REQUIRE(offset != std::string::npos);
    const auto* chain = FindChainContaining(document, offset);
    REQUIRE(chain);
    CHECK(chain->rootName == "entity");
    REQUIRE(chain->members.size() == 1);
    CHECK(chain->members.front().name == "getPosition");

    const auto outside = document.QueryAtByte(source.size());
    CHECK_FALSE(outside);
}

} // namespace test
#endif
