//#include "../CatchUtils.h"
//#include "../../FeatureFlags.h"
//
//#if IMGUI_ENABLED
//#include "../../ui/lua_text_editor/LuaSourceDocumentExpiriments4.h"
//#include "../../ui/lua_text_editor/LuaSourceParser.h"
//#include "../../../file/FilePathUtility.h"
//
//namespace test {
//
//namespace {
//
//const ui::Value& GetSymbolDeclarationValue(ui::ParseContext& ctx, ui::SymbolID symId)
//{
//	REQUIRE(symId < ctx.symbols.size());
//	const auto& sym = ctx.symbols[symId];
//	REQUIRE(sym.referenceSlot < ctx.referenceSlots.size());
//	const auto& refSlot = ctx.referenceSlots[sym.referenceSlot];
//	REQUIRE(!refSlot.empty());
//	REQUIRE(refSlot[0] < ctx.references.size());
//	const auto& ref = ctx.references[refSlot[0]];
//	REQUIRE(ref.value < ctx.values.size());
//
//	return ctx.values[ref.value];
//}
//
//std::string LoadTestScript(std::string_view scriptFilename)
//{
//	namespace fs = std::filesystem;
//
//	auto path = FilePathUtility::GetRootPath() /
//		fs::path("test/catch/test_scripts") / fs::path(scriptFilename);
//
//	REQUIRE(fs::exists(path));
//	REQUIRE(fs::is_regular_file(path));
//
//	std::ifstream file(path, std::ios::in | std::ios::binary | std::ios::ate);
//
//	REQUIRE(file.is_open());
//
//	std::streamsize size = file.tellg();
//	file.seekg(0, std::ios::beg);
//
//	std::string content;
//	content.resize(size);
//
//	if (!file.read(content.data(), size))
//	{
//		REQUIRE(false);
//	}
//
//	return content;
//}
//
//} // unnamed
//
//TEST_CASE("BuildScopesAndGatherDeclarations", "[ui][xx]")
//{
//	auto source = LoadTestScript("symbol_parsing_test.lua");
//	REQUIRE_FALSE(source.empty());
//
//	auto parser = ui::CreateUniqueTSParserPtr();
//	REQUIRE(parser);
//	const auto* language = tree_sitter_lua();
//	REQUIRE(ts_parser_set_language(parser.get(), language));
//
//	auto tree = ui::CreateUniqueTSTreePtr(
//		parser.get(),
//		nullptr,
//		source);
//	REQUIRE(tree);
//
//	auto cursor = ui::TreeCursor(ts_tree_root_node(tree.get()), source);
//	REQUIRE(cursor);
//
//	auto ctx = ui::ParseContext::Create(language);
//
//	ui::BuildScopesAndGatherDeclarations(cursor, ctx);
//
//	SECTION("Scopes")
//	{
//		const auto& scopes = ctx.scopes;
//		REQUIRE(scopes.nodes.size() == 6);
//		REQUIRE(scopes.locations.size() == 6);
//
//		const auto envScopeLoc = scopes.locations[{0}];
//
//		const auto& envScopeNode = scopes.nodes[{0}];
//		REQUIRE(envScopeNode.parent == ui::ScopeID{});
//		REQUIRE(envScopeNode.children.size() == 2);
//
//		// function 1
//		const auto fnScope1Id = envScopeNode.children[0];
//		REQUIRE(fnScope1Id < scopes.Size());
//		const auto& fnScope1Node = scopes.nodes[fnScope1Id];
//		CHECK(fnScope1Node.parent == ui::kEnvScopeId);
//		REQUIRE(fnScope1Node.children.size() == 2);
//		
//		const auto fnScope1Loc = scopes.locations[fnScope1Id];
//		CHECK(fnScope1Loc.start > envScopeLoc.start);
//		CHECK(fnScope1Loc.end < envScopeLoc.end);
//
//		const auto ifScopeId = fnScope1Node.children[0];
//		REQUIRE(ifScopeId < scopes.Size());
//		const auto& ifScopeNode = scopes.nodes[ifScopeId];
//		CHECK(ifScopeNode.parent == fnScope1Id);
//		CHECK(ifScopeNode.children.size() == 0);
//
//		const auto ifScopeLoc = scopes.locations[ifScopeId];
//		CHECK(ifScopeLoc.start > fnScope1Loc.start);
//		CHECK(ifScopeLoc.end < fnScope1Loc.end);
//
//		const auto elseScopeId = fnScope1Node.children[1];
//		REQUIRE(elseScopeId < scopes.Size());
//		const auto& elseScopeNode = scopes.nodes[elseScopeId];
//		CHECK(elseScopeNode.parent == fnScope1Id);
//		CHECK(elseScopeNode.children.size() == 0);
//
//		const auto elseScopeLoc = scopes.locations[elseScopeId];
//		CHECK(elseScopeLoc.start > ifScopeLoc.start);
//		CHECK(elseScopeLoc.end > ifScopeLoc.end);
//		CHECK(elseScopeLoc.end < fnScope1Loc.end);
//
//		// function 2
//		const auto fnScope2Id = envScopeNode.children[1];
//		REQUIRE(fnScope2Id < scopes.Size());
//		const auto& fnScope2Node = scopes.nodes[fnScope2Id];
//		CHECK(fnScope2Node.parent == ui::kEnvScopeId);
//		REQUIRE(fnScope2Node.children.size() == 1);
//
//		const auto fnScope2Loc = scopes.locations[fnScope2Id];
//		CHECK(fnScope2Loc.start > fnScope1Loc.end);
//		CHECK(fnScope2Loc.end > fnScope1Loc.end);
//		CHECK(fnScope2Loc.end <= envScopeLoc.end);
//
//		const auto whileScopeId = fnScope2Node.children[0];
//		REQUIRE(whileScopeId < scopes.Size());
//		const auto& whileScopeNode = scopes.nodes[whileScopeId];
//		CHECK(whileScopeNode.parent == fnScope2Id);
//		CHECK(whileScopeNode.children.size() == 0);
//
//		const auto whileScopeLoc = scopes.locations[whileScopeId];
//		CHECK(whileScopeLoc.start > fnScope2Loc.start);
//		CHECK(whileScopeLoc.end < fnScope2Loc.end);
//	}
//
//	SECTION("Symbols")
//	{
//		const auto& syms = ctx.symbols;
//		REQUIRE(syms.size() == 10);
//
//		const auto& sym0 = syms[{0}];
//		CHECK(sym0.declaration.name == "player");
//		CHECK(sym0.declaration.location.start > 0);
//		CHECK(sym0.declaration.location.end > sym0.declaration.location.start);
//		CHECK(sym0.declaration.scope == ui::kEnvScopeId);
//		CHECK(sym0.declaration.visibleFrom == 0);
//		CHECK(sym0.kind == ui::SymbolKind::Global);
//		CHECK(sym0.referenceSlot == ui::ReferenceSlotID{ 0 });
//
//		const auto& sym1 = syms[{1}];
//		CHECK(sym1.declaration.name == "multiplier");
//		CHECK(sym1.declaration.location.start > sym0.declaration.location.end);
//		CHECK(sym1.declaration.scope == ui::kEnvScopeId);
//		CHECK(sym1.declaration.visibleFrom >= sym1.declaration.location.end);
//		CHECK(sym1.kind == ui::SymbolKind::Local);
//		CHECK(sym1.referenceSlot == ui::ReferenceSlotID{ 1 });
//
//		const auto& sym2 = syms[{2}];
//		CHECK(sym2.declaration.name == "foo");
//		CHECK(sym2.declaration.location.start > sym1.declaration.location.end);
//		CHECK(sym2.declaration.scope == ui::kEnvScopeId);
//		CHECK(sym2.declaration.visibleFrom >= sym2.declaration.location.end);
//		CHECK(sym2.kind == ui::SymbolKind::Local);
//		CHECK(sym2.referenceSlot == ui::ReferenceSlotID{ 2 });
//
//		const auto& sym3 = syms[{3}];
//		CHECK(sym3.declaration.name == "value");
//		CHECK(sym3.declaration.location.start > sym2.declaration.location.end);
//		CHECK(sym3.declaration.scope == ui::ScopeID{1});
//		CHECK(sym3.declaration.visibleFrom >= sym3.declaration.location.end);
//		CHECK(sym3.kind == ui::SymbolKind::Parameter);
//		CHECK(sym3.referenceSlot == ui::ReferenceSlotID{ 3 });
//
//		const auto& sym4 = syms[{4}];
//		CHECK(sym4.declaration.name == "bonus");
//		CHECK(sym4.declaration.location.start > sym3.declaration.location.end);
//		CHECK(sym4.declaration.scope == ui::ScopeID{ 1 });
//		CHECK(sym4.declaration.visibleFrom >= sym4.declaration.location.end);
//		CHECK(sym4.kind == ui::SymbolKind::Parameter);
//		CHECK(sym4.referenceSlot == ui::ReferenceSlotID{ 4 });
//
//		const auto& sym5 = syms[{5}];
//		CHECK(sym5.declaration.name == "score");
//		CHECK(sym5.declaration.location.start > sym4.declaration.location.end);
//		CHECK(sym5.declaration.scope == ui::kEnvScopeId);
//		CHECK(sym5.declaration.visibleFrom == 0);
//		CHECK(sym5.kind == ui::SymbolKind::Global);
//		CHECK(sym5.referenceSlot == ui::ReferenceSlotID{ 5 });
//
//		const auto& sym6 = syms[{6}];
//		CHECK(sym6.declaration.name == "foo_result");
//		CHECK(sym6.declaration.location.start > sym5.declaration.location.end);
//		CHECK(sym6.declaration.scope == ui::ScopeID{ 1 });
//		CHECK(sym6.declaration.visibleFrom >= sym6.declaration.location.end);
//		CHECK(sym6.kind == ui::SymbolKind::Local);
//		CHECK(sym6.referenceSlot == ui::ReferenceSlotID{ 6 });
//
//		const auto& sym7 = syms[{7}];
//		CHECK(sym7.declaration.name == "score");
//		CHECK(sym7.declaration.location.start > sym6.declaration.location.end);
//		CHECK(sym7.declaration.scope == ui::ScopeID{ 3 });
//		CHECK(sym7.declaration.visibleFrom >= sym7.declaration.location.end);
//		CHECK(sym7.kind == ui::SymbolKind::Local);
//		CHECK(sym7.referenceSlot == ui::ReferenceSlotID{ 7 });
//
//		const auto& sym8 = syms[{8}];
//		CHECK(sym8.declaration.name == "bar");
//		CHECK(sym8.declaration.location.start > sym7.declaration.location.end);
//		CHECK(sym8.declaration.scope == ui::kEnvScopeId);
//		CHECK(sym8.declaration.visibleFrom == 0);
//		CHECK(sym8.kind == ui::SymbolKind::Global);
//		CHECK(sym8.referenceSlot == ui::ReferenceSlotID{ 8 });
//
//		const auto& sym9 = syms[{9}];
//		CHECK(sym9.declaration.name == "bar_result");
//		CHECK(sym9.declaration.location.start > sym8.declaration.location.end);
//		CHECK(sym9.declaration.scope == ui::ScopeID{ 4 });
//		CHECK(sym9.declaration.visibleFrom >= sym9.declaration.location.end);
//		CHECK(sym9.kind == ui::SymbolKind::Local);
//		CHECK(sym9.referenceSlot == ui::ReferenceSlotID{ 9 });
//	}
//
//	SECTION("Functions")
//	{
//		const auto& fns = ctx.functions;
//		REQUIRE(fns.size() == 2);
//
//		const auto& syms = ctx.symbols;
//		REQUIRE(syms.size() == 10);
//
//		const ui::FunctionID fn0Id{ 0 };
//		const auto& fn0 = fns[fn0Id];
//		CHECK(fn0.innerScope == ui::ScopeID{ 1 });
//
//		const ui::SymbolID fn0SymId{ 2 };
//		const auto& fn0SymDeclValue = GetSymbolDeclarationValue(ctx, fn0SymId);
//		REQUIRE(fn0SymDeclValue.meta.Is<ui::FunctionID>());
//		CHECK(fn0SymDeclValue.meta.Get<ui::FunctionID>() == fn0Id);
//
//		const ui::FunctionID fn1Id{ 1 };
//		const auto& fn1 = fns[fn1Id];
//		CHECK(fn1.innerScope == ui::ScopeID{ 4 });
//
//		const ui::SymbolID fn1SymId{ 8 };
//		const auto& fn1SymDeclValue = GetSymbolDeclarationValue(ctx, fn1SymId);
//		REQUIRE(fn1SymDeclValue.meta.Is<ui::FunctionID>());
//		CHECK(fn1SymDeclValue.meta.Get<ui::FunctionID>() == fn1Id);
//	}
//}
//
//
//} // test
//
//#endif