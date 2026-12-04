//#pragma once
//#include "../../FeatureFlags.h"
//
//#if IMGUI_ENABLED
//#include "LuaSourceParserCommon.h"
//#include "../../core/StableSOA.h"
//#include "TreeCursor.h"
//
//namespace ui {
//
//namespace detail {
//struct UnresolvedLuaTypeId;
//struct LuaNativeNilTypeId;
//struct UserTableLuaTypeIdKey;
//} // detail
//
//inline constexpr uint32_t kUnresolvedLuaTypeId = 
//	TypeInfo<detail::UnresolvedLuaTypeId>::hash32;
//
//inline constexpr uint32_t kNativeNilLuaTypeId =
//	TypeInfo<detail::UnresolvedLuaTypeId>::hash32;
//
//inline constexpr uint32_t kUserTableKeyLuaTypeId =
//	TypeInfo<detail::UnresolvedLuaTypeId>::hash32;
//
//// for tables, the name of the table can be a type hint, use hint to locate table by ident
//
//
//
//
//
//enum IndexExprType : uint8_t
//{
//	Dot = 1 << 0,
//	Method = 1 << 1,
//	Bracket = 1 << 2
//};
//
//inline constexpr IndexExprType operator|(IndexExprType lhs, IndexExprType rhs) noexcept
//{
//	using UL = std::underlying_type_t<IndexExprType>;
//	return static_cast<IndexExprType>(static_cast<UL>(lhs) | static_cast<UL>(rhs));
//}
//inline constexpr IndexExprType& operator|=(IndexExprType& lhs, IndexExprType rhs) noexcept
//{
//	lhs = lhs | rhs;
//	return lhs;
//}
//
//enum class InstanceSuperType
//{
//	Invalid,
//	Unresolved,
//	Native,
//	Table,
//	Function,
//	UserType
//};
//
//enum class InstanceActivity
//{
//	Declaration,
//	Assignment,
//	Invocation
//};
//
//enum class ScopeClass
//{
//	Local,
//	ScopedGlobal,
//	UnscopedGlobal
//};
//
//enum class ScopeKind
//{
//	Invalid,
//	Chunk,
//	Function,
//	Block
//};
//
//using SymbolID = uint32_t;
//using InstanceID = uint32_t;
//using ScopeID = uint32_t;
//using FunctionID = uint32_t;
//using TableID = uint32_t;
//
//struct ScopeNode
//{
//	ScopeID index = Null<ScopeID>();
//	ScopeID parent = Null<ScopeID>();
//	std::vector<ScopeID> children;
//};
//
//struct ScopeTree
//{
//	enum Flag : uint8_t
//	{
//		FunctionInvoked = 1 << 0
//	};
//
//	std::vector<ScopeNode> nodes;
//	std::vector<ScopeKind> kinds;
//	std::vector<SourceLocation> locations;
//	std::vector<InstanceID> instanceStarts;
//	std::vector<uint32_t> resultTypeIds;
//	std::vector<uint8_t> flags;
//
//	ScopeID current = Null<ScopeID>();
//	InstanceID lastInstanceStart = Null<InstanceID>();
//
//	void PushScope(const TreeNode& node, InstanceID curInstanceId);
//	bool PopScope();
//	bool NodeEndsCurrentScope(const TreeNode& node) const;
//
//	ScopeID FindEnclosingFunctionScope(ScopeID scopeId) const;
//	size_t GetCurrentScopeEnd() const;
//	size_t GetDocumentEnd() const;
//	size_t Size() const;
//};
//
//// when a 'destructive assignment' occurs, generate a new top-level symbol, 
//// and stop adding instances to the old one
//struct SymbolNode
//{
//	std::vector<SymbolID> children; // members that can be indexed into
//	std::vector<InstanceID> instances; // occurances of this particular symbol
//	SymbolID parent = Null<SymbolID>(); // who we indexed from
//
//	operator bool() const { return parent != Null<SymbolID>(); }
//	bool operator!() const { return parent == Null<SymbolID>(); }
//};
//
//inline const SymbolNode kNullSymbolNode{};
//
//struct SymbolTree
//{
//	std::vector<std::string_view> identifiers; // single name text 
//	std::vector<IndexExprType> indexTypes; // what kind of index produced the symbol
//	std::vector<SymbolNode> nodes;
//
//	size_t Size();
//	SymbolID AddEntry();
//};
//
////template <template <typename> class Wrap>
////struct SymbolInstanceTemplate
////{
////	Wrap<SourceLocation> location;
////	Wrap<SourceLocation> visibility;
////	Wrap<InstanceActivity> activity;
////	Wrap<ScopeID> scopeId;
////	Wrap<ScopeClass> scopeClass;
////	Wrap<uint32_t> typeId;
////	Wrap<InstanceSuperType> super;
////};
//
//struct SymbolInstance // things that could actually change between instances
//{
//	SourceLocation location;
//	SourceLocation visibility;
//	InstanceActivity activity;
//	ScopeID scopeId = Null<ScopeID>();
//	ScopeClass scopeClass = ScopeClass::Local;
//	uint32_t typeId = kUnresolvedLuaTypeId;
//	InstanceSuperType super = InstanceSuperType::Unresolved;
//};
//
//struct SymbolInstanceSlice
//{
//	SourceLocation& location;
//	SourceLocation& visibility;
//	InstanceActivity& activity;
//	ScopeID& scopeId;
//	ScopeClass& scopeClass;
//	uint32_t& typeId;
//	InstanceSuperType& super;
//};
//
//using SymbolInstanceSOA = MutableSOA<
//	SymbolInstance,
//	&SymbolInstance::location,
//	&SymbolInstance::visibility,
//	&SymbolInstance::activity,
//	&SymbolInstance::scopeId,
//	&SymbolInstance::scopeClass,
//	&SymbolInstance::typeId,
//	&SymbolInstance::super
//>;
//
//struct ParsedIdentifiers
//{
//	std::vector<std::string_view> text;
//	std::vector<IndexExprType> indexTypes;
//
//	operator bool() const { return !text.empty() && indexTypes.size() == text.size() - 1; }
//	bool operator!() const { return !(*this); }
//	bool IsSingleIdentifier() const
//	{
//		if (text.size() == 1)
//		{
//			assert(indexTypes.empty());
//			return true;
//		}
//		return false;
//	}
//};
//
//struct TypeHint
//{
//	std::string_view text;
//	SourceLocation span;
//	InstanceID instanceId;
//};
//
//using TypeHintSOA = StableSOA<
//	TypeHint,
//	&TypeHint::text,
//	&TypeHint::span,
//	&TypeHint::instanceId
//>;
//
//struct SymbolKey
//{
//	SymbolID symbolId = Null<SymbolID>();
//	InstanceID instanceId = Null<InstanceID>();
//
//	constexpr operator bool() const { return symbolId != Null<SymbolID>() &&
//								             instanceId != Null<InstanceID>(); }
//	constexpr bool operator!() const { return !(*this); }
//};
//
//struct Symbols
//{
//	SymbolTree tree;
//	SymbolInstanceSOA instances; // everything in doc, from top to bottom
//	bool MakeInstanceGap(size_t start, size_t len);
//
//	// when parsing symbol, try to find existing symbol to add instance to
//	// 
//	SymbolKey FindNearestVisibleSymbol(const ParsedIdentifiers& idents, 
//									   SourceLocation loc) const;
//};
//
//struct UserTableData
//{
//	std::vector<InstanceSuperType> supers;
//
//};
//
//struct SymbolParseContext
//{
//	Symbols symbols;
//	ScopeTree scopes;
//	std::vector<TreeCursor> instanceCursors;
//	TypeHintSOA typeHints;
//	std::vector<ParsedIdentifiers> functionCalls;
//	const ParsedLuaUserTypeInfo& userTypeInfo;
//	std::vector<SourceDocumentError> errors;
//
//	void InsertInstancesAndUpdateIDs(std::vector<SymbolInstance>&& insts, 
//									 std::vector<TreeCursor>&& cursors, size_t pos);
//
//	void AddError(const TreeNode& node, std::string_view msg);
//	void AddError(const TreeCursor& cursor, std::string_view msg);
//
//	InstanceID AddSymbolInstance(SymbolInstance&& inst);
//
//};
//
//} // ui
//
//#endif