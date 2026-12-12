//#pragma once
//#include "../../FeatureFlags.h"
//
//#if IMGUI_ENABLED
//#include "LuaSourceParserCommon.h"
//#include "../../core/StableSOA.h"
//#include "TreeCursor.h"
//#include "TreeFieldIDReference.h"
//#include <magic_enum/magic_enum.hpp>
//
//namespace ui {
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
//template <size_t unique>
//struct StrongIndex
//{
//	uint32_t value = Null<uint32_t>();
//	explicit constexpr operator bool() const noexcept { return value != Null<uint32_t>(); }
//	constexpr bool operator!() const noexcept { return value == Null<uint32_t>(); }
//
//	constexpr auto operator<=>(const StrongIndex& other) const noexcept = default;
//	constexpr auto operator<=>(size_t i) const noexcept
//	{
//		return static_cast<size_t>(value) <=> i;
//	}
//};
//
//} // ui
//
//namespace std {
//
//template <size_t unique>
//struct hash<ui::StrongIndex<unique>> {
//	size_t operator()(const ui::StrongIndex<unique> id) const noexcept {
//		return std::hash<uint32_t>{}(id.value);
//	}
//};
//
//} // std
//
//namespace ui {
//
//template <typename> struct is_strong_index : std::false_type {};
//template <size_t unique> struct is_strong_index<StrongIndex<unique>> : std::true_type {};
//
//template <typename ID, typename T> requires is_strong_index<ID>::value
//class StrongIndexVector
//{
//public:
//	template <typename U> requires std::convertible_to<U, T>
//	void push_back(U&& u) { data_.push_back(std::forward<U>(u)); }
//
//	template <typename...Args> requires std::constructible_from<T, Args...>
//	T& emplace_back(Args&&...args) { return data_.emplace_back(std::forward<Args>(args)...); }
//
//	T& operator[](ID id) { return data_[static_cast<size_t>(id.value)]; }
//	const T& operator[](ID id) const { return data_[static_cast<size_t>(id.value)]; }
//
//	auto begin() { return data_.begin(); }
//	auto begin() const { return data_.begin(); }
//	auto end() { return data_.end(); }
//	auto end() const { return data_.end(); }
//
//	bool empty() const noexcept { return data_.empty(); }
//	size_t size() const noexcept { return data_.size(); }
//
//	T& front() { return data_.front(); }
//	const T& front() const { return data_.front(); }
//	T& back() { return data_.back(); }
//	const T& back() const { return data_.back(); }
//
//private:
//	std::vector<T> data_;
//};
//
//using SymbolID = StrongIndex<0>;
//using ScopeID = StrongIndex<1>;
//using TableID = StrongIndex<2>;
//using ReferenceID = StrongIndex<3>;
//using ValueID = StrongIndex<4>;
//using FunctionID = StrongIndex<5>;
//using FieldID = StrongIndex<6>;
//using ReferenceSlotID = StrongIndex<7>;
//using DeclarationNodeID = StrongIndex<8>;
//using SentinelTypeID = StrongIndex<9>;
//using CompoundValueID = StrongIndex<10>;
//using UnresolvedSymbolID = StrongIndex<11>;
//
//template <typename T> using SymbolIDVector = StrongIndexVector<SymbolID, T>;
//template <typename T> using ScopeIDVector = StrongIndexVector<ScopeID, T>;
//template <typename T> using TableIDVector = StrongIndexVector<TableID, T>;
//template <typename T> using ReferenceIDVector = StrongIndexVector<ReferenceID, T>;
//template <typename T> using ValueIDVector = StrongIndexVector<ValueID, T>;
//template <typename T> using FunctionIDVector = StrongIndexVector<FunctionID, T>;
//template <typename T> using FieldIDVector = StrongIndexVector<FieldID, T>;
//template <typename T> using ReferenceSlotIDVector = StrongIndexVector<ReferenceSlotID, T>;
//template <typename T> using DeclarationNodeIDVector = StrongIndexVector<DeclarationNodeID, T>;
//template <typename T> using CompoundValueIDVector = StrongIndexVector<CompoundValueID, T>;
//template <typename T> using UnresolvedSymbolIDVector = StrongIndexVector<UnresolvedSymbolID, T>;
//
//inline constexpr ScopeID kEnvScopeId{ 0 };
//
//struct IDKey
//{
//	uint32_t idType = Null<uint32_t>();
//	uint32_t idValue = Null<uint32_t>();
//
//	template <typename ID> requires is_strong_index<ID>::value
//	constexpr bool Is() const noexcept { return idType == TypeInfo<ID>::hash32; }
//
//	template <typename ID> requires is_strong_index<ID>::value
//	constexpr ID Get() const noexcept { return ID{ .value = idValue }; }
//	
//	constexpr operator bool() const noexcept { return idType != Null<uint32_t>() &&
//											          idValue != Null<uint32_t>(); }
//	constexpr bool operator!() const noexcept { return !(*this); }
//
//	template <typename ID> requires is_strong_index<ID>::value
//	static constexpr IDKey Create(size_t idVal)
//	{
//		return { .idType = TypeInfo<ID>::hash32, .idValue = static_cast<uint32_t>(idVal) };
//	}
//	template <typename ID> requires is_strong_index<ID>::value
//	static constexpr IDKey Create(ID idVal)
//	{
//		return { .idType = TypeInfo<ID>::hash32, .idValue = idVal.value };
//	}
//};
//
//// OPERATION
//enum class OperationType : uint8_t
//{
//	Unknown = 0,
//	Not,
//	Length,
//	Negative,
//	BitwiseNot,
//	Or,
//	And,
//	Less,
//	LessOrEq,
//	Eq,
//	NotEq,
//	GreaterOrEq,
//	Greater,
//	BitwiseOr,
//	BitwiseXor,
//	BitwiseAnd,
//	BitwiseLShift,
//	BitwiseRShift,
//	Plus,
//	Minus,
//	Mult,
//	Divide,
//	FloorDivide,
//	Modulo
//};
//
//inline constexpr bool IsUnaryOperation(OperationType type)
//{
//	using UL = std::underlying_type_t<OperationType>;
//	return static_cast<UL>(type) > static_cast<UL>(0) &&
//		   static_cast<UL>(type) < static_cast<UL>(4);
//}
//
//inline constexpr OperationType GetUnaryOperationType(std::string_view sv)
//{
//	using enum OperationType;
//
//	if (sv == "not") { return Not; }
//	if (sv == "#") { return Length; }
//	if (sv == "-") { return Negative; }
//	if (sv == "~") { return BitwiseNot; }
//
//	return Unknown;
//}
//
//inline constexpr OperationType GetBinaryOperationType(std::string_view sv)
//{
//	using enum OperationType;
//	if (sv == "or") { return Or; }
//	if (sv == "and") { return And; }
//	if (sv == "<") { return Less; }
//	if (sv == "<=") { return LessOrEq; }
//	if (sv == "==") { return Eq; }
//	if (sv == "~=") { return NotEq; }
//	if (sv == ">=") { return GreaterOrEq; }
//	if (sv == ">") { return Greater; }
//	if (sv == "|") { return BitwiseOr; }
//	if (sv == "~") { return BitwiseXor; }
//	if (sv == "&") { return BitwiseAnd; }
//	if (sv == "<<") { return BitwiseLShift; }
//	if (sv == ">>") { return BitwiseRShift; }
//	if (sv == "+") { return Plus; }
//	if (sv == "-") { return Minus; }
//	if (sv == "*") { return Mult; }
//	if (sv == "/") { return Divide; }
//	if (sv == "//") { return FloorDivide; }
//	if (sv == "%") { return Modulo; }
//
//	return Unknown;
//}
//
//struct ParseContext;
//
//// SCOPE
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
//
//	ScopeID current = {};
//
//	size_t Size() const;
//	ScopeID PushScope(SourceLocation scopeLoc);
//	bool PopScope();
//};
//
//// VALUE
//// by the end of parsing, all value types should resolve to SentinelTypeIDs
//struct Value
//{
//	IDKey type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);
//};
//
//struct CompoundValue
//{
//	std::vector<ValueID> values;
//};
//
//struct CompoundExpression
//{
//	std::vector<IDKey> operands;
//	std::vector<OperationType> operations;
//	std::vector<size_t> precedence;
//};
//
//struct Visibility
//{
//	SourceLocation location;
//	ScopeID scope;
//	size_t visibleFrom;
//
//	bool IsVisible(size_t byteOffset, const ScopeTree& scopes) const;
//};
//
//struct DeclarationData
//{
//	std::string_view name;
//	IDKey meta;
//	Visibility visibility;
//};
//
//// FIELD
//struct Field
//{
//	std::string_view name;
//	SourceLocation location;
//	ReferenceSlotID referenceSlot;
//};
//
//// TABLE
//struct Table
//{
//	std::unordered_map<std::string_view, FieldID> fields;
//};
//
//
//// REFERENCE
//struct Reference
//{
//	enum Activity : uint8_t
//	{
//		Read = 1 << 0,
//		Write = 1 << 1,
//		Invocation = 1 << 2
//	};
//
//	Visibility visibility;
//	uint8_t activity;
//	ValueID value;
//};
//
//// SYMBOL
//enum class SymbolKind
//{
//	Local,
//	Global,
//	Parameter,
//	LoopVariable
//};
//
//struct Symbol
//{
//	DeclarationData declaration;
//	SymbolKind kind = SymbolKind::Global;
//	ReferenceSlotID referenceSlot;
//};
//
//// FUNCTION
//struct Function
//{
//	ScopeID innerScope;
//	ValueID returnValue;
//};
//
//struct ReferenceError
//{
//	enum class Type : uint8_t
//	{
//
//	};
//
//	uint16_t data = 0;
//	std::string_view message;
//
//	constexpr bool IsUseable() const noexcept
//	{
//		return static_cast<bool>(data >> 8);
//	}
//
//	constexpr Type GetType() const noexcept
//	{
//		return static_cast<Type>(data & 0xFF);
//	}
//};
//
//
//// PARSED SYMBOL IDENTIFIERS
//struct SymbolIdentifiers
//{
//	std::vector<std::string_view> text;
//	std::vector<SourceLocation> locations;
//	std::vector<IndexExpressionType> indexTypes;
//	std::vector<bool> invocations;
//
//	operator bool() const { return !text.empty() && indexTypes.size() == text.size() - 1; }
//	bool operator!() const { return !(*this); }
//
//	static SymbolIdentifiers Parse(TreeCursor& cursor, ParseContext& ctx);
//
//	bool IsTable() const
//	{
//		if (text.size() >= 2)
//		{
//			assert(locations.size() == text.size());
//			assert(locations.size() == invocations.size());
//			assert(indexTypes.size() == text.size() - 1);
//			return true;
//		}
//		return false;
//	}
//};
//
//struct ExpressionItemPassthrough
//{
//	IDKey item;
//	SourceLocation declLocation;
//	size_t visibleFrom;
//	ScopeID scope;
//};
//
////struct ExpressionNodeData
////{
////	SymbolID symbol;
////	IDKey 
////};
//
//using ExpressionNodeIdsToResolveMap = std::unordered_map<std::uintptr_t, IDKey>;
//
//// CONTEXT
//struct ParseContext
//{
//	struct TemporaryData
//	{
//		std::unordered_map<std::uintptr_t, std::vector<SymbolID>> declarationNodeIds;
//		std::unordered_map<std::uintptr_t, FunctionID> functionDefinitionNodeIds;
//		std::vector<std::pair<std::string_view, SymbolID>> declaredTypes;
//		SymbolID currentDeclarationId{ 0 };
//		size_t currentDeclaredTypeIndex = 0;
//
//		const std::vector<SymbolID>& GetSymbolsForDeclarationNode(const TreeNode& node)
//		{
//			auto it = declarationNodeIds.find(node.GetID());
//			return (it != declarationNodeIds.end()) ? it->second : Null<std::vector<SymbolID>>();
//		}
//
//		SymbolID GetNextDeclarationID()
//		{
//			return { currentDeclarationId.value++ };
//		}
//
//		std::string_view GetNextDeclaredType()
//		{
//			if (currentDeclaredTypeIndex >= declaredTypes.size()) { return {}; }
//
//			return declaredTypes[currentDeclaredTypeIndex++].first;
//		}
//
//		bool CurrentSymbolHasDeclaredType() const
//		{
//			if (currentDeclaredTypeIndex >= declaredTypes.size()) { return false; }
//
//			const auto [typeName, symId] = declaredTypes[currentDeclaredTypeIndex];
//			assert(!typeName.empty());
//
//			return symId == currentDeclarationId;
//		}
//	};
//
//	ScopeTree scopes;
//	SymbolIDVector<Symbol> symbols;
//	FunctionIDVector<Function> functions;
//	TableIDVector<Table> tables;
//	FieldIDVector<Field> fields;
//	ReferenceIDVector<Reference> references;
//	ReferenceSlotIDVector<std::vector<ReferenceID>> referenceSlots;
//	ValueIDVector<Value> values;
//	CompoundValueIDVector<CompoundValue> compoundValues;
//
//	TemporaryData tempData;
//
//	ParsedLuaUserTypeInfo userTypeInfo;
//	 
//	ValueID scriptReturnValue;
//	std::vector<SourceLocation> eraseSpans;
//	std::vector<SourceDocumentError> errors;
//
//	static inline FieldIDReference fieldId{};
//
//	static ParseContext Create(const TSLanguage* lang);
//
//	void AddError(const TreeNode& node, std::string_view msg);
//	void AddError(const TreeCursor& cursor, std::string_view msg);
//
//	SourceLocation GetSymbolVisibleRange(SymbolID symId) const;
//	ReferenceID GetLastVisibleSymbolReference(std::string_view symName, ScopeID curScope, 
//											  size_t byteOffset) const;
//	ReferenceID GetLastVisibleReference(SymbolID symId, size_t byteOffset) const;
//	ReferenceID GetLastVisibleReference(FieldID fieldId, size_t byteOffset) const;
//	ReferenceID GetLastVisibleReference(FieldID fieldId, size_t byteOffset) const;
//	ReferenceID GetReferenceAt(SymbolID symId, size_t byteOffset) const;
//
//	SymbolID AddSymbol(std::string_view name, SourceLocation symLoc, SourceLocation declLoc,
//					   SymbolKind kind, size_t visibleFrom, std::string_view declaredType);
//
//	FunctionID AddFunction(SymbolID fnSymId, ScopeID fnScopeId);
//	FunctionID AddFunction(FieldID fieldId, ScopeID fnScopeId);
//	FunctionID AddFunction(IDKey idKey, ScopeID fnScopeId);
//	TableID AddTable(SymbolID tblSymId);
//	TableID AddTable(FieldID fieldId);
//	TableID AddTable(IDKey idKey);
//	FieldID AddField(TableID tblId, std::string_view name, SourceLocation fieldLoc, 
//					 SourceLocation declLoc, size_t visibleFrom, ScopeID scope);
//	ReferenceID AddReference(SymbolID symId, Visibility vis, Reference::Activity activity,
//							 ValueID valId);
//
//	const std::vector<ReferenceID>& GetSymbolReferenceIDs(SymbolID symId) const;
//
//	TableID FindTableForSymbolIdentifiers(const SymbolIdentifiers& identifiers,
//										  size_t byteOffset) const;
//
//	ReferenceID GetLastVisibleReference(const SymbolIdentifiers& identifiers,
//										ScopeID curScope, size_t byteOffset) const;
//	ReferenceID GetLastVisibleReferenceAndResolveFunctionCalls(
//		const SymbolIdentifiers& identifiers,
//		ScopeID curScope, size_t byteOffset);
//
//	void AddGlobalSymbolReferencesForFunctionCall(FunctionID fnId, ScopeID curScope,
//												  SourceLocation fnCallLoc, size_t visFrom);
//	void ResolveSymbolIdentifiersFunctionCalls(const SymbolIdentifiers& symIdents, ScopeID curScope,
//											   size_t byteOffset);
//
//	ValueID AddFunctionReturnValue(TreeCursor& cursor, ScopeID curScope);
//
//	ValueID AddValue();
//	ValueID AddValue(IDKey idKey);
//	CompoundValueID AddCompoundValue();
//	bool SetValueID(ValueID& recipient, ValueID assignValId);
//	bool SetValueType(ValueID valId, IDKey type);
//	bool IsCompoundValue(ValueID valId) const;
//	bool ConvertSimpleValueToCompound(ValueID valId);
//
//	SymbolID FindVisibleSymbol(std::string_view symName, ScopeID curScope, size_t byteOffset) const;
//	TableID FindVisibleTable(std::string_view tableName, ScopeID curScope, size_t byteOffset) const;
//
//	ReferenceID GetDeclarationReference(SymbolID symId) const;
//	ReferenceID GetDeclarationReference(FieldID fieldId) const;
//	ValueID GetDeclarationValue(SymbolID symId) const;
//	ValueID GetDeclarationValue(FieldID fieldId) const;
//	ValueID GetDeclarationValue(IDKey idKey) const;
//
//	FunctionID FindFunctionForScope(ScopeID scopeId) const;
//
//	bool SymbolDeclarationInsideScope(SymbolID symId, ScopeID scopeId) const;
//};
//
//void BuildScopesAndGatherDeclarations(TreeCursor& cursor, ParseContext& ctx);
//
//void ResolveReferences(TreeCursor& cursor, ParseContext& ctx);
//
//void ResolveDeclaredTypes(const ParsedLuaUserTypeInfo& userTypes, ParseContext& ctx);
//
//
//
//void CreateExpressionItems(TreeCursor& cursor, ExpressionItemPassthrough& itemData, 
//						   ParseContext& ctx);
//
//void AddTableDeclarationFields(TreeCursor& cursor, ExpressionItemPassthrough& itemData, 
//							   ParseContext& ctx);
//
//void AddFunctionDefinition(TreeCursor& cursor, ExpressionItemPassthrough& itemData,
//						   ParseContext& ctx);
//
//void ResolveVariableDeclarations(TreeCursor& cursor, ParseContext& ctx);
//
//void AddReturnStatement(TreeCursor& cursor, ParseContext& ctx);
//
//ValueID GetResolvedExpressionListValue(TreeCursor& cursor, ParseContext& ctx);
//
//} // ui
//
//#endif