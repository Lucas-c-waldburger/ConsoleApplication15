//#pragma once
//#include "../../FeatureFlags.h"
//
//#if IMGUI_ENABLED
//#include "LuaSourceParserCommon.h"
//#include "../../core/StableSOA.h"
//#include "TreeCursor.h"
//#include "TreeFieldIDReference.h"
//#include "StrongIndex.h"
//#include "IDKey.h"
//#include "../../scripting/ParsedLuaUserTypeInfo.h"
//
//namespace ui {
//
//struct NodeSyntax
//{
//	std::string_view source;
//
//	std::string_view Type(const TSNode& node) const { return ts_node_type(node); }
//	std::string_view Text(const TSNode& node) const
//	{
//		const uint32_t start = ts_node_start_byte(node);
//		const uint32_t end = ts_node_end_byte(node);
//
//		if (end >= start && end <= source.size())
//		{
//			return source.substr(start, end - start);
//		}
//
//		return {};
//	}
//	size_t Start(const TSNode& node) const { return ts_node_start_byte(node); }
//	size_t End(const TSNode& node) const { return ts_node_end_byte(node); }
//	SourceLocation Location(const TSNode& node) const { return { Start(node), End(node) }; }
//	size_t ChildCount(const TSNode& node) const { return ts_node_child_count(node); }
//	size_t NamedChildCount(const TSNode& node) { ts_node_named_child_count(node); }
//};
//
//namespace detail {
//struct UnresolvedLuaTypeId;
//struct NilLuaTypeId;
//} // detail
//
//inline constexpr uint32_t kUnresolvedLuaTypeId =
//	TypeInfo<detail::UnresolvedLuaTypeId>::hash32;
//inline constexpr uint32_t kNilLuaTypeId =
//	TypeInfo<detail::NilLuaTypeId>::hash32;
//
//using SymbolID = StrongIndex<0>;
//using ScopeID = StrongIndex<1>;
//using TableID = StrongIndex<2>;
//using ReferenceID = StrongIndex<3>;
//using ValueID = StrongIndex<4>;
//using FunctionID = StrongIndex<5>;
//using FieldID = StrongIndex<6>;
//using ReferenceSlotID = StrongIndex<7>;
//using SentinelTypeID = StrongIndex<8>;
//using CompoundValueID = StrongIndex<9>;
//using UnresolvedSymbolID = StrongIndex<10>;
//using UnresolvedReferenceID = StrongIndex<11>;
//using UnresolvedReferenceSlotID = StrongIndex<12>;
//using InvocationID = StrongIndex<13>;
//using SymbolIdentifierNodeID = StrongIndex<14>;
//using SymbolIdentifierDataID = StrongIndex<15>;
//using UnresolvedInvocationID = StrongIndex<16>;
//
//template <typename T> using SymbolIDVector = StrongIndexVector<SymbolID, T>;
//template <typename T> using ScopeIDVector = StrongIndexVector<ScopeID, T>;
//template <typename T> using TableIDVector = StrongIndexVector<TableID, T>;
//template <typename T> using ReferenceIDVector = StrongIndexVector<ReferenceID, T>;
//template <typename T> using ValueIDVector = StrongIndexVector<ValueID, T>;
//template <typename T> using FunctionIDVector = StrongIndexVector<FunctionID, T>;
//template <typename T> using FieldIDVector = StrongIndexVector<FieldID, T>;
//template <typename T> using ReferenceSlotIDVector = StrongIndexVector<ReferenceSlotID, T>;
//template <typename T> using CompoundValueIDVector = StrongIndexVector<CompoundValueID, T>;
//template <typename T> using UnresolvedSymbolIDVector = StrongIndexVector<UnresolvedSymbolID, T>;
//template <typename T> using UnresolvedReferenceIDVector = StrongIndexVector<UnresolvedReferenceID, T>;
//template <typename T> using UnresolvedReferenceSlotIDVector = StrongIndexVector<UnresolvedReferenceSlotID, T>;
//template <typename T> using InvocationIDVector = StrongIndexVector<InvocationID, T>;
//template <typename T> using SymbolIdentifierNodeIDVector = StrongIndexVector<SymbolIdentifierNodeID, T>;
//template <typename T> using SymbolIdentifierDataIDVector = StrongIndexVector<SymbolIdentifierDataID, T>;
//template <typename T> using UnresolvedInvocationIDVector = StrongIndexVector<UnresolvedInvocationID, T>;
//
//inline constexpr ScopeID kEnvScopeId{ 0 };
//
//static constexpr LuaUsertypeMemberKind kNoMemberKind =
//	std::numeric_limits<LuaUsertypeMemberKind>::max();
//
//struct ScopeNode
//{
//	ScopeID parent = Null<ScopeID>();
//	std::vector<ScopeID> children;
//};
//
//struct ScopeTree
//{
//	ScopeIDVector<ScopeNode> nodes;
//	ScopeIDVector<SourceLocation> locations;
//	ScopeIDVector<std::vector<SymbolID>> declarations;
//	ScopeIDVector<FunctionID> functionIdentities;
//
//	ScopeID current;
//
//	size_t Size() const;
//	ScopeID PushScope(SourceLocation scopeLoc);
//	ScopeID PushScope(SourceLocation scopeLoc, FunctionID functionId);
//	bool PopScope();
//};
//
//struct Value
//{
//	IDKey type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);
//
//	constexpr bool IsCompound() const noexcept { return type.Is<CompoundValueID>(); }
//	constexpr bool IsResolved() const noexcept { return !type.Is<SentinelTypeID>() ||
//											   type.idValue != kUnresolvedLuaTypeId; }
//
//	// points to an added unresolved global symbol that may be a usertype
//	constexpr bool IsUnresolved() const noexcept { return type.Is<UnresolvedReferenceID>(); }
//
//	constexpr bool IsTypeID() const noexcept { return type.Is<SentinelTypeID>(); }
//	constexpr bool IsTable() const noexcept { return type.Is<TableID>(); }
//	constexpr bool IsFunction() const noexcept { return type.Is<FunctionID>(); }
//	constexpr bool IsInvocation() const noexcept { return type.Is<InvocationID>(); }
//};
//
//struct Invocation
//{
//	FunctionID function;
//	std::vector<IDKey> arguments;
//};
//
//struct CompoundValue
//{
//	std::vector<ValueID> values;
//};
//
//struct Table
//{
//	std::vector<FieldID> fields;
//};
//
//struct Reference
//{
//	enum Activity : uint8_t
//	{
//		Read = 1 << 0,
//		Write = 1 << 1,
//		Invocation = 1 << 2,
//		Declaration = 1 << 3
//	};
//
//	SourceLocation location;
//	ScopeID scope;
//	size_t visibleFrom = 0;
//	uint8_t activity = 0;
//	ValueID value;
//};
//
//struct Symbol
//{
//	enum class Kind
//	{
//		Local,
//		Global,
//		Parameter,
//		Field,
//		LoopVariable
//	};
//
//	std::string_view name;
//	Kind kind = Kind::Global;
//	ReferenceSlotID referenceSlot;
//	FieldID field;
//};
//
//struct Function
//{
//	ScopeID innerScope;
//	ValueID returnValue;
//};
//
//struct Field
//{
//	SymbolID symbol;
//	TableID table;
//};
//
//struct UnresolvedReference
//{
//	UnresolvedSymbolID symbol;
//	SourceLocation location;
//	IndexExpressionType indexType;
//	IDKey assignedType;
//	Reference::Activity activity;
//	UnresolvedReferenceID parent;
//	UnresolvedInvocationID invocation;
//};
//
//struct UnresolvedInvocation
//{
//	std::vector<IDKey> arguments;
//};
//
//struct CompoundUnresolvedReference
//{
//	std::vector<UnresolvedReferenceID> references;
//};
//
//struct UnresolvedSymbol
//{
//	std::string_view name;
//	UnresolvedSymbolID parent;
//	std::vector<UnresolvedSymbolID> children;
//	LuaUsertypeMemberKind observedMemberKind;
//};
//
//struct DeclarationSymbolKind
//{
//	Symbol::Kind kind = Symbol::Kind::Global;
//	SourceLocation textSpan;
//
//	constexpr bool ImplicitGlobal() const noexcept { return kind == Symbol::Kind::Global &&
//													 textSpan.Length() > 0; }
//};
//
//struct ParseContext;
//
//struct SymbolIdentifierNode
//{
//	SymbolIdentifierDataID data;
//	SymbolIdentifierNodeID child;
//	std::vector<SymbolIdentifierNodeID> arguments;
//
//	bool WasInvoked() const noexcept { return !arguments.empty(); }
//	bool HasArguments() const noexcept { return arguments.size() > 0 && arguments.front(); }
//};
//
//struct SymbolIdentifierTree
//{
//	SymbolIdentifierNodeIDVector<SymbolIdentifierNode> identifiers;
//
//	SymbolIdentifierDataIDVector<std::string_view> names; 
//	SymbolIdentifierDataIDVector<SourceLocation> locations;
//	SymbolIdentifierDataIDVector<IndexExpressionType> indexAccess;
//	SymbolIdentifierDataIDVector<uint32_t> literalTypes;
//
//	void Clear()
//	{
//		identifiers.clear();
//		names.clear();
//		locations.clear();
//		indexAccess.clear();
//		literalTypes.clear();
//	}
//
//	size_t DataCount() const
//	{
//		const size_t sz = names.size();
//
//		assert(sz == locations.size());
//		assert(sz == indexAccess.size());
//		assert(sz == literalTypes.size());
//
//		return sz;
//	}
//
//	size_t IdentifierCount() const noexcept
//	{
//		return identifiers.size();
//	}
//
//	SymbolIdentifierDataID AddDataEntry()
//	{
//		const SymbolIdentifierDataID newDataId{ DataCount() };
//
//		names.emplace_back();
//		locations.emplace_back();
//		indexAccess.emplace_back(IndexExpressionType::None);
//		literalTypes.emplace_back(kInvalidLuaTypeId);
//
//		return newDataId;
//	}
//
//	SymbolIdentifierNodeID AddChildIdentifier(SymbolIdentifierNodeID current)
//	{
//		assert(current < DataCount());
//
//		const SymbolIdentifierNodeID newChildId{ IdentifierCount() };
//
//		auto& newChildNode = identifiers.emplace_back();
//		newChildNode.data = AddDataEntry();
//
//		identifiers[current].child = newChildId;
//
//		return newChildId;
//	}
//
//	SymbolIdentifierNodeID AddArgumentIdentifier(SymbolIdentifierNodeID current)
//	{
//		assert(current < DataCount());
//
//		const SymbolIdentifierNodeID newArgId{ IdentifierCount() };
//
//		auto& newArgNode = identifiers.emplace_back();
//		newArgNode.data = AddDataEntry();
//
//		identifiers[current].arguments.emplace_back(newArgId);
//
//		return newArgId;
//	}
//};
//
//static SymbolIdentifierTree NewParseSymbolIdentifiers(TreeCursor& cursor, ParseContext& ctx);
//
//struct SymbolIdentifiers
//{
//	std::vector<std::string_view> text;
//	std::vector<SourceLocation> locations;
//	std::vector<IndexExpressionType> indexTypes;
//	std::vector<bool> invocations;
//
//	operator bool() const { return !text.empty() && locations.size() == text.size() &&
//								   invocations.size() == text.size() && 
//								   indexTypes.size() == text.size() - 1; }
//	bool operator!() const { return !(*this); }
//
//	static SymbolIdentifiers Parse(TreeCursor& cursor, ParseContext& ctx);
//};
//
//struct SymbolIdentifiers2
//{
//	std::vector<std::string_view> names;
//	std::vector<SourceLocation> locations;
//	std::vector<IndexExpressionType> indexAccess;
//	std::vector<uint32_t> literalTypes;
//	std::vector<TreeNode> arguments;
//
//	bool WasInvoked(size_t i) const noexcept { return i < Size() && arguments[i]; }
//
//	size_t Size() const
//	{
//		const size_t sz = names.size();
//		assert(sz == locations.size());
//		assert(sz == indexAccess.size());
//		assert(sz == literalTypes.size());
//		assert(sz == arguments.size());
//
//		return sz;
//	}
//
//	void Clear()
//	{
//		std::vector<std::string_view>{}.swap(names);
//		std::vector<SourceLocation>{}.swap(locations);
//		std::vector<IndexExpressionType>{}.swap(indexAccess);
//		std::vector<uint32_t>{}.swap(literalTypes);
//		std::vector<TreeNode>{}.swap(arguments);
//	}
//
//	size_t AddEntry()
//	{
//		const auto idx = Size();
//		names.emplace_back();
//		locations.emplace_back();
//		indexAccess.emplace_back(IndexExpressionType::None);
//		literalTypes.emplace_back(kInvalidLuaTypeId);
//		arguments.emplace_back();
//
//		return idx;
//	}
//
//	static SymbolIdentifiers2 Parse(TreeCursor& cursor, ParseContext& ctx);
//};
//
//struct TypedIdentifier
//{
//	std::string_view symbolName;
//	std::string_view typeName;
//	SourceLocation nameSpan;
//	SourceLocation typeSpan;
//
//	explicit operator bool() const noexcept { return !symbolName.empty() && nameSpan.Length() > 0; }
//	bool operator!() const noexcept { return !(static_cast<bool>(*this)); }
//
//	bool HasType() const noexcept { return !typeName.empty() && typeSpan.Length() > 0; }
//
//	static TypedIdentifier Parse(TreeCursor& cursor, ParseContext& ctx);
//};
//
//struct SymRefPair
//{
//	SymbolID symbol;
//	ReferenceID reference;
//};
//
//struct UnresolvedSymRefPair
//{
//	UnresolvedSymbolID symbol;
//	UnresolvedReferenceID reference;
//};
//
//struct Model
//{
//	ScopeTree scopes;
//	SymbolIDVector<Symbol> symbols;
//	FunctionIDVector<Function> functions;
//	TableIDVector<Table> tables;
//	ReferenceIDVector<Reference> references;
//	ReferenceSlotIDVector<std::vector<ReferenceID>> referenceSlots;
//	ValueIDVector<Value> values;
//	FieldIDVector<Field> fields;
//	CompoundValueIDVector<CompoundValue> compoundValues;
//
//	template <typename ID> requires is_strong_index<ID>::value
//	bool IDInRange(ID id) const noexcept
//	{
//		if constexpr (std::same_as<ID, SymbolID>)
//		{
//			return id < symbols.size();
//		}
//		else if constexpr (std::same_as<ID, ScopeID>)
//		{
//			return id < scopes.Size();
//		}
//		else if constexpr (std::same_as<ID, ReferenceID>)
//		{
//			return id < references.size();
//		}
//		else if constexpr (std::same_as<ID, ReferenceSlotID>)
//		{
//			return id < referenceSlots.size();
//		}
//		else if constexpr (std::same_as<ID, ValueID>)
//		{
//			return id < values.size();
//		}
//		else if constexpr (std::same_as<ID, CompoundValueID>)
//		{
//			return id < compoundValues.size();
//		}
//		else if constexpr (std::same_as<ID, FunctionID>)
//		{
//			return id < functions.size();
//		}
//		else if constexpr (std::same_as<ID, TableID>)
//		{
//			return id < tables.size();
//		}
//		else if constexpr (std::same_as<ID, FieldID>)
//		{
//			return id < fields.size();
//		}
//		else
//		{
//			return false;
//		}
//	}
//
//	bool IDInRange(SymRefPair pair) const noexcept
//	{
//		return IDInRange(pair.symbol) && IDInRange(pair.reference);
//	}
//
//	bool IDInRange(IDKey idKey) const noexcept;
//
//	SymbolID AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
//					   Symbol::Kind kind, size_t visibleFrom);
//	SymbolID AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//					   Symbol::Kind kind, size_t visibleFrom, IDKey valType);
//	SymbolID AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
//							size_t visibleFrom, TableID tblId);
//	SymbolID AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//							size_t visibleFrom, TableID tblId, IDKey valType);
//
//	ReferenceID AddReference(SymbolID symId, Reference ref);
//	ReferenceID AddReference(SymbolID symId, SourceLocation loc, ScopeID scope,
//							 size_t visibleFrom, Reference::Activity activity);
//	ReferenceID AddReference(SymbolID symId, SourceLocation loc, ScopeID scope,
//							 size_t visibleFrom, Reference::Activity activity, IDKey valType);
//
//	ValueID MakeValue();
//	ValueID MakeValue(IDKey type);
//	CompoundValueID ConvertToCompoundValue(ValueID valId);
//
//	TableID MakeTable();
//	FieldID AddField(TableID tblId, SymbolID symId);
//	FunctionID MakeFunction();
//	FunctionID MakeFunction(ScopeID fnScopeId);
//
//	ReferenceID GetDeclarationReference(SymbolID symId) const;
//	bool IsDeclarationReference(SymbolID symId, ReferenceID refId) const;	
//
//	SymRefPair FindVisibleSymbol(const SymbolIdentifiers& symIdents, ScopeID curScope, 
//								 size_t byteOffset) const;
//	SymRefPair FindVisibleSymbol(const SymbolIdentifierTree& symIdents, ScopeID curScope, 
//								 size_t byteOffset) const;
//	SymRefPair FindVisibleSymbol(SymRefPair parentSymRefPair, const SymbolIdentifierTree& symIdents, 
//								 ScopeID curScope, size_t byteOffset) const;
//
//	ReferenceID FindLastVisibleReference(SymbolID symId, ScopeID curScope, size_t byteOffset) const;
//	SymRefPair FindVisibleSymbol(std::string_view symName, ScopeID curScope, size_t byteOffset) const;
//	std::vector<SymRefPair> FindVisibleSymbols(const SymbolIdentifiers& symIdents, 
//											   ScopeID curScope, size_t byteOffset) const;
//	SymRefPair FindDeepestParentTableSymbol(const SymbolIdentifiers& symIdents, 
//											ScopeID curScope, size_t byteOffset) const;
//};
//
//struct ParsedIndexSymbols
//{
//	std::vector<SymRefPair> symRefPairs;
//	std::vector<Reference::Activity> activities;
//
//	void Reserve(size_t count) { symRefPairs.reserve(count); activities.reserve(count); }
//
//	static ParsedIndexSymbols Parse(TreeCursor& cursor, ScopeID curScope, size_t byteOffset, 
//									Reference::Activity rw, ParseContext& ctx);
//	static ParsedIndexSymbols Parse(const SymbolIdentifiers& symIdents, ScopeID curScope, 
//									size_t byteOffset, Reference::Activity rw, ParseContext& ctx);
//	static ParsedIndexSymbols Parse(const SymbolIdentifierTree& symIdents, ScopeID curScope,
//									size_t byteOffset, Reference::Activity rw, ParseContext& ctx);
//	//static ParsedIndexSymbols Parse(std::span<const SymbolIdentifiers> symIdents, 
//	//								   const SymRefPair& start, ScopeID curScope,
//	//								   size_t byteOffset, ParseContext& ctx);
//};
//
//using ParsedCompoundUserTypes = std::vector<uint32_t>;
//
//ParsedCompoundUserTypes ParseCompoundUserTypes(const SymbolIdentifiers& symIdents, ParseContext& ctx);
//
//struct UnresolvedSymbolNode
//{
//	UnresolvedSymbolID parent; // MAY NOT NEED PARENT
//	std::vector<UnresolvedSymbolID> children;
//};
//
//struct UnresolvedSymbolTree
//{
//	UnresolvedSymbolIDVector<UnresolvedSymbolNode> nodes;
//	UnresolvedSymbolIDVector<std::string_view> names;
//	UnresolvedSymbolIDVector<uint32_t> resolvedTypes;
//	UnresolvedSymbolIDVector<LuaUsertypeMemberKind> resolvedMemberKinds;
//	UnresolvedReferenceIDVector<UnresolvedReference> references;
//	UnresolvedInvocationIDVector<UnresolvedInvocation> invocations;
//
//	std::vector<UnresolvedSymbolID> rootChildren;
//
//	size_t SymbolCount() const;
//	size_t ReferenceCount() const noexcept { return references.size(); }
//
//	UnresolvedSymbolID AddUnresolvedSymbol(std::string_view name);
//	UnresolvedReferenceID AddUnresolvedReference(UnresolvedSymbolID symId, SourceLocation loc,
//											     Reference::Activity activity, 
//												 IndexExpressionType indexType,
//												 UnresolvedReferenceID parentRefId);
//
//	UnresolvedSymbolID AddUnresolvedFieldSymbol(std::string_view name, 
//												UnresolvedSymbolID parentSymId);
//
//	UnresolvedReferenceID AddUnresolvedSymbols(const SymbolIdentifiers& symIdents,
//											   Reference::Activity activity);
//	void ResolveTypes(const ParsedLuaUserTypeInfo& userTypeInfo);
//	void ResolveTypesImpl(const ParsedLuaUserTypeInfo& userTypeInfo, 
//						  UnresolvedSymbolID curUnresolvedSymId,
//						  ParsedLuaUserTypeInfo::DataIndex parentDataIdx);
//
//	UnresolvedSymbolID GetMatchingRootSymbol(std::string_view name) const;
//	UnresolvedSymbolID GetMatchingFieldSymbol(std::string_view name, 
//											  UnresolvedSymbolID parentSymId) const;
//
//	void Clear() noexcept
//	{
//		UnresolvedSymbolIDVector<UnresolvedSymbolNode>{}.swap(nodes);
//		UnresolvedSymbolIDVector<std::string_view>{}.swap(names);
//		UnresolvedSymbolIDVector<uint32_t>{}.swap(resolvedTypes);
//		UnresolvedSymbolIDVector<LuaUsertypeMemberKind>{}.swap(resolvedMemberKinds);
//		UnresolvedReferenceIDVector<UnresolvedReference>{}.swap(references);
//		std::vector<UnresolvedSymbolID>{}.swap(rootChildren);
//	}
//};
//
//struct ParseContext
//{
//	struct TempData
//	{
//		UnresolvedSymbolTree unresolvedSymbols;
//		InvocationIDVector<Invocation> invocations;
//
//		InvocationID AddInvocation(FunctionID fnId, std::vector<IDKey>&& args);
//
//		void Clear() noexcept
//		{
//			unresolvedSymbols.Clear();
//			invocations.clear();
//		}
//	};
//
//	Model model;
//	NodeSyntax syntax;
//	TempData tempData;
//	ValueID scriptReturnValue;
//	ParsedLuaUserTypeInfo userTypeInfo;
//	std::vector<SourceLocation> eraseSpans;
//	std::vector<SourceDocumentError> errors;
//
//	template <typename ID> requires is_strong_index<ID>::value
//	bool IDInRange(ID id) const noexcept 
//	{ 
//		if constexpr (std::same_as<ID, UnresolvedSymbolID>)
//		{
//			return id.idValue < tempData.unresolvedSymbols.SymbolCount()
//		}
//		else if constexpr (std::same_as<ID, UnresolvedReferenceID>)
//		{
//			return id.idValue < tempData.unresolvedSymbols.ReferenceCount();
//		}
//		else if constexpr (std::same_as<ID, InvocationID>)
//		{
//			return id.idValue < tempData.invocations.size();
//		}
//		else
//		{
//			return model.IDInRange(id);
//		}
//	}
//	bool IDInRange(SymRefPair pair) const noexcept { return model.IDInRange(pair); }
//	bool IDInRange(IDKey idKey) const noexcept 
//	{ 
//		if (idKey.Is<UnresolvedSymbolID>()) { return IDInRange(idKey.Get<UnresolvedSymbolID>()); }
//		if (idKey.Is<UnresolvedReferenceID>()) { return IDInRange(idKey.Get<UnresolvedReferenceID>()); }
//
//		return model.IDInRange(idKey); 
//	}
//
//	SymbolID AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
//					   DeclarationSymbolKind declKind, size_t visibleFrom);
//	SymbolID AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//					   DeclarationSymbolKind declKind, size_t visibleFrom, IDKey valType);
//	SymbolID AddSymbol(const TypedIdentifier& typedIdentifier, ScopeID scope,
//					   DeclarationSymbolKind declKind, size_t visibleFrom);
//
//	SymbolID AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//							size_t visibleFrom, TableID tblId);
//	SymbolID AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope,
//							size_t visibleFrom, TableID tblId, IDKey valType);
//
//	ReferenceID AddReference(SymbolID symId, SourceLocation loc, ScopeID scope,
//							 size_t visibleFrom, Reference::Activity activity);
//	ReferenceID AddReference(SymbolID symId, SourceLocation loc, ScopeID scope,
//							 size_t visibleFrom, Reference::Activity activity, IDKey valType);
//
//	ReferenceID AddReference(SymbolID symId, Reference ref);
//
//	ValueID MakeValue() { return model.MakeValue(); }
//	ValueID MakeValue(IDKey type) { return model.MakeValue(type); }
//
//	FunctionID MakeFunction() { return model.MakeFunction(); }
//	FunctionID MakeFunction(ScopeID fnScopeId) { return model.MakeFunction(fnScopeId); }
//
//	TableID MakeTable() { return model.MakeTable(); }
//	FieldID AddField(TableID tblId, SymbolID symId) { return model.AddField(tblId, symId); }
//
//	InvocationID AddInvocation(FunctionID fnId, const TreeNode& argsNode);
//	IDKey GetInvocationReturnType(InvocationID invId) const;
//	IDKey GetReturnTypeForFunctionOrInvocation(const Value& val) const;
//	FunctionID GetKnownFunctionIDForFunctionOrInvocation(IDKey idKey) const;
//
//	//UnresolvedSymbolID AddUnresolvedSymbol(std::string_view name)
//	//{
//	//	return tempData.unresolvedSymbols.AddUnresolvedSymbol(name);
//	//}
//	UnresolvedReferenceID AddUnresolvedSymbol(std::string_view name, SourceLocation loc,
//											  Reference::Activity activity, 
//											  IndexExpressionType indexType)
//	{
//		const auto unresolvedSymId = tempData.unresolvedSymbols.AddUnresolvedSymbol(name);
//		assert(IDInRange(unresolvedSymId));
//
//		return tempData.unresolvedSymbols.AddUnresolvedReference(unresolvedSymId, loc,
//																 activity, indexType, {});
//	}
//	UnresolvedReferenceID AddUnresolvedSymbols(const SymbolIdentifiers& symIdents,
//											   Reference::Activity rw)
//	{
//		return tempData.unresolvedSymbols.AddUnresolvedSymbols(symIdents, rw);
//	}
//
//	bool IsRootSymbolKnown(const SymbolIdentifiers& symIdents, ScopeID curScope) const;
//
//	void ResolveSymbolValues();
//	void CheckUserTypeSymbolAssignments();
//
//	void AddGlobalSymbolsForFunctionCall(FunctionID fnId, ScopeID curScope, size_t byteOffset);
//
//	void AddGlobalSymbolsForFunctionCalls(const ParsedIndexSymbols& compoundSyms, 
//										  std::span<const SourceLocation> locations,
//										  ScopeID curScope);
//
//	IDKey GetAssignmentReference(TreeCursor& cursor);
//
//	std::vector<IDKey> GetFunctionParameters(FunctionID fnId) const;
//
//	std::vector<IDKey> ParseArgumentValues(const SymbolIdentifierTree& symIdents,
//										   SymbolIdentifierNodeID nodeId, ScopeID curScope) const;
//	std::vector<IDKey> ParseArgumentValues(const SymbolIdentifiers2& symIdents, ScopeID curScope, 
//										   size_t index);
//
//	void AddError(const TreeNode& node, std::string_view msg);
//	void AddError(const TreeCursor& cursor, std::string_view msg);
//	void AddError(SourceLocation loc, std::string_view msg);
//};
//
//void AddVariableDeclarations(TreeCursor& cursor, ParseContext& ctx);
//void AddAssignmentStatements(TreeCursor& cursor, ParseContext& ctx);
//void AddTableFields(TreeCursor& cursor, TableID tblId, ParseContext& ctx);
//void AddFunctionDeclaration(TreeCursor& cursor, ParseContext& ctx);
//bool AddFunctionDefinition(TreeCursor& cursor, FunctionID fnId, ParseContext& ctx);
//void AddReturnValue(TreeCursor& cursor, ParseContext& ctx);
//IDKey ResolveExpressionValue(TreeCursor& cursor, ParseContext& ctx, bool precedingFnCall = false);
//
//void ProcessBody(TreeCursor& cursor, ParseContext& ctx);
//
//void BuildScopesAndGatherSymbols(TreeCursor& cursor, ParseContext& ctx);
//
//uint32_t ResolveTypeHint(std::string_view typeHint, ParseContext& ctx);
//
//} // ui
//
//#endif