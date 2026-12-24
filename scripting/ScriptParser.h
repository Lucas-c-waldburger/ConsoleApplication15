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
	return index | (static_cast<ComponentSchemaInstanceID>(generation) << 24);
}

inline constexpr uint8_t GetComponentSchemaInstanceGeneration(ComponentSchemaInstanceID id)
{
	return static_cast<uint8_t>(id >> 24);
}

inline constexpr uint32_t Pack32From_8_24(uint8_t high, uint32_t low) noexcept
{
	return (static_cast<uint32_t>(high) << 24) | (low & 0x00FFFFFF);
}

inline constexpr std::pair<uint8_t, uint32_t> Unpack32To_8_24(uint32_t packed) noexcept
{
	return std::make_pair(static_cast<uint8_t>(packed >> 24), packed & 0x00FFFFFF);
}

inline constexpr uint8_t ExtractPacked64_High8(uint64_t packed) noexcept
{
	return static_cast<uint8_t>(packed >> 56);
}

inline constexpr uint8_t ExtractPacked32_High8(uint32_t packed) noexcept
{
	return static_cast<uint8_t>(packed >> 24);
}

inline constexpr uint32_t ExtractPacked64_Low32(uint64_t packed) noexcept
{
	return static_cast<uint32_t>(packed);
}

inline constexpr uint8_t ExtractPacked64_Mid8(uint64_t packed) noexcept
{
	return static_cast<uint8_t>((packed >> 24) & 0xFFULL);
}

inline constexpr uint32_t ExtractPacked32_Low24(uint32_t packed) noexcept
{
	return packed & 0x00FFFFFFU;
}

inline constexpr uint64_t Pack64From_8_8_24(uint8_t high, uint8_t mid, uint32_t low) noexcept
{
	return (static_cast<uint64_t>(high) << 56) | 
		    static_cast<uint64_t>(Pack32From_8_24(mid, low));
}

inline constexpr uint64_t Pack64From_8_32(uint8_t high, uint32_t low) noexcept
{
	return (static_cast<uint64_t>(high) << 56) | static_cast<uint64_t>(low);
}

inline constexpr uint64_t SetPacked64_Low32(uint64_t packed, uint32_t low) noexcept
{
	return (packed & 0xFFFFFFFF00000000ULL) | static_cast<uint64_t>(low);
}

inline constexpr uint64_t SetPacked64_Low32Max(uint64_t packed) noexcept
{
	return SetPacked64_Low32(packed, std::numeric_limits<uint32_t>::max());
}

inline constexpr bool CheckPacked64_Low32Max(uint64_t packed) noexcept
{
	return ExtractPacked64_Low32(packed) == std::numeric_limits<uint32_t>::max();
}

inline constexpr uint32_t IncrementPacked32_High8(uint32_t packed) noexcept
{
	auto [high, low] = Unpack32To_8_24(packed);
	
	return (high >= std::numeric_limits<uint8_t>::max())
		? packed
		: Pack32From_8_24(high + 1, low);
}

inline constexpr uint64_t IncrementPacked64_High8(uint32_t packed) noexcept
{
	auto high = ExtractPacked64_High8(packed);
	return (high >= std::numeric_limits<uint8_t>::max())
		? packed
		: Pack64From_8_32(high + 1, ExtractPacked64_Low32(packed));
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

struct ComponentSchemaInfo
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

	ComponentSchemaID NewSchema(std::string_view schemaName, size_t fieldCount = 0)
	{
		const auto schemaId = static_cast<ComponentSchemaID>(schemaNames.size());

		schemaNames.emplace_back(schemaName);
		auto& names = fieldNames.emplace_back();
		auto& types = fieldTypes.emplace_back();
		auto& indices = rowIndices.emplace_back();

		if (fieldCount > 0)
		{
			names.reserve(fieldCount);
			types.reserve(fieldCount);
			indices.reserve(fieldCount);
		}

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

	size_t GetFieldStorageRowIndex(ComponentSchemaID schemaId, size_t fieldIdx) const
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

	std::string_view GetFieldName(ComponentSchemaID schemaId, size_t fieldIdx) const
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return {};
		}

		const auto& schemaFieldNames = fieldNames[schemaIndex];

		return (fieldIdx < schemaFieldNames.size())
			? std::string_view{ schemaFieldNames[fieldIdx] }
			: std::string_view{};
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

	void ReserveFields(ComponentSchemaID schemaId, size_t count)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return;
		}

		fieldNames[schemaIndex].reserve(count);
		fieldTypes[schemaIndex].reserve(count);
		rowIndices[schemaIndex].reserve(count);
	}
};

using NewComponentSchemaInstanceID = uint64_t;

constexpr NewComponentSchemaInstanceID 
PackComponentSchemaInstanceID(ComponentSchemaID schemaId, size_t valueSlotIndex, 
							  uint8_t generation, uint32_t instanceId) noexcept {
	return (static_cast<uint64_t>(schemaId) << 56) |
		   ((static_cast<uint64_t>(valueSlotIndex) & 0xFFFFFFULL) << 32) |
		   (static_cast<uint64_t>(generation) << 24) |
		   (static_cast<uint64_t>(instanceId) & 0xFFFFFFULL);
}

struct UnpackedComponentSchemaInstanceID
{
	size_t schemaIndex = Null<size_t>();
	size_t valueSlotIndex = Null<size_t>();
	uint8_t generation = Null<uint8_t>();
	size_t instanceIndex = Null<size_t>();
};

constexpr UnpackedComponentSchemaInstanceID
UnpackComponentSchemaInstanceID(NewComponentSchemaInstanceID id) noexcept 
{
	return {
		.schemaIndex = static_cast<size_t>((id >> 56) & 0xFF),
		.valueSlotIndex = static_cast<size_t>((id >> 32) & 0xFFFFFF),
		.generation = static_cast<uint8_t>((id >> 24) & 0xFF),
		.instanceIndex = static_cast<size_t>(id & 0xFFFFFF)
	};
}

constexpr uint8_t UnpackComponentSchemaInstanceGeneration(
	NewComponentSchemaInstanceID id) noexcept
{
	return static_cast<uint8_t>((id >> 24) & 0xFF);
}

constexpr NewComponentSchemaInstanceID 
IncrementComponentSchemaInstanceGeneration(NewComponentSchemaInstanceID id) noexcept
{
	const auto gen = UnpackComponentSchemaInstanceGeneration(id);
	if (gen >= std::numeric_limits<uint8_t>::max())
	{
		return id;
	}
	return (id & 0xFFFFFFFFFFFFFFULL) | 
		   (static_cast<NewComponentSchemaInstanceID>(gen + 1) << 24);
}

constexpr size_t UnpackComponentSchemaInstanceIndex(
	NewComponentSchemaInstanceID id) noexcept
{
	return static_cast<size_t>(id & 0xFFFFFF);
}

constexpr uint32_t UnpackComponentSchemaInstanceSlotKey(
	NewComponentSchemaInstanceID id) noexcept
{
	return static_cast<uint32_t>((id >> 32) & 0xFFFFFFFF);
}

constexpr NewComponentSchemaInstanceID 
AssignComponentInstanceSlotKey(NewComponentSchemaInstanceID id, 
							   uint8_t schemaId, size_t valueSlotIndex) noexcept
{
	return (static_cast<uint64_t>(schemaId) << 56) |
		   ((static_cast<uint64_t>(valueSlotIndex) & 0xFFFFFFULL) << 32) |
		   (id & 0xFFFFFFFFULL);
}

constexpr NewComponentSchemaInstanceID
UnassignComponentInstanceSlotKey(NewComponentSchemaInstanceID id) noexcept
{
	return id | 0xFFFFFFFF00000000ULL;
}

constexpr NewComponentSchemaInstanceID
MakeNewComponentInstanceID(size_t index) noexcept
{
	return static_cast<NewComponentSchemaInstanceID>(index);
}

struct InstanceIdOps
{
	static constexpr uint8_t GetGeneration(uint32_t packed) noexcept
	{
		return ExtractPacked32_High8(packed);
	}
	static constexpr uint32_t GetIndex(uint32_t packed) noexcept
	{
		return ExtractPacked32_Low24(packed);
	}
	static constexpr uint32_t Pack(uint8_t gen, uint32_t idx) noexcept
	{
		return Pack32From_8_24(gen, idx);
	}
	static constexpr std::pair<uint8_t, uint32_t> Unpack(uint32_t packed) noexcept
	{
		return Unpack32To_8_24(packed);
	}
};

struct SlotKeyOps
{
	static constexpr uint8_t GetSchemaID(uint32_t packed) noexcept
	{
		return ExtractPacked32_High8(packed);
	}
	static constexpr uint32_t GetValueSlot(uint32_t packed) noexcept
	{
		return ExtractPacked32_Low24(packed);
	}
	static constexpr uint32_t Pack(uint8_t gen, uint32_t idx) noexcept
	{
		return Pack32From_8_24(gen, idx);
	}
	static constexpr std::pair<uint8_t, uint32_t> Unpack(uint32_t packed) noexcept
	{
		return Unpack32To_8_24(packed);
	}
};

// Ok you need to switch back to using the original ComponentSchemaInstanceID
// since the value slot key can change 
class ComponentSchemaInstanceOrganizer
{
private:
	using PackedData = uint64_t;
	struct PackedOps
	{
		static constexpr uint8_t GetGeneration(PackedData packed) noexcept
		{
			return ExtractPacked64_High8(packed);
		}
		static constexpr uint32_t GetSlotKey(PackedData packed) noexcept
		{
			return ExtractPacked64_Low32(packed);
		}
		static constexpr PackedData SetSlotKey(PackedData packed, uint32_t key) noexcept
		{
			return SetPacked64_Low32(packed, key);
		}
		static constexpr uint32_t PackSlotKey(uint8_t schemaId, uint32_t valSlot) noexcept
		{
			return Pack32From_8_24(schemaId, valSlot);
		}
		static constexpr uint8_t GetSchemaId(PackedData packed) noexcept
		{
			return ExtractPacked64_Mid8(packed);
		}
		static constexpr uint64_t ClearSlotKey(PackedData packed) noexcept
		{
			return SetPacked64_Low32Max(packed);
		}
		static constexpr bool IsNullSlotKey(PackedData packed) noexcept
		{
			return CheckPacked64_Low32Max(packed);
		}
		static constexpr PackedData IncrementGeneration(PackedData packed) noexcept
		{
			return IncrementPacked64_High8(packed);
		}
	};

	ComponentSchemaInstanceID MakeInstanceID(size_t instIndex) const noexcept
	{
		assert(instIndex < packedData_.size());

		return InstanceIdOps::Pack(
			PackedOps::GetGeneration(packedData_[instIndex]),
			static_cast<uint32_t>(instIndex)
		);
	}

	std::vector<uint32_t> freeIndexList_;
	std::vector<PackedData> packedData_;

public:
	size_t ActiveInstanceCount() const
	{
		assert(freeIndexList_.size() <= packedData_.size());

		return packedData_.size() - freeIndexList_.size();
	}
	size_t TotalInstanceCount() const
	{
		return packedData_.size();
	}

	bool ValidInstance(ComponentSchemaInstanceID instanceId) const
	{
		const auto [gen, idx] = InstanceIdOps::Unpack(instanceId);

		return idx < packedData_.size() &&
			   PackedOps::GetGeneration(packedData_[idx]) == gen;
	}

	ComponentSchemaInstanceID 
	FinalizeInstance(size_t instanceIndex, size_t schemaIndex, size_t valueSlotIndex)
	{
		if (instanceIndex >= packedData_.size())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		packedData_[instanceIndex] = PackedOps::SetSlotKey(
			packedData_[instanceIndex],
			PackedOps::PackSlotKey(static_cast<uint8_t>(schemaIndex),
								   static_cast<uint32_t>(valueSlotIndex)));

		return MakeInstanceID(instanceIndex);
	}

	uint32_t NewInstance()
	{
		if (!freeIndexList_.empty())
		{
			const auto freeIndex = static_cast<size_t>(freeIndexList_.back());
			assert(freeIndex < packedData_.size());

			const auto gen = PackedOps::GetGeneration(packedData_[freeIndex]);
			if (gen >= std::numeric_limits<uint8_t>::max())
			{
				return Null<uint32_t>();
			}

			freeIndexList_.pop_back();

			return freeIndex;
		}

		packedData_.emplace_back();

		return packedData_.size() - 1;
	}

	bool EraseInstance(ComponentSchemaInstanceID instanceIdToErase,
					   uint32_t instanceIndexToSwap)
	{
		const auto idxToSwap = static_cast<size_t>(instanceIndexToSwap);

		if (!ValidInstance(instanceIdToErase) || 
			idxToSwap >= packedData_.size())
		{
			return false;
		}

		const auto idxToErase = InstanceIdOps::GetIndex(instanceIdToErase);

		PackedOps::SetSlotKey(packedData_[idxToSwap],
			PackedOps::GetSlotKey(packedData_[idxToErase]));

		PackedOps::ClearSlotKey(packedData_[idxToErase]);
		PackedOps::IncrementGeneration(packedData_[idxToErase]);

		freeIndexList_.emplace_back(idxToErase);

		return true;
	}

	uint32_t GetSlotKey(ComponentSchemaInstanceID instanceId) const
	{
		if (!ValidInstance(instanceId))
		{
			return Null<uint32_t>();
		}

		return PackedOps::GetSlotKey(
			packedData_[InstanceIdOps::GetIndex(instanceId)]);
	}

	ComponentSchemaID GetSchemaID(ComponentSchemaInstanceID instanceId) const
	{
		if (!ValidInstance(instanceId))
		{
			return Null<ComponentSchemaID>();
		}

		return PackedOps::GetSchemaId(
			packedData_[InstanceIdOps::GetIndex(instanceId)]);
	}

	void Clear()
	{
		freeIndexList_.clear();
		packedData_.clear();
	}

	void Reset()
	{
		std::vector<uint32_t>{}.swap(freeIndexList_);
		std::vector<PackedData>{}.swap(packedData_);
	}
};

class ComponentSchemaFieldValueStorage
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

		static consteval bool HeldTypeInValues()
		{
			return type_in_tuple_v<FieldsColumn<HeldType>, StorageTuple>;
		}

		static consteval bool ActualTypeInValues()
		{
			return type_in_tuple_v<FieldsColumn<T>, StorageTuple>;
		}

		static consteval bool IsSimpleType()
		{
			return std::same_as<HeldType, int64_t> || std::same_as<HeldType, BoolProxy> ||
				   std::same_as<HeldType, std::string> || std::same_as<HeldType, double>;
		}

		using IndexingType = std::conditional_t<IsSimpleType(), HeldType, InlineStorageType>;

		static consteval bool IndexingTypeInValues()
		{
			return type_in_tuple_v<FieldsColumn<IndexingType>, StorageTuple>;
		}
	};

private:
	StorageTuple values_;
	mutable DefaultsTuple defaults_;
	std::vector<uint32_t> instances_;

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
			slotIdxOut = fieldRow.size();
			fieldRow.emplace_back(defaultsRow[i]);
		}
	}

	//template <size_t I> requires (I < std::tuple_size_v<StorageTuple>)
	//static void AssignDefaultValues(StorageTuple& values, const DefaultsTuple& defaults,
	//								size_t slotIdx)
	//{
	//	auto& fieldsCol = std::get<I>(values);
	//	auto& defaultsRow = std::get<I>(defaults);
	//	assert(fieldsCol.size() == defaultsRow.size());

	//	for (size_t i = 0; i < fieldsCol.size(); ++i)
	//	{
	//		auto& fieldRow = fieldsCol[i];
	//		assert(slotIdx < fieldRow.size());

	//		fieldRow[slotIdx] = defaultsRow[i];
	//	}
	//}

	uint32_t SwapAndPop(size_t slotIndex)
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

		std::swap(instances_[slotIndex], instances_.back());
		instances_.pop_back();

		return instances_[slotIndex];
	}

	template <typename T>
	static size_t AddFieldImpl(StorageTuple& storage, DefaultsTuple& defaults)
	{
		using IndexingType = typename Traits<T>::IndexingType;

		auto& fieldsCol = std::get<FieldsColumn<IndexingType>>(storage);
		fieldsCol.emplace_back();

		auto& defaultsCol = std::get<std::vector<IndexingType>>(defaults);
		defaultsCol.emplace_back();

		assert(fieldsCol.size() == defaultsCol.size());

		return fieldsCol.size() - 1;
	}

	using AddFieldImplSig = size_t(*)(StorageTuple&, DefaultsTuple&);
	static constexpr AddFieldImplSig kAddFieldDispatchTable[] = {
		&AddFieldImpl<int64_t>,
		&AddFieldImpl<BoolProxy>,
		&AddFieldImpl<std::string>,
		&AddFieldImpl<double>,
		&AddFieldImpl<InlineStorageType>
	};

	static constexpr size_t GetFieldsColumnIndexForTypeId(uint32_t typeId)
	{
		switch (typeId)
		{
		case kInvalidLuaTypeId: return Null<size_t>();
		case TypeInfo<int64_t>::hash32: return 0;
		case TypeInfo<bool>::hash32: return 1;
		case TypeInfo<std::string>::hash32: return 2;
		case TypeInfo<double>::hash32: return 3;
		default: return 4;
		}		
	}

public:
	size_t AddField(uint32_t typeId)
	{
		const auto colIndex = GetFieldsColumnIndexForTypeId(typeId);
		if (colIndex == Null<size_t>())
		{
			return Null<size_t>();
		}

		return kAddFieldDispatchTable[colIndex](values_, defaults_);
	}
	
	size_t NewValueSlot(uint32_t instanceIndex)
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

		instances_.emplace_back(instanceIndex);

		return slotIndex;
	}

	//void OverwriteValueSlot(size_t slotIndex)
	//{
	//	static constexpr auto impl = []<size_t... Is>(
	//		StorageTuple& values, const DefaultsTuple& defaults,
	//		size_t slotIdx, std::index_sequence<Is...>) {
	//			((AssignDefaultValues<Is>(values, defaults, slotIdx)), ...);
	//	};
	//	
	//	impl(values_, defaults_, slotIndex,
	//		std::make_index_sequence<std::tuple_size_v<StorageTuple>>{});
	//}

	size_t EraseValueSlot(size_t slotIndex)
	{
		return SwapAndPop(slotIndex);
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
			static_assert(std::is_default_constructible_v<TrueType>);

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
	const T* GetValue(size_t rowIndex, size_t slotIndex) const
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

		auto& valueSlot = valueSlotRow[slotIndex];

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

		instances_.clear();
	}

	void Reset()
	{
		static constexpr auto resetCol = [](auto& col) {
			std::remove_cvref_t<decltype(col)>{}.swap(col);
		};

		std::apply([](auto&...cols) {
			((resetCol(cols)), ...);
		}, values_);

		std::vector<uint32_t>{}.swap(instances_);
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
private:
	template <typename T> requires NoCvRef<T>
	bool CheckFieldTypeMatches(ComponentSchemaID schemaId, size_t fieldIndex) const
	{
		return TypeInfo<T>::hash32 == schemaInfo_.GetFieldType(schemaId, fieldIndex);
	}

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

		const auto instIndex = instances_.NewInstance();
		if (instIndex == Null<uint32_t>())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		const auto valSlotIndex = storage.NewValueSlot(instIndex);

		return instances_.FinalizeInstance(instIndex, schemaIndex, valSlotIndex);
	}

	bool EraseInstance(ComponentSchemaInstanceID instanceId)
	{
		const auto slotKey = instances_.GetSlotKey(instanceId);
		if (slotKey == Null<uint32_t>())
		{
			return false;
		}

		const auto [schemaId, valSlot] = SlotKeyOps::Unpack(slotKey);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		const auto swappedInstIdx = storage.EraseValueSlot(static_cast<size_t>(valSlot));

		[[maybe_unused]] const bool erasedInst =
			instances_.EraseInstance(instanceId, static_cast<uint32_t>(swappedInstIdx));
		assert(erasedInst);

		return true;
	}

	ComponentSchemaID NewSchema(std::string_view schemaName, size_t reserveCount = 0)
	{
		const auto schemaId = schemaInfo_.NewSchema(schemaName, reserveCount);

		assert(static_cast<size_t>(schemaId) == perSchemaStorage_.size());
		perSchemaStorage_.emplace_back();

		return schemaId;
	}

	size_t AddField(ComponentSchemaID schemaId, std::string_view fieldName,
					uint32_t fieldType)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaInfo_.SchemaCount())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		assert(schemaIndex < perSchemaStorage_.size());
		auto& storage = perSchemaStorage_[schemaIndex];

		const auto fieldIndex = storage.AddField(fieldType);
		if (fieldIndex == Null<size_t>())
		{
			return Null<size_t>();
		}

		return schemaInfo_.AddField(schemaId, fieldName, fieldType, 
								    static_cast<uint32_t>(fieldIndex));
	}

	template <typename T> requires NoCvRef<T>
	T* GetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex)
	{
		const auto key = instances_.GetSlotKey(instanceId);
		if (key == Null<uint32_t>())
		{
			return nullptr;
		}

		const auto [schemaId, valueSlot] = SlotKeyOps::unpack(key);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		if (!CheckFieldTypeMatches<T>(schemaId, fieldIndex))
		{
			return nullptr;
		}

		const auto fieldStorageRowIndex = 
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		return storage.template GetValue<T>(fieldStorageRowIndex,
											static_cast<size_t>(valueSlot));
	}

	template <typename T> requires NoCvRef<T>
	const T* GetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex) const
	{
		const auto key = instances_.GetSlotKey(instanceId);
		if (key == Null<uint32_t>())
		{
			return nullptr;
		}

		const auto [schemaId, valueSlot] = SlotKeyOps::unpack(key);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		if (!CheckFieldTypeMatches<T>(schemaId, fieldIndex))
		{
			return nullptr;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		return storage.template GetValue<T>(fieldStorageRowIndex,
			static_cast<size_t>(valueSlot));
	}

	template <typename T>
	bool SetValue(ComponentSchemaInstanceID instanceId, size_t fieldIndex, T&& val)
	{
		const auto key = instances_.GetSlotKey(instanceId);
		if (key == Null<uint32_t>())
		{
			return nullptr;
		}

		const auto [schemaId, valueSlot] = SlotKeyOps::unpack(key);
		assert(static_cast<size_t>(schemaId) < perSchemaStorage_.size());

		if (!CheckFieldTypeMatches<T>(schemaId, fieldIndex))
		{
			return nullptr;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		auto& storage = perSchemaStorage_[static_cast<size_t>(schemaId)];

		return storage.SetValue(fieldStorageRowIndex, 
			static_cast<size_t>(valueSlot), std::forward<T>(val));
	}

	template <typename T> 
	bool SetDefaultValue(ComponentSchemaID schemaId, size_t fieldIndex, T&& val)
	{
		const auto schemaIndex = static_cast<size_t>(schemaId);
		if (schemaIndex >= schemaInfo_.SchemaCount())
		{
			return false;
		}

		if (!CheckFieldTypeMatches<T>(schemaId, fieldIndex))
		{
			return false;
		}

		const auto fieldStorageRowIndex =
			schemaInfo_.GetFieldStorageRowIndex(schemaId, fieldIndex);
		assert(fieldStorageRowIndex != Null<size_t>());

		assert(schemaIndex < perSchemaStorage_.size());
		auto& storage = perSchemaStorage_[schemaIndex];

		return storage.SetDefaultValue(fieldStorageRowIndex, std::forward<T>(val));
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, size_t fieldIndex) const
	{
		return schemaInfo_.GetFieldType(schemaId, fieldIndex);
	}

	uint32_t GetFieldTypeForInstance(ComponentSchemaInstanceID instanceId, 
									 size_t fieldIndex) const
	{
		if (!instances_.ValidInstance(instanceId))
		{
			return kInvalidLuaTypeId;
		}

		return schemaInfo_.GetFieldType(instances_.GetSchemaID(instanceId), fieldIndex);
	}

	void Clear()
	{
		perSchemaStorage_.clear();
		schemaInfo_.Clear();
		instances_.Clear();
	}

	void Reset()
	{
		std::vector<ComponentSchemaFieldValueStorage>{}.swap(perSchemaStorage_);
		schemaInfo_.Reset();
		instances_.Reset();
	}

	size_t GetFieldCount(ComponentSchemaID schemaId) const
	{
		return schemaInfo_.GetFieldCount(schemaId);
	}

	std::string_view GetFieldName(ComponentSchemaID schemaId, size_t fieldIndex) const
	{
		return schemaInfo_.GetFieldName(schemaId, fieldIndex);
	}

	ComponentSchemaInstanceView GetInstanceView(ComponentSchemaInstanceID instanceId);

private:
	std::vector<ComponentSchemaFieldValueStorage> perSchemaStorage_;
	ComponentSchemaInfo schemaInfo_;
	ComponentSchemaInstanceOrganizer instances_;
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
	(std::is_class_v<T> && ! std::same_as<T, BoolProxy>) || std::is_enum_v<T>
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
	T* GetField(size_t fieldIndex)
	{
		return (manager_)
			? manager_->GetValue<T>(instanceId_, fieldIndex)
			: nullptr;
	}

	template <detail::SomeComponentSchemaGetValueType T>
	const T* GetField(size_t fieldIndex) const
	{
		if (!manager_)
		{
			return nullptr;
		}

		const auto& cManager = *manager_;
		return manager_.GetValue<T>(instanceId_, fieldIndex);
	}

	template <detail::SomeComponentSchemaSetValueType T>
	bool SetField(size_t fieldIndex, T&& value)
	{
		using TrueType = std::remove_cvref_t<T>;
		using ConvertedType = detail::convert_field_set_value_type_t<T>;

		if constexpr (std::same_as<TrueType, ConvertedType>)
		{
			return manager_ && manager_->SetValue(
				instanceId_, fieldIndex, std::forward<T>(value));
		}
		else
		{
			return manager_ && manager_->SetValue(
				instanceId_, fieldIndex, ConvertedType{ std::forward<T>(value) });
		}
	}

	uint32_t GetFieldType(size_t fieldIndex) const
	{
		return (manager_)
			? manager_->GetFieldTypeForInstance(instanceId_, fieldIndex)
			: kInvalidLuaTypeId;
	}

	template <typename T> requires (NoCvRef<T> && !std::same_as<T, BoolProxy>)
	bool FieldTypeIs(size_t fieldIndex) const
	{
		const auto fieldTypeId = GetFieldType(fieldIndex);

		return fieldTypeId != kInvalidLuaTypeId &&
			   TypeInfo<T>::hash32 == fieldTypeId;
	}

private:
	friend class ComponentSchemaManager;

	ComponentSchemaInstanceView(ComponentSchemaInstanceID id, 
								 ComponentSchemaManager& manager) :
		instanceId_(id), manager_(&manager) {}

	ComponentSchemaInstanceID instanceId_ = Null<ComponentSchemaInstanceID>();
	ComponentSchemaManager* manager_ = nullptr;
};

ComponentSchemaInstanceView
ComponentSchemaManager::GetInstanceView(ComponentSchemaInstanceID instanceId)
{
	if (!instances_.ValidInstance(instanceId))
	{
		return {};
	}

	return ComponentSchemaInstanceView{ instanceId, *this };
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
	size_t fieldIndex, ComponentSchemaManager& manager, std::vector<Error>& errors)
{
	if (defaultValSv.empty())
	{
		return;
	}

	const char* begin = defaultValSv.data();
	const char* end = defaultValSv.data() + defaultValSv.size();

	const auto fieldType = manager.GetFieldType(schemaId, fieldIndex);
	if (fieldType == TypeInfo<int64_t>::hash32)
	{
		int64_t intVal = 0;
		auto [intPtr, intEc] = std::from_chars(begin, end, intVal);

		if (intEc == std::errc{} && intPtr == end)
		{
			[[maybe_unused]] const bool success = 
				manager.SetDefaultValue(schemaId, fieldIndex, intVal);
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
				manager.SetDefaultValue(schemaId, fieldIndex, doubleVal);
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
											ComponentSchemaManager& manager,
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
			manager.AddField(schemaId, field.name, TypeInfo<std::string>::hash32);
			continue;
		}
		if (field.type == "boolean")
		{
			manager.AddField(schemaId, field.name, TypeInfo<bool>::hash32);
			continue;
		}
		if (field.type == "number")
		{
			manager.AddField(schemaId, field.name, GetNumberTypeId(field.defaultValue));
			continue;
		}
		if (const auto userDataIdx = userTypes.GetDataIndex(field.type))
		{
			manager.AddField(schemaId, field.name, userTypes.GetUserTypeId(userDataIdx));
			continue;
		}

		manager.AddField(schemaId, field.name, kInvalidLuaTypeId);
	}

	return true;
}

inline bool SetDefaultComponentSchemaValues(const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
											ComponentSchemaID schemaId, 
											ComponentSchemaManager& manager,
											std::vector<Error>& errors)
{
	const auto fieldCount = manager.GetFieldCount(schemaId);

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
			manager.SetDefaultValue(schemaId, i, std::string{field.defaultValue});
			continue;
		}
		if (field.type == "boolean")
		{
			manager.SetDefaultValue(schemaId, i, static_cast<bool>(field.defaultValue == "true"));
			continue;
		}
		if (field.type == "number")
		{
			SetNumberDefaultValue(field.defaultValue, schemaId, i, manager, errors);
			continue;
		}
	}

	return true;
}

inline void LoadParsedComponentSchemasToStorage(
	std::vector<lua::ComponentSchemaParser::ParsedComponent>& parsed,
	ComponentSchemaManager& manager,
	const ParsedLuaUserTypeInfo& userTypes,
	std::vector<Error>& errors)
{
	for (auto&& component : parsed)
	{
		const auto schemaId = manager.NewSchema(component.name);
		assert(schemaId != Null<ComponentSchemaID>());

		InitializeComponentSchemaFields(component.fields, schemaId, manager,
										userTypes, errors);

		[[maybe_unused]] const bool success =
			SetDefaultComponentSchemaValues(component.fields, schemaId, 
											manager, errors);
		assert(success);
	}
}


} // lua
