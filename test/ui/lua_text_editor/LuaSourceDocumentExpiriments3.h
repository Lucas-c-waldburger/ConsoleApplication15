#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "LuaSourceParserCommon.h"
#include "../../core/StableSOA.h"
#include "TreeCursor.h"
#include "TreeFieldIDReference.h"

namespace ui {

struct NodeSyntax
{
	std::string_view source;

	std::string_view Type(const TSNode& node) const { return ts_node_type(node); }
	std::string_view Text(const TSNode& node) const
	{
		const uint32_t start = ts_node_start_byte(node);
		const uint32_t end = ts_node_end_byte(node);

		if (end >= start && end <= source.size())
		{
			return source.substr(start, end - start);
		}

		return {};
	}
	size_t Start(const TSNode& node) const { return ts_node_start_byte(node); }
	size_t End(const TSNode& node) const { return ts_node_end_byte(node); }
	SourceLocation Location(const TSNode& node) const { return { Start(node), End(node) }; }
	size_t ChildCount(const TSNode& node) const { return ts_node_child_count(node); }
	size_t NamedChildCount(const TSNode& node) { ts_node_named_child_count(node); }
};

namespace detail {
struct UnresolvedLuaTypeId;
struct NilLuaTypeId;
} // detail

inline constexpr uint32_t kUnresolvedLuaTypeId =
	TypeInfo<detail::UnresolvedLuaTypeId>::hash32;
inline constexpr uint32_t kNilLuaTypeId =
	TypeInfo<detail::NilLuaTypeId>::hash32;

template <size_t unique>
struct StrongIndex
{
	uint32_t value = Null<uint32_t>();
	explicit constexpr operator bool() const noexcept { return value != Null<uint32_t>(); }
	constexpr bool operator!() const noexcept { return value == Null<uint32_t>(); }

	constexpr auto operator<=>(const StrongIndex& other) const noexcept = default;
	constexpr auto operator<=>(size_t i) const noexcept
	{
		return static_cast<size_t>(value) <=> i;
	}

	constexpr StrongIndex& operator++() { return ++value; }
};

} // ui

namespace std {

template <size_t unique>
struct hash<ui::StrongIndex<unique>> {
	size_t operator()(const ui::StrongIndex<unique> id) const noexcept {
		return std::hash<uint32_t>{}(id.value);
	}
};

} // std

namespace ui {

template <typename> struct is_strong_index : std::false_type {};
template <size_t unique> struct is_strong_index<StrongIndex<unique>> : std::true_type {};

template <typename ID, typename T> requires is_strong_index<ID>::value
	class StrongIndexVector
{
public:
	template <typename U> requires std::convertible_to<U, T>
	void push_back(U&& u) { data_.push_back(std::forward<U>(u)); }

	template <typename...Args> requires std::constructible_from<T, Args...>
	T& emplace_back(Args&&...args) { return data_.emplace_back(std::forward<Args>(args)...); }

	T& operator[](ID id) { return data_[static_cast<size_t>(id.value)]; }
	const T& operator[](ID id) const { return data_[static_cast<size_t>(id.value)]; }

	auto begin() { return data_.begin(); }
	auto begin() const { return data_.begin(); }
	auto end() { return data_.end(); }
	auto end() const { return data_.end(); }

	bool empty() const noexcept { return data_.empty(); }
	size_t size() const noexcept { return data_.size(); }

	T& front() { return data_.front(); }
	const T& front() const { return data_.front(); }
	T& back() { return data_.back(); }
	const T& back() const { return data_.back(); }

private:
	std::vector<T> data_;
};

using SymbolID = StrongIndex<0>;
using ScopeID = StrongIndex<1>;
using TableID = StrongIndex<2>;
using ReferenceID = StrongIndex<3>;
using ValueID = StrongIndex<4>;
using FunctionID = StrongIndex<5>;
using FieldID = StrongIndex<6>;
using ReferenceSlotID = StrongIndex<7>;
using SentinelTypeID = StrongIndex<8>;
using CompoundValueID = StrongIndex<9>;
using CompoundKeyID = StrongIndex<10>;

template <typename T> using SymbolIDVector = StrongIndexVector<SymbolID, T>;
template <typename T> using ScopeIDVector = StrongIndexVector<ScopeID, T>;
template <typename T> using TableIDVector = StrongIndexVector<TableID, T>;
template <typename T> using ReferenceIDVector = StrongIndexVector<ReferenceID, T>;
template <typename T> using ValueIDVector = StrongIndexVector<ValueID, T>;
template <typename T> using FunctionIDVector = StrongIndexVector<FunctionID, T>;
template <typename T> using FieldIDVector = StrongIndexVector<FieldID, T>;
template <typename T> using ReferenceSlotIDVector = StrongIndexVector<ReferenceSlotID, T>;
template <typename T> using CompoundValueIDVector = StrongIndexVector<CompoundValueID, T>;
template <typename T> using CompoundKeyIDVector = StrongIndexVector<CompoundKeyID, T>;

inline constexpr ScopeID kEnvScopeId{ 0 };

struct IDKey
{
	uint32_t idType = Null<uint32_t>();
	uint32_t idValue = Null<uint32_t>();

	template <typename ID> requires is_strong_index<ID>::value
	constexpr bool Is() const noexcept { return idType == TypeInfo<ID>::hash32; }

	template <typename ID> requires is_strong_index<ID>::value
	constexpr ID Get() const noexcept { return ID{ .value = idValue }; }

	constexpr operator bool() const noexcept 
	{
		return idType != Null<uint32_t>() && idValue != Null<uint32_t>();
	}
	constexpr bool operator!() const noexcept { return !(*this); }

	template <typename ID> requires is_strong_index<ID>::value
	static constexpr IDKey Create(size_t idVal)
	{
		return { .idType = TypeInfo<ID>::hash32, .idValue = static_cast<uint32_t>(idVal) };
	}
	template <typename ID> requires is_strong_index<ID>::value
	static constexpr IDKey Create(ID idVal)
	{
		return { .idType = TypeInfo<ID>::hash32, .idValue = idVal.value };
	}
};

struct ScopeNode
{
	ScopeID parent = Null<ScopeID>();
	std::vector<ScopeID> children;
};

struct ScopeTree
{
	ScopeIDVector<ScopeNode> nodes;
	ScopeIDVector<SourceLocation> locations;
	ScopeIDVector<std::vector<SymbolID>> declarations;

	ScopeID current;

	size_t Size() const;
	ScopeID PushScope(SourceLocation scopeLoc);
	bool PopScope();
};

struct Value
{
	IDKey type = IDKey::Create<SentinelTypeID>(kUnresolvedLuaTypeId);

	bool IsCompound() const noexcept { return type.Is<CompoundValueID>(); }
	bool IsResolved() const noexcept { return !type.Is<SentinelTypeID>() ||
											   type.idValue != kUnresolvedLuaTypeId; }
};

struct CompoundValue
{
	std::vector<ValueID> values;
};

struct Table
{
	std::vector<FieldID> fields;
};

struct CompoundKey
{
	std::vector<IDKey> ids;
};

struct Reference
{
	enum Activity : uint8_t
	{
		Read = 1 << 0,
		Write = 1 << 1,
		Invocation = 1 << 2,
		Declaration = 1 << 3
	};

	SourceLocation location;
	ScopeID scope;
	size_t visibleFrom = 0;
	uint8_t activity = 0;
	ValueID value;
};

struct Symbol
{
	enum class Kind
	{
		Local,
		Global,
		Parameter,
		Field,
		LoopVariable
	};

	std::string_view name;
	Kind kind = Kind::Global;
	ReferenceSlotID referenceSlot;
	FieldID field;
};

struct Function
{
	ScopeID innerScope;
	ValueID returnValue;
};

struct Field
{
	SymbolID symbol;
	TableID table;
};

struct ParseContext;

struct SymbolIdentifiers
{
	std::vector<std::string_view> text;
	std::vector<SourceLocation> locations;
	std::vector<IndexExpressionType> indexTypes;
	std::vector<bool> invocations;

	operator bool() const { return !text.empty() && indexTypes.size() == text.size() - 1; }
	bool operator!() const { return !(*this); }

	static SymbolIdentifiers Parse(TreeCursor& cursor, ParseContext& ctx);
};

struct TypedIdentifier
{
	std::string_view symbolName;
	std::string_view typeName;
	SourceLocation nameSpan;
	SourceLocation typeSpan;

	explicit operator bool() const noexcept { return !symbolName.empty() && nameSpan.end > nameSpan.start; }
	bool operator!() const noexcept { return !(static_cast<bool>(*this)); }

	bool HasType() const noexcept { return !typeName.empty() && typeSpan.end > typeSpan.start; }

	static TypedIdentifier Parse(TreeCursor& cursor, ParseContext& ctx);
};

struct SymRefPair
{
	SymbolID symbol;
	ReferenceID reference;
};

struct Model
{
	ScopeTree scopes;
	SymbolIDVector<Symbol> symbols;
	FunctionIDVector<Function> functions;
	TableIDVector<Table> tables;
	ReferenceIDVector<Reference> references;
	ReferenceSlotIDVector<std::vector<ReferenceID>> referenceSlots;
	ValueIDVector<Value> values;
	FieldIDVector<Field> fields;
	CompoundValueIDVector<CompoundValue> compoundValues;
	CompoundKeyIDVector<CompoundKey> compoundKeys;

	template <typename ID> requires is_strong_index<ID>::value
	bool IDInRange(ID id) const noexcept
	{
		if constexpr (std::same_as<ID, SymbolID>)
		{
			return id < symbols.size();
		}
		else if constexpr (std::same_as<ID, ScopeID>)
		{
			return id < scopes.Size();
		}
		else if constexpr (std::same_as<ID, ReferenceID>)
		{
			return id < references.size();
		}
		else if constexpr (std::same_as<ID, ReferenceSlotID>)
		{
			return id < referenceSlots.size();
		}
		else if constexpr (std::same_as<ID, ValueID>)
		{
			return id < values.size();
		}
		else if constexpr (std::same_as<ID, CompoundValueID>)
		{
			return id < compoundValues.size();
		}
		else if constexpr (std::same_as<ID, FunctionID>)
		{
			return id < functions.size();
		}
		else if constexpr (std::same_as<ID, TableID>)
		{
			return id < tables.size();
		}
		else if constexpr (std::same_as<ID, FieldID>)
		{
			return id < fields.size();
		}
		else if constexpr (std::same_as<ID, CompoundKeyID>)
		{
			return id < compoundKeys.size();
		}
		else
		{
			return false;
		}
	}

	bool IDInRange(SymRefPair pair) const noexcept
	{
		return IDInRange(pair.symbol) && IDInRange(pair.reference);
	}

	SymbolID AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
					   Symbol::Kind kind, size_t visibleFrom);
	SymbolID AddFieldSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
							size_t visibleFrom, TableID tblId);
	ReferenceID AddReference(SymbolID symId, Reference ref);
	ValueID MakeValue();
	ValueID MakeValue(IDKey type);

	TableID MakeTable();
	FieldID AddField(TableID tblId, SymbolID symId);
	FunctionID MakeFunction();
	FunctionID MakeFunction(ScopeID fnScopeId);

	ReferenceID GetDeclarationReference(SymbolID symId) const;
	bool IsDeclarationReference(SymbolID symId, ReferenceID refId) const;	

	//SymbolID FindVisibleSymbol(std::string_view symName, ScopeID curScope, size_t byteOffset) const;
	SymRefPair FindVisibleSymbol(const SymbolIdentifiers& symIdents, ScopeID curScope, size_t byteOffset) const;
	ReferenceID FindLastVisibleReference(SymbolID symId, ScopeID curScope, size_t byteOffset) const;
	SymRefPair FindVisibleSymbol(std::string_view symName, ScopeID curScope, size_t byteOffset) const;
};


struct ParsedCompoundSymbols
{
	std::vector<SymRefPair> symRefPairs;
	std::vector<bool> invocations;

	static ParsedCompoundSymbols Parse(TreeCursor& cursor, ScopeID curScope, size_t byteOffset, 
									   ParseContext& ctx);
};

struct ParseContext
{
	struct TempData
	{
		struct ReferenceExpression
		{
			ReferenceID reference;
			uint32_t expressionIndex;
		};

		std::vector<std::pair<std::string_view, SymbolID>> declaredTypes;
		std::vector<ReferenceExpression> referenceExpressions;
	};

	Model model;
	NodeSyntax syntax;
	TempData tempData;
	ValueID scriptReturnValue;
	std::vector<SourceLocation> eraseSpans;
	std::vector<SourceDocumentError> errors;

	template <typename ID> requires is_strong_index<ID>::value
	bool IDInRange(ID const) const noexcept { return model.IDInRange(id); }

	bool IDInRange(SymRefPair pair) const noexcept { return model.IDInRange(pair); }

	size_t SymbolCount() const noexcept { return model.symbols.size(); }
	size_t ReferenceCount() const noexcept { return model.references.size(); }
	size_t ReferenceSlotCount() const noexcept { return model.referenceSlots.size(); }

	SymbolID AddSymbol(std::string_view name, SourceLocation loc, ScopeID scope, 
					   Symbol::Kind kind, size_t visibleFrom);
	SymbolID AddSymbol(const TypedIdentifier& typedIdentifier, ScopeID scope,
					   Symbol::Kind kind, size_t visibleFrom);

	ReferenceID AddReference(SymbolID symId, Reference ref);

	ValueID MakeValue() { return model.MakeValue(); }
	ValueID MakeValue(IDKey type) { return model.MakeValue(type); }

	FunctionID MakeFunction() { return model.MakeFunction(); }
	FunctionID MakeFunction(ScopeID fnScopeId) { return model.MakeFunction(fnScopeId); }

	TableID MakeTable() { return model.MakeTable(); }
	FieldID AddField(TableID tblId, SymbolID symId) { return model.AddField(tblId, symId); }

	bool IsLatestSymbol(SymbolID symId) const;

	void AddError(const TreeNode& node, std::string_view msg);
	void AddError(const TreeCursor& cursor, std::string_view msg);
};

void AddVariableDeclarations(TreeCursor& cursor, ParseContext& ctx);
void AddAssignmentStatements(TreeCursor& cursor, ParseContext& ctx);
void AddTableFields(TreeCursor& cursor, TableID tblId, ParseContext& ctx);
void AddFunctionDeclaration(TreeCursor& cursor, ParseContext& ctx);
bool AddFunctionDefinition(TreeCursor& cursor, FunctionID fnId, ParseContext& ctx);
void AddReturnValue(TreeCursor& cursor, FunctionID curFnId, ParseContext& ctx);
IDKey ResolveExpressionValue(TreeCursor& cursor, ParseContext& ctx, bool precedingFnCall = false);

void ProcessBody(TreeCursor& cursor, FunctionID curFnId, ParseContext& ctx);

void BuildScopesAndGatherSymbols(TreeCursor& cursor, ParseContext& ctx);



} // ui

#endif