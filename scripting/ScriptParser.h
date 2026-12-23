#pragma once
#include "ParsedLuaUserTypeInfo.h"
#include "parser/TreePointers.h"
#include "parser/NodeName.h"
#include "../../components/ComponentConcepts.h"
#include "../../ecs/EntityT.h"
#include "../../core/InlineStorage.h"
#include "../../core/TypeUtils.h"
#include "../../core/Result.h"
#include "parser/ComponentSchemaParser.h"

namespace lua {

using ComponentSchemaID = uint8_t;
using ComponentSchemaInstanceID = uint32_t;

struct ComponentSchemaDecomposedInstance
{
	uint32_t index = Null<uint32_t>();
	uint8_t generation = 0;
};

inline constexpr ComponentSchemaDecomposedInstance 
DecomposeComponentSchemaInstanceID(ComponentSchemaInstanceID id)
{
	return {
		.index = static_cast<uint32_t>(id & 0x00FFFFFF),
		.generation = static_cast<uint8_t>(id >> 24)
	};
}

inline constexpr ComponentSchemaInstanceID 
ComposeComponentSchemaInstanceID(uint32_t index, uint8_t generation)
{
	return index | (static_cast<ComponentSchemaInstanceID>(generation + 1) << 24);
}

inline constexpr ComponentSchemaInstanceID
IncrementComponentSchemaInstanceIDGeneration(ComponentSchemaInstanceID id)
{
	const auto [idx, gen] = DecomposeComponentSchemaInstanceID(id);
	if (gen >= std::numeric_limits<uint8_t>::max())
	{
		return Null<ComponentSchemaInstanceID>();
	}
	return ComposeComponentSchemaInstanceID(gen + 1, idx);
}

inline constexpr uint8_t GetComponentSchemaInstanceGeneration(ComponentSchemaInstanceID id)
{
	return static_cast<uint8_t>(id >> 24);
}

constexpr size_t GetFieldValueTypeIndex(uint32_t typeId)
{
	switch (typeId)
	{
	case kInvalidLuaTypeId: return Null<size_t>();
	case TypeInfo<int64_t>::hash32: return 0;
	case TypeInfo<bool>::hash32: return 1;
	case TypeInfo<std::string>::hash32: return 2;
	case TypeInfo<double>::hash32: return 3;
	default: return 4; // InlineStorage
	}
}

struct BoolProxy
{
	bool value;
	constexpr operator bool& () { return value; }
	constexpr bool& operator=(bool val) { value = val; return value; }
};

using ComponentSchemaFieldHeldTypes = std::tuple<
	int64_t,
	BoolProxy,
	std::string,
	double,
	InlineStorage<32>
>;

using ComponentSchemaFieldAssignableTypes = std::tuple<
	int64_t, 
	bool, 
	std::string, 
	double, 
	InlineStorage<32>
>;

template <typename T>
concept SomeComponentSchemaFieldHeldType = type_in_tuple_v<T, ComponentSchemaFieldHeldTypes>;

struct SchemaFieldAccessKey
{
	uint32_t fieldIndex = Null<size_t>();
	uint32_t columnIndex = Null<uint32_t>();
	uint32_t valueIndex = Null<uint32_t>();
	constexpr bool operator!() const noexcept 
	{ 
		return fieldIndex == Null<size_t>() || 
			   columnIndex == Null<size_t>() || 
			   valueIndex == Null<size_t>(); 
	}
};

struct ComponentSchemaInfo
{
	std::vector<std::string> schemaNames;
	std::vector<std::vector<std::string>> fieldNames;
	std::vector<std::vector<uint32_t>> fieldTypes;
	std::vector<std::vector<uint32_t>> columnIndices;

	void Clear()
	{
		schemaNames.clear();
		fieldNames.clear();
		fieldTypes.clear();
		columnIndices.clear();
	}

	void Reset()
	{
		std::vector<std::string>{}.swap(schemaNames);
		std::vector<std::vector<std::string>>{}.swap(fieldNames);
		std::vector<std::vector<uint32_t>>{}.swap(fieldTypes);
		std::vector<std::vector<uint32_t>>{}.swap(columnIndices);
	}

	size_t SchemaCount() const
	{
		const auto sz = schemaNames.size();
		assert(sz == fieldNames.size());
		assert(sz == fieldTypes.size());
		assert(sz == columnIndices.size());

		return sz;
	}

	ComponentSchemaID AddSchema(std::string_view schemaName)
	{
		assert(schemaNames.size() < static_cast<size_t>(Null<ComponentSchemaID>()));
		const auto schemaId = static_cast<ComponentSchemaID>(schemaNames.size());

		schemaNames.emplace_back(schemaName);
		fieldNames.emplace_back();
		fieldTypes.emplace_back();
		columnIndices.emplace_back();

		return schemaId;
	}

	size_t AddField(ComponentSchemaID schemaId, std::string_view fieldName, 
					uint32_t fieldType, uint32_t colIndex)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return Null<size_t>();
		}

		fieldNames[schemaIndex].emplace_back(fieldName);
		fieldTypes[schemaIndex].emplace_back(fieldType);
		columnIndices[schemaIndex].emplace_back(colIndex);

		return fieldNames[schemaIndex].size() - 1;
	}

	size_t GetFieldCount(ComponentSchemaID schemaId) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return 0;
		}

		assert(schemaIndex < fieldNames.size());

		return fieldNames[schemaIndex].size();
	}

	size_t GetFieldColumnIndex(ComponentSchemaID schemaId, size_t fieldIdx) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return Null<size_t>();
		}

		assert(schemaIndex < columnIndices.size());
		const auto& schemaColumnIndices = columnIndices[schemaIndex];
		if (fieldIdx >= schemaColumnIndices.size())
		{
			return Null<size_t>();
		}

		return schemaColumnIndices[fieldIdx];
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, size_t fieldIdx) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return kInvalidLuaTypeId;
		}

		assert(schemaIndex < fieldTypes.size());
		const auto& schemaFieldTypes = fieldTypes[schemaIndex];
		if (fieldIdx >= schemaFieldTypes.size())
		{
			return kInvalidLuaTypeId;
		}

		return schemaFieldTypes[fieldIdx];
	}

	size_t GetFieldIndex(ComponentSchemaID schemaId, std::string_view fieldName) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return Null<size_t>();
		}

		assert(fieldNames.size() == schemaNames.size());
		for (size_t i = 0; i < fieldNames[schemaIndex].size(); ++i)
		{
			if (fieldNames[schemaIndex][i] == fieldName)
			{
				return i;
			}
		}

		return Null<size_t>();
	}

	void ReserveSchemas(size_t count)
	{
		schemaNames.reserve(count);
		fieldNames.reserve(count);
		fieldTypes.reserve(count);
		columnIndices.reserve(count);
	}
};

struct ComponentSchemaInfo2
{
	std::vector<std::string> schemaNames;
	std::vector<std::vector<std::string>> fieldNames;
	std::vector<std::vector<uint32_t>> fieldTypes;
	std::vector<std::vector<uint32_t>> rowIndices;

	void Clear()
	{
		schemaNames.clear();
		fieldNames.clear();
		fieldTypes.clear();
		rowIndices.clear();
	}

	void Reset()
	{
		std::vector<std::string>{}.swap(schemaNames);
		std::vector<std::vector<std::string>>{}.swap(fieldNames);
		std::vector<std::vector<uint32_t>>{}.swap(fieldTypes);
		std::vector<std::vector<uint32_t>>{}.swap(rowIndices);
	}

	size_t SchemaCount() const
	{
		const auto sz = schemaNames.size();
		assert(sz == fieldNames.size());
		assert(sz == fieldTypes.size());
		assert(sz == rowIndices.size());

		return sz;
	}

	ComponentSchemaID NewSchema(std::string_view schemaName)
	{
		const auto schemaId = static_cast<ComponentSchemaID>(schemaNames.size());

		schemaNames.emplace_back(schemaName);
		fieldNames.emplace_back();
		fieldTypes.emplace_back();
		rowIndices.emplace_back();

		return schemaId;
	}

	size_t AddField(ComponentSchemaID schemaId, std::string_view fieldName,
					uint32_t fieldType, uint32_t rowIndex)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return Null<size_t>();
		}

		fieldNames[schemaIndex].emplace_back(fieldName);
		fieldTypes[schemaIndex].emplace_back(fieldType);
		rowIndices[schemaIndex].emplace_back(rowIndex);

		return fieldNames[schemaIndex].size() - 1;
	}

	size_t GetFieldCount(ComponentSchemaID schemaId) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		
		return (schemaIndex < SchemaCount()) ? fieldNames[schemaIndex].size() : 0;
	}

	size_t GetFieldRowIndex(ComponentSchemaID schemaId, size_t fieldIdx) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return Null<size_t>();
		}

		const auto& schemaRowIndices = rowIndices[schemaIndex];

		return (fieldIdx < schemaRowIndices.size())
			? schemaRowIndices[fieldIdx]
			: Null<size_t>();
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, size_t fieldIdx) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return kInvalidLuaTypeId;
		}

		assert(schemaIndex < fieldTypes.size());
		const auto& schemaFieldTypes = fieldTypes[schemaIndex];
		if (fieldIdx >= schemaFieldTypes.size())
		{
			return kInvalidLuaTypeId;
		}

		return schemaFieldTypes[fieldIdx];
	}

	size_t GetFieldGlobalIndex(ComponentSchemaID schemaId, std::string_view fieldName) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return Null<size_t>();
		}

		for (size_t i = 0; i < fieldNames[schemaIndex].size(); ++i)
		{
			if (fieldNames[schemaIndex][i] == fieldName)
			{
				return i;
			}
		}

		return Null<size_t>();
	}

	void ReserveSchemas(size_t count)
	{
		schemaNames.reserve(count);
		fieldNames.reserve(count);
		fieldTypes.reserve(count);
		rowIndices.reserve(count);
	}

	void ReserveFields(size_t count)
};

class ComponentSchemaInstanceOrganizer
{
private:
	using Self = ComponentSchemaInstanceOrganizer;

	std::vector<uint32_t> freeList_;
	std::vector<uint32_t> valueSlots_;
	std::vector<uint8_t> generations_;
	std::vector<uint8_t> schemaSlots_;

	template <typename Ret, auto vec>
	Ret GetVectorContents(ComponentSchemaInstanceID instanceId) const
	{
		const auto [idx, gen] = DecomposeComponentSchemaInstanceID(instanceId);

		if (static_cast<size_t>(idx) >= TotalInstanceCount() ||
			generations[idx] != gen)
		{
			return Null<Ret>();
		}

		return static_cast<Ret>((this->.vec)[idx]);
	}

public:
	const std::vector<uint32_t>& GetFreeList() const noexcept { return freeList_; }
	const std::vector<uint32_t>& GetValueSlots() const noexcept { return valueSlots_; }
	const std::vector<uint8_t>& GetGenerations() const noexcept { return generations_; }
	const std::vector<uint8_t>& GetSchemaSlots() const noexcept { return schemaSlots_; }

	size_t ActiveInstanceCount() const
	{
		assert(valueSlots_.size() == generations_.size());
		assert(valueSlots_.size() == schemaSlots_.size());
		assert(freeList_.size() <= valueSlots_.size());

		return valueSlots_.size() - freeList_.size();
	}
	size_t TotalInstanceCount() const
	{
		assert(valueSlots_.size() == generations_.size());
		assert(valueSlots_.size() == schemaSlots_.size());

		return valueSlots_.size();
	}

	bool ValidInstance(ComponentSchemaInstanceID instanceId) const
	{
		const auto [idx, gen] = DecomposeComponentSchemaInstanceID(instanceId);

		return static_cast<size_t>(idx) < TotalInstanceCount() && 
			   generations_[idx] == gen;
	}

	ComponentSchemaInstanceID NewInstance(ComponentSchemaID schemaId)
	{
		if (!freeList_.empty())
		{
			const auto freeIndex = static_cast<size_t>(freeList_.back());
			assert(freeIndex < TotalInstanceCount());

			if (generations_[freeIndex] >= std::numeric_limits<uint32_t>::max())
			{
				return Null<ComponentSchemaInstanceID>();
			}

			schemaSlots_[freeIndex] = schemaId;
			//valueSlots_[freeIndex] = valSlot;

			freeList_.pop_back();

			return ComposeComponentSchemaInstanceID(freeIndex,
													++generations_[freeIndex]);
		}

		const auto newIndex = static_cast<uint32_t>(TotalInstanceCount());
		valueSlots_.emplace_back(Null<uint32_t>());
		schemaSlots_.emplace_back(schemaId);
		generations_.emplace_back(0);

		return ComposeComponentSchemaInstanceID(newIndex, 0);
	}

	bool EraseInstance(ComponentSchemaInstanceID instanceId)
	{
		const auto [idx, gen] = DecomposeComponentSchemaInstanceID(instanceId);

		if (static_cast<size_t>(idx) >= TotalInstanceCount() ||
			generations_[idx] != gen)
		{
			return false;
		}

		++generations_[idx];
		freeList_.emplace_back(idx);

		return true;
	}

	bool SetValueSlot(ComponentSchemaInstanceID instanceId, size_t valueSlotIndex)
	{
		const auto [idx, gen] = DecomposeComponentSchemaInstanceID(instanceId);

		if (static_cast<size_t>(idx) >= TotalInstanceCount() ||
			generations_[idx] != gen)
		{
			return false;
		}

		valueSlots_[static_cast<size_t>(idx)] = valueSlotIndex;

		return true;
	}

	size_t GetSchemaID(ComponentSchemaInstanceID instanceId) const
	{
		return GetVectorContents<size_t, &Self::schemaSlots_>(instanceId);
	}

	size_t GetValueSlot(ComponentSchemaInstanceID instanceId) const
	{
		return GetVectorContents<size_t, &Self::valueSlots_>(instanceId);
	}

	void Clear()
	{
		freeList_.clear();
		valueSlots_.clear();
		schemaSlots_.clear();
		generations_.clear();
	}

	void Reset()
	{
		std::vector<uint32_t>{}.swap(freeList_);
		std::vector<uint32_t>{}.swap(valueSlots_);
		std::vector<uint8_t>{}.swap(schemaSlots_);
		std::vector<uint8_t>{}.swap(generations_);
	}
};

struct ComponentSchemaInstanceMapping
{
	struct SchemaIndexPair
	{
		ComponentSchemaID schemaId = Null<ComponentSchemaID>();
		uint32_t valueIndex = Null<uint32_t>();

		constexpr bool operator!() const noexcept 
		{ 
			return schemaId == Null<ComponentSchemaID>() || 
			valueIndex == Null<uint32_t>(); 
		}

		constexpr bool operator==(const SchemaIndexPair&) const noexcept = default;
	};

	std::vector<SchemaIndexPair> keyWithInstanceToGetIndex; // sparse
	std::vector<std::vector<ComponentSchemaInstanceID>> keyWithIndexToGetInstance; // dense per schema

	void Reset()
	{
		std::vector<SchemaIndexPair>{}.swap(keyWithInstanceToGetIndex);
		std::vector<std::vector<ComponentSchemaInstanceID>>{}.swap(keyWithIndexToGetInstance);
	}

	void Clear()
	{
		keyWithInstanceToGetIndex.clear();
		keyWithIndexToGetInstance.clear();
	}

	ComponentSchemaInstanceID NewInstance(ComponentSchemaID schemaId)
	{
		if (static_cast<size_t>(schemaId) >= keyWithIndexToGetInstance.size())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		auto& instancesForSchema = keyWithIndexToGetInstance[static_cast<size_t>(schemaId)];

		const auto newInstId = static_cast<ComponentSchemaInstanceID>(keyWithInstanceToGetIndex.size());
		const auto newValIdx = static_cast<uint32_t>(instancesForSchema.size());

		keyWithInstanceToGetIndex.emplace_back(SchemaIndexPair{schemaId, newValIdx});
		instancesForSchema.emplace_back(newInstId);

		return newInstId;
	}

	bool EraseInstance(ComponentSchemaInstanceID instanceId)
	{
		if (static_cast<size_t>(instanceId) >= keyWithInstanceToGetIndex.size())
		{
			return false;
		}

		const auto [schemaId, valueIndex] = keyWithInstanceToGetIndex[static_cast<size_t>(instanceId)];
		if (schemaId >= keyWithIndexToGetInstance.size())
		{
			return false;
		}

		auto& instancesForSchema = keyWithIndexToGetInstance[static_cast<size_t>(schemaId)];
		if (valueIndex >= instancesForSchema.size() || instancesForSchema[valueIndex] != instanceId)
		{
			return false;
		}

		const auto backIndex = instancesForSchema.size() - 1;

		if (valueIndex != backIndex)
		{
			const auto backInstance = instancesForSchema[backIndex];

			assert(keyWithInstanceToGetIndex[static_cast<size_t>(backInstance)].schemaId == schemaId);
			keyWithInstanceToGetIndex[static_cast<size_t>(backInstance)].valueIndex = valueIndex;		
			instancesForSchema[valueIndex] = backInstance;
		}

		instancesForSchema.pop_back();
		keyWithInstanceToGetIndex[static_cast<size_t>(instanceId)] = {};

		return true;
	}

	bool IsInstanceValid(ComponentSchemaInstanceID instanceId) const
	{
		if (static_cast<size_t>(instanceId) >= keyWithInstanceToGetIndex.size())
		{
			return false;
		}
 
		const auto [schemaId, valueIndex] = keyWithInstanceToGetIndex[static_cast<size_t>(instanceId)];
		if (schemaId >= keyWithIndexToGetInstance.size())
		{
			return false;
		}

		const auto& instancesForSchema = keyWithIndexToGetInstance[static_cast<size_t>(schemaId)];

		return valueIndex < instancesForSchema.size() &&
			   instancesForSchema[valueIndex] == instanceId;
	}

	ComponentSchemaID GetSchemaID(ComponentSchemaInstanceID instanceId) const
	{
		if (static_cast<size_t>(instanceId) >= keyWithInstanceToGetIndex.size())
		{
			return Null<ComponentSchemaID>();
		}

		return keyWithInstanceToGetIndex[static_cast<size_t>(instanceId)].schemaId;
	}

	SchemaIndexPair GetSchemaIndexPair(ComponentSchemaInstanceID instanceId) const
	{
		if (static_cast<size_t>(instanceId) >= keyWithInstanceToGetIndex.size())
		{
			return {};
		}

		const auto schemaIdxPair = keyWithInstanceToGetIndex[static_cast<size_t>(instanceId)];
		if (schemaIdxPair.schemaId >= keyWithIndexToGetInstance.size())
		{
			return {};
		}

		const auto& instancesForSchema = keyWithIndexToGetInstance[static_cast<size_t>(schemaIdxPair.schemaId)];
		if (schemaIdxPair.valueIndex >= instancesForSchema.size() || 
			instancesForSchema[schemaIdxPair.valueIndex] != instanceId)
		{
			return {};
		}

		return schemaIdxPair;
	}
};

class ComponentSchemaFieldValueStorage2
{
public:
	using InlineStorageType = InlineStorage<24>;

	template <typename T>
	using ValueSlots = std::vector<T>;

	template <typename T>
	using FieldsColumn = std::vector<ValueSlots<T>>;

	using StorageTuple = std::tuple<
		FieldsColumn<int64_t>,
		FieldsColumn<BoolProxy>,
		FieldsColumn<std::string>,
		FieldsColumn<double>,
		FieldsColumn<InlineStorageType>
	>;

	using DefaultsTuple = std::tuple<
		std::vector<int64_t>,
		std::vector<BoolProxy>,
		std::vector<std::string>,
		std::vector<double>,
		std::vector<InlineStorageType>
	>;

	template <typename T>
	struct Traits
	{
		using HeldType = std::conditional_t<std::same_as<T, bool>, BoolProxy, T>;
		using IndexingType = std::conditional_t<IsSimpleType(), HeldType, InlineStorageType>;

		static consteval bool HeldTypeInValues()
		{
			return type_in_tuple_v<HeldType, StorageTuple>;
		}

		static consteval bool ActualTypeInValues()
		{
			return type_in_tuple_v<T, StorageTuple>;
		}

		static consteval bool IsSimpleType()
		{
			return std::same_as<HeldType, int64_t> || std::same_as<HeldType, BoolProxy> ||
				   std::same_as<HeldType, std::string> || std::same_as<HeldType, double>;
		}

		static consteval bool IndexingTypeInValues()
		{
			return type_in_tuple_v<IndexingType, StorageTuple>;
		}
	};

private:
	StorageTuple values_;
	mutable DefaultsTuple defaults_;

	template <typename T> requires (Traits<T>::ActualTypeInValues())
	FieldsColumn<T>& GetFieldsColumn()
	{
		return std::get<FieldsColumn<T>>(values_);
	}
	template <typename T> requires (Traits<T>::ActualTypeInValues())
	FieldsColumn<T>& GetFieldsColumn() const
	{
		return std::get<FieldsColumn<T>>(values_);
	}
	template <typename T> requires (Traits<T>::ActualTypeInValues())
	std::vector<T>& GetDefaultFields()
	{
		return std::get<std::vector<T>>(defaults_);
	}
	template <typename T> requires (Traits<T>::ActualTypeInValues())
	std::vector<T>& GetDefaultFields() const
	{
		return std::get<std::vector<T>>(defaults_);
	}

	template <size_t I> requires (I < std::tuple_size_v<StorageTuple>)
	static void AddSlotAndAssignDefaultValues(StorageTuple& values, 
											  const DefaultsTuple& defaults,
											  size_t& slotIdxOut)
	{
		auto& fieldsCol = std::get<I>(values);
		auto& defaultsRow = std::get<I>(defaults);
		assert(fieldsCol.size() == defaultsRow.size());

		for (size_t i = 0; i < fieldsCol.size(); ++i)
		{
			auto& fieldRow = fieldsCol[i];
			slotIdxOut = fiewRow.size();
			fieldRow.emplace_back(defaultsRow[i]);
		}
	}

	template <size_t I> requires (I < std::tuple_size_v<StorageTuple>)
	static void AssignDefaultValues(StorageTuple& values, const DefaultsTuple& defaults,
									size_t slotIdx)
	{
		auto& fieldsCol = std::get<I>(values);
		auto& defaultsRow = std::get<I>(defaults);
		assert(fieldsCol.size() == defaultsRow.size());

		for (size_t i = 0; i < fieldsCol.size(); ++i)
		{
			auto& fieldRow = fieldsCol[i];
			assert(slotIdx < fieldRow.size());

			fieldRow[slotIdx] = defaultsRow[i];
		}
	}

	void SwapAndPop(size_t slotIndex)
	{
		static constexpr auto impl = [](auto& fieldsCol, size_t slotIdx) {
			for (auto& slotRow : fieldsCol)
			{
				assert(slotIdx < slotRow.size());

				const auto backIdx = slotRow.size() - 1;
				if (slotIdx != backIdx)
				{
					std::swap(slotRow[slotIdx], slotRow[backIdx]);
				}

				slotRow.pop_back();
			}
		};

		std::apply([slotIndex](auto&&...cols) {
			((impl(cols, slotIndex)), ...);
		}, values_);
	}

public:
	size_t NewValueSlot()
	{
		static constexpr auto impl = []<size_t... Is>(
			StorageTuple& values, const DefaultsTuple& defaults, 
			size_t& slotOut, std::index_sequence<Is...>) {
				((AddSlotAndAssignDefaultValues<Is>(values, defaults, slotOut)), ...);
		};
		
		size_t slotIndex = Null<size_t>();
		impl(values_, defaults_, slotIndex, 
			 std::make_index_sequence<std::tuple_size_v<StorageTuple>>{});

		assert(slotIndex != Null<size_t>());

		return slotIndex;
	}

	void OverwriteValueSlot(size_t slotIndex)
	{
		static constexpr auto impl = []<size_t... Is>(
			StorageTuple& values, const DefaultsTuple& defaults,
			size_t slotIdx, std::index_sequence<Is...>) {
				((AssignDefaultValues<Is>(values, defaults, slotIdx)), ...);
		};
		
		impl(values_, defaults_, slotIndex,
			std::make_index_sequence<std::tuple_size_v<StorageTuple>>{});
	}

	void EraseValueSlot(size_t slotIndex)
	{
		SwapAndPop(slotIndex);
	}

	template <typename T>
	bool SetValue(size_t rowIndex, size_t slotIndex, T&& val)
	{
		using TrueType = std::remove_cvref_t<T>;
		using IndexingType = typename Traits<TrueType>::IndexingType;

		auto& fieldsCol = GetFieldsColumn<IndexingType>();
		if (rowIndex >= fieldsCol.size())
		{
			return false;
		}

		auto& valueSlotRow = fieldsCol[rowIndex];
		if (slotIndex >= valueSlotRow.size())
		{
			return false;
		}

		auto& valueSlot = valueSlotsRow[slotIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			if (!valueSlot)
			{
				valueSlot.template Emplace<TrueType>(std::forward<T>(val));
			}
			else
			{
				valueSlot.template Get<TrueType>() = std::forward<T>(val);
			}
		}
		else
		{
			valueSlot = std::forward<T>(val);
		}

		return true;
	}

	template <typename T>
	bool SetDefaultValue(size_t rowIndex, T&& val)
	{
		using TrueType = std::remove_cvref_t<T>;
		using IndexingType = typename Traits<TrueType>::IndexingType;

		auto& defaultsRow = GetDefaultFields<IndexingType>();
		if (rowIndex >= defaultsRow.size())
		{
			return false;
		}

		auto& defaultVal = defaultsRow[rowIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			if (!defaultVal)
			{
				defaultVal.template Emplace<TrueType>(std::forward<T>(val));
			}
			else
			{
				defaultVal.template Get<TrueType>() = std::forward<T>(val);
			}
		}
		else
		{
			defaultVal = std::forward<T>(val);
		}

		return true;
	}

	template <typename T> requires (Traits<T>::IndexingTypeInValues())
	T* GetValue(size_t rowIndex, size_t slotIndex)
	{
		using TrueType = std::remove_cvref_t<T>;
		using IndexingType = typename Traits<T>::IndexingType;

		auto& fieldsCol = GetFieldsColumn<IndexingType>();
		if (rowIndex >= fieldsCol.size())
		{
			return nullptr;
		}

		auto& valueSlotRow = fieldsCol[rowIndex];
		if (slotIndex >= valueSlotRow.size())
		{
			return nullptr;
		}

		auto& valueSlot = valueSlotsRow[slotIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			if (!valueSlot)
			{
				valueSlot.template Emplace<TrueType>();
			}

			return std::addressof(valueSlot.template Get<TrueType>());
		}
		else if constexpr (std::same_as<IndexingType, BoolProxy>)
		{
			return std::addressof(valueSlot.value);
		}
		else
		{
			return std::addressof(valueSlot);
		}
	}

	template <typename T> requires (Traits<T>::IndexingTypeInValues())
	const T* GetValue(size_t fieldIndex, size_t valueIndex) const
	{
		using TrueType = std::remove_cvref_t<T>;
		using IndexingType = typename Traits<T>::IndexingType;

		auto& fieldsCol = GetFieldsColumn<IndexingType>();
		if (fieldIndex >= fieldsCol.size())
		{
			return nullptr;
		}

		auto& valueSlotRow = fieldsCol[fieldIndex];
		if (valueIndex >= valueSlotRow.size())
		{
			return nullptr;
		}

		auto& valueSlot = valueSlotsRow[valueIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			if (!valueSlot)
			{
				valueSlot.template Emplace<TrueType>();
			}

			return std::addressof(valueSlot.template Get<TrueType>());
		}
		else if constexpr (std::same_as<IndexingType, BoolProxy>)
		{
			return std::addressof(valueSlot.value);
		}
		else
		{
			return std::addressof(valueSlot);
		}
	}

	void Clear()
	{
		static constexpr auto clearCol = [](auto& col) {
			for (auto& row : col) { row.clear(); }
		};

		std::apply([](auto&...cols) {
			((clearCol(cols)), ...);
		}, values_);
	}

	void Reset()
	{
		static constexpr auto resetCol = [](auto& col) {
			std::remove_cvref_t<decltype(col)>{}.swap(col);
		};

		std::apply([](auto&...cols) {
			((resetCol(cols)), ...);
		}, values_);
	}

	void ReserveValueSlots(size_t count)
	{
		static constexpr auto reserve = [](auto& col, size_t cnt) {
			for (auto& row : col) { row.reserve(cnt); }
		};

		std::apply([count](auto&...cols) {
			((reserve(cols, count)), ...);
		}, values_);
	}
};


class ComponentSchemaInstanceView;

class ComponentSchemaManager
{
public:
	ComponentSchemaInstanceID NewInstance(ComponentSchemaID schemaId)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaInfo_.SchemaCount())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		assert(schemaIndex < perSchemaStorage_.size());
		auto& storage = perSchemaStorage_[schemaIndex];

		const auto newInstanceId = instances_.NewInstance(schemaId);
		if (newInstanceId == Null<ComponentSchemaInstanceID>())
		{
			return newInstanceId;
		}

		if (GetComponentSchemaInstanceGeneration(newInstanceId) > 0)
		{
			storage.OverwriteValueSlot(instances_.GetValueSlot(newInstanceId));
		}
		else
		{
			const auto newValSlot = storage.NewValueSlot();
			instances_.SetValueSlot(newInstanceId, newValSlot);
		}

		return newInstanceId;
	}

	ComponentSchemaID NewSchema(std::string_view schemaName)
	{
		const auto schemaId = schemaInfo_.NewSchema(schemaName);

		assert(static_cast<size_t>(schemaId) == perSchemaStorage_.size());
		perSchemaStorage_.emplace_back();
	}

private:
	std::vector<ComponentSchemaFieldValueStorage2> perSchemaStorage_;
	ComponentSchemaInfo2 schemaInfo_;
	ComponentSchemaInstanceOrganizer instances_;
};

class ComponentSchemaFieldValueStorage
{
public:
	struct PerSchemaStorage
	{
		template <typename T>
		using FieldRow = std::vector<T>;

		template <typename T>
		using FieldTypeColumn = std::vector<FieldRow<T>>;

		using Values = std::tuple<
			FieldTypeColumn<int64_t>,
			FieldTypeColumn<BoolProxy>,
			FieldTypeColumn<std::string>,
			FieldTypeColumn<double>,
			FieldTypeColumn<InlineStorage<32>>
		>;

		using Defaults = std::tuple<
			FieldRow<int64_t>,
			FieldRow<BoolProxy>,
			FieldRow<std::string>,
			FieldRow<double>,
			FieldRow<InlineStorage<32>>
		>;

		template <typename T>
		struct Traits
		{
			using HeldType = std::conditional_t<std::same_as<T, bool>, BoolProxy, T>;

			static consteval bool HeldTypeInValues()
			{
				return type_in_tuple_v<HeldType, Values>;
			}

			static consteval bool ActualTypeInValues()
			{
				return type_in_tuple_v<T, Values>;
			}

			static consteval bool IsSimpleType()
			{
				return std::same_as<HeldType, int64_t> || std::same_as<HeldType, BoolProxy> ||
					  std::same_as<HeldType, std::string> || std::same_as<HeldType, double>;
			}

			using IndexingType = std::conditional_t<IsSimpleType(), HeldType, InlineStorage<32>>;
		};

		static constexpr size_t kValueTypeCount = std::tuple_size_v<Values>;

		template <SomeComponentSchemaFieldHeldType T>
		FieldTypeColumn<T>& GetFieldTypeColumn()
		{
			return std::get<FieldTypeColumn<T>>(values);
		}
		template <SomeComponentSchemaFieldHeldType T>
		const FieldTypeColumn<T>& GetFieldTypeColumn() const
		{
			return std::get<FieldTypeColumn<T>>(values);
		}
		template <size_t I> requires (I < kValueTypeCount)
		const FieldTypeColumn<std::tuple_element_t<I, Values>>& GetFieldTypeColumn() const
		{
			return std::get<FieldTypeColumn<std::tuple_element_t<I, Values>>>(values);
		}

		template <SomeComponentSchemaFieldHeldType T>
		FieldRow<T>& GetDefaultValuesRow()
		{
			return std::get<FieldRow<T>>(defaults);
		}

		template <typename T> requires (Traits<T>::HeldTypeInValues())
		consteval size_t FieldTypeIndex() 
		{ 
			return index_of_v<FieldTypeColumn<typename Traits<T>::HeldType>, Values>;
		}

		template <size_t I> requires (I < std::tuple_size_v<Values>)
		static void AddAndAssignDefaultValuesToColumnRows(Values& values, const Defaults& defaults)
		{
			auto& column = std::get<I>(values);
			auto& defaultColumn = std::get<I>(defaults);

			for (size_t i = 0; i < column.size(); ++i)
			{
				auto& fieldRow = column[i];
				fieldRow.emplace_back(defaultColumn[i]);
			}
		}

		void AddInstance(size_t valIndex)
		{
			[] <size_t... Is>(Values& vals, const Defaults& defs, std::index_sequence<Is...>)
			{
				((AddAndAssignDefaultValuesToColumnRows<Is>(vals, defs)), ...);
			}(values, defaults, std::make_index_sequence<std::tuple_size_v<Values>>{});
		}

		template <typename T> 
		bool SetValue(const SchemaFieldAccessKey& key, 
					  const std::vector<uint32_t>& inlineStorageTypes, T&& val)
		{
			using TrueType = std::remove_cvref_t<T>;
			using IndexingType = typename Traits<TrueType>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();
			if (key.columnIndex >= fieldTypeCol.size())
			{
				return false;
			}

			auto& fieldRow = fieldTypeCol[key.columnIndex];
			if (key.valueIndex >= fieldRow.size())
			{
				return false;
			}
			
			auto& fieldValue = fieldRow[key.valueIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(inlineStorageTypes.size() == fieldTypeCol.size());

				if (inlineStorageTypes[key.fieldIndex] != TypeInfo<TrueType>::hash32)
				{
					return false;
				}

				if (!fieldValue)
				{
					fieldValue.template Emplace<TrueType>(std::forward<T>(val));
				}
				else
				{
					fieldValue.template Get<TrueType>() = std::forward<T>(val);
				}

				return true;
			}
			else
			{
				fieldValue = std::forward<T>(val);

				return true;
			}
		}

		template <typename T>
		bool SetDefaultValue(const SchemaFieldAccessKey& key,
							 const std::vector<uint32_t>& fieldTypes, T&& val)
		{
			using TrueType = std::remove_cvref_t<T>;
			using IndexingType = typename Traits<TrueType>::IndexingType;
			
			auto& defaultRow = GetDefaultValuesRow<IndexingType>();
			if (key.columnIndex >= defaultRow.size())
			{
				return false;
			}

			auto& defaultValue = defaultRow[key.columnIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(fieldTypes.size() == defaultRow.size());

				if (fieldTypes[key.fieldIndex] != TypeInfo<TrueType>::hash32)
				{
					return false;
				}

				if (!defaultValue)
				{
					defaultValue.template Emplace<TrueType>(std::forward<T>(val));
				}
				else
				{
					defaultValue.template Get<TrueType>() = std::forward<T>(val);
				}

				return true;
			}
			else
			{
				defaultValue = std::forward<T>(val);

				return true;
			}
		}

		void SwapAndPopValues(size_t valIndex)
		{
			static constexpr auto swapInst = [](auto& typeCol, size_t idx) {
				for (auto& row : typeCol)
				{
					const auto backIdx = row.size() - 1;
					assert(backIdx >= idx);

					if (backIdx != idx)
					{
						std::swap(row[idx], row[backIdx]);
					}
					row.pop_back();
				}
			};

			std::apply([valIndex](auto&...cols) {
				((swapInst(cols, valIndex)), ...);
			}, values);
		}

		template <typename T>
		T* GetValue(const SchemaFieldAccessKey& key,
					const std::vector<uint32_t>& fieldTypes)
		{
			using IndexingType = typename Traits<T>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();

			if (key.columnIndex >= fieldTypeCol.size())
			{
				return nullptr;
			}
			auto& fieldRow = fieldTypeCol[columnIndex];

			assert(key.valueIndex < fieldRow.size());
			auto& fieldValue = fieldRow[key.valueIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(key.fieldIndex < fieldTypes.size());

				if (TypeInfo<T>::hash32 != fieldTypes[key.fieldIndex])
				{
					return nullptr;
				}
				if (!fieldValue)
				{
					fieldValue.template Emplace<T>();
				}

				return std::addressof(fieldValue.template Get<T>());
			}
			else if constexpr (std::same_as<T, bool>)
			{
				return std::addressof(fieldValue.value);
			}
			else
			{
				return std::addressof(fieldValue);
			}
		}

		template <typename T>
		const T* GetValue(const SchemaFieldAccessKey& key,
						  const std::vector<uint32_t>& fieldTypes) const
		{
			using IndexingType = typename Traits<T>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();

			assert(key.columnIndex < fieldTypeCol.size());
			auto& fieldRow = fieldTypeCol[key.columnIndex];

			assert(key.valueIndex < fieldRow.size());
			auto& fieldValue = fieldRow[key.valueIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(key.fieldIndex < fieldTypes.size());

				if (TypeInfo<T>::hash32 != fieldTypes[key.fieldIndex])
				{
					return nullptr;
				}
				if (!fieldValue)
				{
					fieldValue.template Emplace<T>();
				}

				return std::addressof(fieldValue.template Get<T>());
			}
			else if constexpr (std::same_as<T, bool>)
			{
				return std::addressof(fieldValue.value);
			}
			else
			{
				return std::addressof(fieldValue);
			}
		}

		template <typename Fn> 
		bool ReadValue(const SchemaFieldAccessKey& key,
					   const std::vector<uint32_t>& fieldTypes, Fn&& fn) const
		{
			using TrueType = std::remove_cvref_t<typename func_traits<Fn>::template arg_at<0>>;
			using IndexingType = typename Traits<TrueType>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();

			if (key.columnIndex >= fieldTypeCol.size())
			{
				return false;
			}
			auto& fieldRow = fieldTypeCol[key.columnIndex];

			if (key.valueIndex >= fieldRow.size())
			{
				return false;
			}
			auto& fieldValue = fieldRow[key.valueIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(key.fieldIndex < fieldTypes.size());

				if (TypeInfo<TrueType>::hash32 != fieldTypes[key.fieldIndex] ||
					!fieldValue)
				{
					return false;
				}	

				return std::invoke(fn, fieldValue.template Get<TrueType>());
			}
			else if constexpr (std::same_as<TrueType, bool>)
			{
				return std::invoke(fn, fieldValue.value);
			}
			else
			{
				return std::invoke(fn, fieldValue);
			}
		}

		void Clear()
		{
			static constexpr auto clearRows = [](auto& col) {
				for (auto& row : col)
				{
					row.clear();
				}
			};

			std::apply([](auto&...cols) {
				((clearRows(cols)), ...);
			}, values);
		}

		void ReserveInstances(size_t count)
		{
			static constexpr auto reserveRows = [](auto& col, size_t n) {
				for (auto& row : col)
				{
					row.reserve(n);
				}
			};

			std::apply([count](auto&...cols) {
				((reserveRows(cols, count)), ...);
			}, values);
		}

		void Reset()
		{
			static constexpr auto resetCol = [](auto& col) {
				std::remove_cvref_t<decltype(col)>{}.swap(col);
			};

			std::apply([](auto&...cols) {
				((resetCol(cols)), ...);
			}, values);
		}

		Values values;
		Defaults defaults;
	};

	template <typename...Ts>
	struct DispatchTablesImpl
	{
		template <typename T> requires NoCvRef<T>
		static size_t InitStorageVector(PerSchemaStorage& perSchemaStorage)
		{
			using IndexingType = typename PerSchemaStorage::Traits<T>::IndexingType;

			auto& typeCol = perSchemaStorage.GetFieldTypeColumn<IndexingType>();
			typeCol.emplace_back();

			return typeCol.size() - 1;
		}

		using InitStorageVectorSig = size_t(*)(PerSchemaStorage&);
		static constexpr InitStorageVectorSig kInitStorageVectorTable[] = { &InitStorageVector<Ts>... };
	};

	using DispatchTables = DispatchTablesImpl<int64_t, bool, std::string, double, InlineStorage<32>>;
	using Storage = std::vector<PerSchemaStorage>;

	SchemaFieldAccessKey MakeFieldAccessKey(ComponentSchemaInstanceID instanceId, size_t fieldIndex) const
	{
		const auto schemaIndexPair = instanceMapping_.GetSchemaIndexPair(instanceId);
		if (!schemaIndexPair)
		{
			return {};
		}

		const auto colIndex = 
			schemaInfo_.GetFieldColumnIndex(schemaIndexPair.schemaId, fieldIndex);
		if (colIndex == Null<size_t>())
		{
			return {};
		}

		return { 
			.fieldIndex = static_cast<uint32_t>(fieldIndex),
			.columnIndex = static_cast<uint32_t>(colIndex),
			.valueIndex = static_cast<uint32_t>(schemaIndexPair.valueIndex)
		};
	}

	ComponentSchemaID NewSchema(std::string_view schemaName)
	{
		const auto schemaId = schemaInfo_.AddSchema(schemaName);
		const auto schemaIdx = static_cast<size_t>(schemaId);

		assert(schemaIdx == storage_.size());
		assert(schemaIdx == instanceMapping_.keyWithIndexToGetInstance.size());

		storage_.emplace_back();
		instanceMapping_.keyWithIndexToGetInstance.emplace_back();

		return schemaId;
	}

	size_t AddField(ComponentSchemaID schemaId, std::string_view fieldName,
					uint32_t fieldType)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaInfo_.SchemaCount())
		{
			return Null<size_t>();
		}

		const auto valTypeIndex = GetFieldValueTypeIndex(fieldType);
		if (valTypeIndex >= std::tuple_size_v<PerSchemaStorage::Values>)
		{
			return Null<size_t>();
		}

		const auto colIndex = DispatchTables::kInitStorageVectorTable[valTypeIndex](
			storage_[static_cast<size_t>(schemaId)]
		);

		const auto fieldIdx = schemaInfo_.AddField(schemaId, fieldName, fieldType,
												   colIndex);
		assert(fieldIdx != Null<size_t>());

		return fieldIdx;
	}

	ComponentSchemaInstanceID NewSchemaInstance(ComponentSchemaID schemaId)
	{
		const auto instanceId = instanceMapping_.NewInstance(schemaId);
		if (instanceId == Null<ComponentSchemaInstanceID>())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		storage_[static_cast<size_t>(schemaId)].AddInstance(
			instanceMapping_.GetSchemaIndexPair(instanceId).valueIndex);

		return instanceId;
	}

	template <typename T> requires NoCvRef<T>
	T* GetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex)
	{
		const auto schemaId = instanceMapping_.GetSchemaID(instanceId);
		if (schemaId >= schemaInfo_.SchemaCount())
		{
			return nullptr;
		}

		const auto key = MakeFieldAccessKey(instanceId, fieldIndex);
		if (!key)
		{
			return nullptr;
		}

		const auto& fieldTypes = 
			schemaInfo_.fieldTypes[static_cast<size_t>(schemaId)];

		return storage_[schemaId].GetValue<T>(key, fieldTypes);
	}

	template <typename T> requires NoCvRef<T>
	const T* GetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex) const
	{
		const auto schemaId = instanceMapping_.GetSchemaID(instanceId);
		if (schemaId >= schemaInfo_.SchemaCount())
		{
			return nullptr;
		}

		const auto key = MakeFieldAccessKey(instanceId, fieldIndex);
		if (!key)
		{
			return nullptr;
		}

		const auto& fieldTypes =
			schemaInfo_.fieldTypes[static_cast<size_t>(schemaId)];

		return storage_[schemaId].GetValue<T>(key, fieldTypes);
	}

	template <typename T>
	bool SetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex, T&& value)
	{
		const auto schemaId = instanceMapping_.GetSchemaID(instanceId);
		if (schemaId >= schemaInfo_.SchemaCount())
		{
			return nullptr;
		}

		const auto key = MakeFieldAccessKey(instanceId, fieldIndex);
		if (!key)
		{
			return nullptr;
		}

		const auto& fieldTypes =
			schemaInfo_.fieldTypes[static_cast<size_t>(schemaId)];
		
		return storage_[static_cast<size_t>(schemaId)].SetValue(
			key, fieldTypes, std::forward<T>(value));
	}

	template <typename Fn>
	bool ReadValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex, Fn&& fn) const
	{
		const auto schemaId = instanceMapping_.GetSchemaID(instanceId);
		if (schemaId >= schemaInfo_.SchemaCount())
		{
			return nullptr;
		}

		const auto key = MakeFieldAccessKey(instanceId, fieldIndex);
		if (!key)
		{
			return nullptr;
		}

		const auto& fieldTypes =
			schemaInfo_.fieldTypes[static_cast<size_t>(schemaId)];

		return storage_[static_cast<size_t>(schemaId)].ReadValue(
			key, fieldTypes, std::forward<Fn>(fn));
	}

	void Reset()
	{
		Storage{}.swap(storage_);
		schemaInfo_.Reset();
		instanceMapping_.Reset();
	}

	void ReserveSchemas(size_t count)
	{
		storage_.reserve(count);
		schemaInfo_.ReserveSchemas(count);
		instanceMapping_.keyWithIndexToGetInstance.reserve(count);
	}

	bool ReserveInstances(ComponentSchemaID schemaId, size_t count)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= storage_.size())
		{
			return false;
		}

		storage_[schemaIndex].ReserveInstances(count);
		instanceMapping_.keyWithIndexToGetInstance[schemaIndex].reserve(count);
		instanceMapping_.keyWithInstanceToGetIndex.reserve(
			instanceMapping_.keyWithInstanceToGetIndex.size() + count);

		return true;
	}

	size_t SchemaCount() const
	{
		const auto sz = storage_.size();
		assert(sz == schemaInfo_.SchemaCount());
		assert(sz == instanceMapping_.keyWithIndexToGetInstance.size());

		return sz;
	}

	size_t GetFieldIndex(ComponentSchemaID schemaId, std::string_view fieldName) const
	{
		return schemaInfo_.GetFieldIndex(schemaId, fieldName);
	}

	size_t GetFieldCount(ComponentSchemaID schemaId)
	{
		return schemaInfo_.GetFieldCount(schemaId);
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, size_t fieldIndex) const
	{
		return schemaInfo_.GetFieldType(schemaId, fieldIndex);
	}

	uint32_t GetFieldTypeForInstance(ComponentSchemaInstanceID instanceId, size_t fieldIndex) const
	{
		const auto schemaId = GetSchemaIDForInstance(instanceId);
		if (schemaId == Null<ComponentSchemaID>())
		{
			return kInvalidLuaTypeId;
		}

		return GetFieldType(schemaId, fieldIndex);
	}

	ComponentSchemaID GetSchemaIDForInstance(ComponentSchemaInstanceID instanceId) const
	{
		const auto schemaIndexPair = instanceMapping_.GetSchemaIndexPair(instanceId);
		if (!schemaIndexPair)
		{
			return Null<ComponentSchemaID>();
		}
		return schemaIndexPair.schemaId;
	}

	ComponentSchemaInstanceView MakeInstanceView(ComponentSchemaInstanceID instanceId);

private:
	Storage storage_;
	ComponentSchemaInfo schemaInfo_;
	ComponentSchemaInstanceMapping instanceMapping_;
};

namespace detail {

template <typename T> 
struct convert_field_set_value_type { using type = Void; };

template <typename T> requires (NoCvRef<T> && (std::same_as<T, std::string> ||
											   std::same_as<T, const char*> ||
											   std::same_as<T, std::string_view>))
struct convert_field_set_value_type<T> { using type = std::string; };

template <typename T> requires (NoCvRef<T> && std::is_floating_point_v<T>)
struct convert_field_set_value_type<T> { using type = double; };

template <typename T> requires (NoCvRef<T>&& Int64Representable<T>)
struct convert_field_set_value_type<T> { using type = int64_t; };	

template <typename T> requires (NoCvRef<T> && 
	(std::same_as<T, bool> || std::is_enum_v<T> ||
	(std::is_class_v<T> && (!std::is_same_v<T, std::string> && 
							!std::is_same_v<T, std::string_view>))))
struct convert_field_set_value_type<T> { using type = T; };

template <typename T> 
using convert_field_set_value_type_t = typename convert_field_set_value_type<T>::type;

template <typename T>
concept SomeComponentSchemaSetValueType = 
	!std::same_as<convert_field_set_value_type_t<T>, Void>;

template <typename T>
concept SomeComponentSchemaGetValueType = NoCvRef<T> && (
	std::same_as<T, int64_t> || std::same_as<T, bool> ||
	std::same_as<T, std::string> || std::same_as<T, double> ||
	std::is_class_v<T> || std::is_enum_v<T>
);

template <typename Fn>
concept SomeComponentSchemaReadValueFn = [] {
	if constexpr (HasFuncTraits<Fn>)
	{
		if constexpr (func_traits<Fn>::argCount == 1)
		{
			using ArgType = std::remove_cvref_t<typename func_traits<Fn>::template arg_at<0>>;

			return is_const_reference_v<ArgType> && SomeComponentSchemaGetValueType<ArgType> &&
				   std::same_as<typename func_traits<Fn>::return_type, bool>;
		}
		else
		{
			return false;
		}
	}
	else
	{
		return false;
	}
}();

} // detail

class ComponentSchemaInstanceView
{
public:
	ComponentSchemaInstanceView() = default;

	template <detail::SomeComponentSchemaGetValueType T>
	T* GetField(size_t fieldIndex) const
	{
		return (storage_)
			? storage_->GetValue<T>(instanceId_, fieldIndex)
			: nullptr;
	}

	template <detail::SomeComponentSchemaGetValueType T>
	const T* GetField(size_t fieldIndex) const
	{
		if (!storage_)
		{
			return nullptr;
		}

		const auto& cStorage = *storage_;
		return cStorage.GetValue<T>(instanceId_, fieldIndex);
	}

	template <detail::SomeComponentSchemaSetValueType T>
	bool SetField(size_t fieldIndex, T&& value)
	{
		using TrueType = std::remove_cvref_t<T>;
		using ConvertedType = detail::convert_field_set_value_type_t<T>;

		if constexpr (std::same_as<TrueType, ConvertedType>)
		{
			return storage_ && storage_->SetValue(
				instanceId_, fieldIndex, std::forward<T>(value));
		}
		else
		{
			return storage_ && storage_->SetValue(
				instanceId_, fieldIndex, ConvertedType{std::forward<T>(value)});
		}
	}

	template <detail::SomeComponentSchemaReadValueFn Fn>
	bool ReadField(size_t fieldIndex, Fn&& fn)
	{
		return storage_ && storage_->ReadValue(
			instanceId_, fieldIndex, std::forward<Fn>(fn));
	}

	ComponentSchemaID GetSchemaID() const
	{
		return (storage_) 
			? storage_->GetSchemaIDForInstance(instanceId_) 
			: Null<ComponentSchemaID>();
	}

	uint32_t GetFieldType(size_t fieldIndex) const
	{
		return (storage_) 
			? storage_->GetFieldTypeForInstance(instanceId_, fieldIndex) 
			: kInvalidLuaTypeId;
	}

	template <typename T> requires NoCvRef<T>
	bool FieldTypeIs(size_t fieldIndex) const
	{
		const auto fieldTypeId = GetFieldType(fieldIndex);

		return fieldTypeId != kInvalidLuaTypeId && 
			   TypeInfo<T>::hash32 == fieldTypeId;
	}

private:
	friend class ComponentSchemaFieldValueStorage;

	ComponentSchemaInstanceView(ComponentSchemaInstanceID id, 
								ComponentSchemaFieldValueStorage& store) :
		instanceId_(id), storage_(&store) {}

	ComponentSchemaInstanceID instanceId_ = Null<ComponentSchemaInstanceID>();
	ComponentSchemaFieldValueStorage* storage_ = nullptr;
};

ComponentSchemaInstanceView 
ComponentSchemaFieldValueStorage::MakeInstanceView(ComponentSchemaInstanceID instanceId)
{
	const auto schemaIndexPair = instanceMapping_.GetSchemaIndexPair(instanceId);
	if (!schemaIndexPair)
	{
		return {};
	}

	return ComponentSchemaInstanceView(instanceId, *this);
}

inline uint32_t GetNumberTypeId(std::string_view fieldDefaultVal)
{
	if (fieldDefaultVal.empty())
	{
		return TypeInfo<double>::hash32;
	}

	const char* begin = fieldDefaultVal.data();
	const char* end = fieldDefaultVal.data() + fieldDefaultVal.size();

	int64_t intVal = 0;
	auto [intPtr, intEc] = std::from_chars(begin, end, intVal);

	return (intEc == std::errc{} && intPtr == end)
		? TypeInfo<int64_t>::hash32
		: TypeInfo<double>::hash32;
}

inline void SetNumberDefaultValue(std::string_view defaultValSv, ComponentSchemaID schemaId,
						   size_t fieldIndex, ComponentSchemaInstanceID defaultInstId, 
						   ComponentSchemaFieldValueStorage& storage, std::vector<Error>& errors)
{
	if (defaultValSv.empty())
	{
		return;
	}

	const char* begin = defaultValSv.data();
	const char* end = defaultValSv.data() + defaultValSv.size();

	const auto fieldType = storage.GetFieldType(schemaId, fieldIndex);
	if (fieldType == TypeInfo<int64_t>::hash32)
	{
		int64_t intVal = 0;
		auto [intPtr, intEc] = std::from_chars(begin, end, intVal);

		if (intEc == std::errc{} && intPtr == end)
		{
			[[maybe_unused]] const bool success = 
				storage.SetValue(defaultInstId, fieldIndex, intVal);
			assert(success);
		}
		else
		{
			errors.emplace_back(MAKE_ERROR("Could not parse default integer value"));
		}

		return;
	}
	if (fieldType == TypeInfo<double>::hash32)
	{
		double doubleVal = 0.0;
		auto [doublePtr, doubleEc] = std::from_chars(begin, end, doubleVal);

		if (doubleEc == std::errc{} && doublePtr == end)
		{
			[[maybe_unused]] const bool success =
				storage.SetValue(defaultInstId, fieldIndex, doubleVal);
			assert(success);
		}
		else
		{
			errors.emplace_back(MAKE_ERROR("Could not parse default double value"));
		}

		return;
	}

	assert(false && "Field type was not properly set as integer or double");
}

inline bool InitializeComponentSchemaFields(const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
									 ComponentSchemaID schemaId,
									 ComponentSchemaFieldValueStorage& storage,
									 const ParsedLuaUserTypeInfo& userTypes,
									 std::vector<Error>& errors)
{
	for (const auto& field : fields)
	{
		if (field.name.empty())
		{
			errors.emplace_back(MAKE_ERROR("Field name was empty"));
			continue;
		}
		if (field.type == "string")
		{
			storage.AddField(schemaId, field.name, TypeInfo<std::string>::hash32);
			continue;
		}
		if (field.type == "boolean")
		{
			storage.AddField(schemaId, field.name, TypeInfo<bool>::hash32);
			continue;
		}
		if (field.type == "number")
		{
			storage.AddField(schemaId, field.name, GetNumberTypeId(field.defaultValue));
			continue;
		}
		if (const auto userDataIdx = userTypes.GetDataIndex(field.type))
		{
			storage.AddField(schemaId, field.name, userTypes.GetUserTypeId(userDataIdx));
			continue;
		}

		storage.AddField(schemaId, field.name, kInvalidLuaTypeId);
	}

	return true;
}

inline bool SetDefaultComponentSchemaValues(const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
									 ComponentSchemaID schemaId, ComponentSchemaInstanceID defaultInstId,
									 ComponentSchemaFieldValueStorage& storage,
									 std::vector<Error>& errors)
{
	const auto fieldCount = storage.GetFieldCount(schemaId);

	size_t counter = 0;
	for (const auto& field : fields)
	{
		if (field.name.empty())
		{
			continue;
		}

		assert(counter < fieldCount);
		size_t i = counter++;

		if (field.defaultValue.empty())
		{
			continue;
		}

		if (field.type == "string")
		{
			storage.SetValue(defaultInstId, i, std::string{field.defaultValue});
			continue;
		}
		if (field.type == "boolean")
		{
			storage.SetValue(defaultInstId, i, (field.defaultValue == "true"));
			continue;
		}
		if (field.type == "number")
		{
			SetNumberDefaultValue(field.defaultValue, schemaId, i, 
								  defaultInstId, storage, errors);
			continue;
		}
	}

	return true;
}

inline void LoadParsedComponentSchemasToStorage(
	std::vector<lua::ComponentSchemaParser::ParsedComponent>& parsed,
	ComponentSchemaFieldValueStorage& storage,
	const ParsedLuaUserTypeInfo& userTypes,
	std::vector<Error>& errors)
{
	for (auto&& component : parsed)
	{
		const auto schemaId = storage.NewSchema(component.name);
		assert(schemaId != Null<ComponentSchemaID>());

		InitializeComponentSchemaFields(component.fields, schemaId, storage,
										userTypes, errors);

		const auto defaultInstId = storage.NewSchemaInstance(schemaId);
		assert(defaultInstId != Null<ComponentSchemaInstanceID>());

		[[maybe_unused]] const bool success =
			SetDefaultComponentSchemaValues(component.fields, schemaId, 
											defaultInstId, storage, errors);
		assert(success);
	}
}


} // lua
