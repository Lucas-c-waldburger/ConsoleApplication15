#include "../CatchUtils.h"
#include "../../../scripting/ParsedLuaUserTypeInfo.h"
#include <string>

namespace {

enum TestEnumA
{
	One,
	Two,
	Three
};

struct TestStructA
{
	int i = 0;
	float f = 0.0f;
	std::string s;

	bool operator==(const TestStructA&) const = default;

	void Increment() { ++i; }

	void SetString(const std::string& str) { s = str; }
	void SetString(int x) { s = std::to_string(x); }
};


} // unnamed

TEST_CASE("Parsing UserTypes", "[script][k]")
{
	sol::state state;
	state.open_libraries(sol::lib::base);

	state.new_usertype<TestStructA>("TestStructA", 
		"i", &TestStructA::i, 
		"f", sol::property([](TestStructA& a) -> float& { return a.f; },
						   [](TestStructA& a, float newF) { a.f = newF; }),
		"increment", &TestStructA::Increment,
		"set_string", sol::overload([](TestStructA& a, std::string newS) { a.s = std::move(newS); },
									[](TestStructA& a) { a.s = "overload";}),
		sol::meta_function::equal_to, &TestStructA::operator==);

	REQUIRE(state["TestStructA"] != sol::type::nil);

	ParsedLuaUserTypeInfo userTypeInfo;

	CHECK_FALSE(userTypeInfo.IsCommitted());

	userTypeInfo.ParseUserTypeArgs<TestStructA>("TestStructA",
		"i", &TestStructA::i,
		"f", sol::property([](TestStructA& a) -> float& { return a.f; },
						   [](TestStructA& a, float newF) { a.f = newF; }),
		"increment", &TestStructA::Increment,
		"set_string", sol::overload([](TestStructA& a, std::string newS) { a.s = std::move(newS); },
									[](TestStructA& a) { a.s = "overload"; }),
		sol::meta_function::equal_to, &TestStructA::operator==);

	userTypeInfo.Commit();
	CHECK(userTypeInfo.IsCommitted());

	const auto dataIdx = userTypeInfo.GetDataIndex("TestStructA");
	REQUIRE(dataIdx.IsValid());

	const auto dataIdx2 = userTypeInfo.GetDataIndex<TestStructA>();
	CHECK(dataIdx.value == dataIdx2.value);

	CHECK(userTypeInfo.GetAllUserTypeNames()[dataIdx] == "TestStructA");
	CHECK(userTypeInfo.GetAllUserTypeIds()[dataIdx] == TypeInfo<TestStructA>::hash32);

	const auto& fieldNames = userTypeInfo.GetAllUserTypeFieldNames()[dataIdx];
	const auto& memberKinds = userTypeInfo.GetAllUserTypeFieldMemberKinds()[dataIdx];

	REQUIRE(fieldNames.size() == 5); // metafunction skipped, set_string has two overloads
	REQUIRE(fieldNames.size() == memberKinds.size());

	using Kind = LuaUsertypeMemberKind;

	CHECK(fieldNames[0] == "i");
	CHECK(memberKinds[0] == Kind::Field);

	CHECK(fieldNames[1] == "f");
	CHECK(memberKinds[1] == Kind::Property);

	CHECK(fieldNames[2] == "increment");
	CHECK(memberKinds[2] == Kind::Method);

	CHECK(fieldNames[3] == "set_string");
	CHECK(memberKinds[3] == Kind::Overload);

	CHECK(fieldNames[4] == "set_string");
	CHECK(memberKinds[4] == Kind::Overload);

	const auto& argIds = userTypeInfo.GetAllUserTypeFieldArgumentTypeIds()[dataIdx];
	CHECK(argIds[3].size() == 1); // (std::string), object skipped
	CHECK(argIds[4].size() == 0); // (), object skipped
}

TEST_CASE("Parsing argument type ids skips object and this_state", "[script][k]")
{
	ParsedLuaUserTypeInfo info;

	info.ParseUserTypeArgs<TestStructA>("TestStructA",
		"setOther", [](TestStructA& self, const TestStructA& other, int n) { self.i = other.i + n; },
		"withState", [](sol::this_state, TestStructA& self, float x) { self.f = x; },
		"member", &TestStructA::Increment,
		"memberOther", &TestStructA::operator==);

	info.Commit();

	const auto idx = info.GetDataIndex("TestStructA");
	REQUIRE(idx.IsValid());

	const auto& args = info.GetAllUserTypeFieldArgumentTypeIds()[idx];
	REQUIRE(args.size() == 4);

	// lambda: object skipped, class-typed second parameter kept
	REQUIRE(args[0].size() == 2);
	CHECK(args[0][0] == TypeInfo<TestStructA>::hash32);
	CHECK(args[0][1] == kNativeNumberLuaTypeId);

	// lambda: this_state and object skipped
	REQUIRE(args[1].size() == 1);
	CHECK(args[1][0] == kNativeNumberLuaTypeId);

	// member function pointers never list the object
	CHECK(args[2].empty());
	REQUIRE(args[3].size() == 1);
	CHECK(args[3][0] == TypeInfo<TestStructA>::hash32);
}

TEST_CASE("Parsing Enums", "[script][k]")
{
	sol::state state;
	state.open_libraries(sol::lib::base);

	state.new_enum("TestEnumA",
		"One", TestEnumA::One,
		"Two", TestEnumA::Two,
		"Three", TestEnumA::Three);

	ParsedLuaUserTypeInfo userTypeInfo;

	CHECK_FALSE(userTypeInfo.IsCommitted());

	userTypeInfo.ParseUserTypeArgs<TestEnumA>("TestEnumA",
		"One", TestEnumA::One,
		"Two", TestEnumA::Two,
		"Three", TestEnumA::Three);

	userTypeInfo.Commit();
	CHECK(userTypeInfo.IsCommitted());

	const auto dataIdx = userTypeInfo.GetDataIndex("TestEnumA");
	REQUIRE(dataIdx.IsValid());

	const auto dataIdx2 = userTypeInfo.GetDataIndex<TestEnumA>();
	CHECK(dataIdx.value == dataIdx2.value);

	CHECK(userTypeInfo.GetAllUserTypeNames()[dataIdx] == "TestEnumA");
	CHECK(userTypeInfo.GetAllUserTypeIds()[dataIdx] == TypeInfo<TestEnumA>::hash32);

	const auto& fieldNames = userTypeInfo.GetAllUserTypeFieldNames()[dataIdx];
	const auto& memberKinds = userTypeInfo.GetAllUserTypeFieldMemberKinds()[dataIdx];

	REQUIRE(fieldNames.size() == 3);
	REQUIRE(fieldNames.size() == memberKinds.size());

	using Kind = LuaUsertypeMemberKind;

	CHECK(fieldNames[0] == "One");
	CHECK(memberKinds[0] == Kind::Field);

	CHECK(fieldNames[1] == "Two");
	CHECK(memberKinds[1] == Kind::Field);

	CHECK(fieldNames[2] == "Three");
	CHECK(memberKinds[2] == Kind::Field);
}