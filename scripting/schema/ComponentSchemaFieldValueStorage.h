#pragma once
#include <vector>
#include "ComponentSchemaCommon.h"
#include "../LuaNativeTypeIdUtils.h"
#include "../../core/InlineStorage.h"
#include "../../core/TypeInfo.h"
#include "../../core/TypeUtils.h"

namespace lua {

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
	DefaultsTuple defaults_;
	std::vector<uint32_t> instances_;

	template <typename T> requires (Traits<T>::ActualTypeInValues())
	FieldsColumn<T>& GetFieldsColumn()
	{
		return std::get<FieldsColumn<T>>(values_);
	}
	template <typename T> requires (Traits<T>::ActualTypeInValues())
	const FieldsColumn<T>& GetFieldsColumn() const
	{
		return std::get<FieldsColumn<T>>(values_);
	}
	template <typename T> requires (Traits<T>::ActualTypeInValues())
	std::vector<T>& GetDefaultFields()
	{
		return std::get<std::vector<T>>(defaults_);
	}
	template <typename T> requires (Traits<T>::ActualTypeInValues())
	const std::vector<T>& GetDefaultFields() const
	{
		return std::get<std::vector<T>>(defaults_);
	}

	template <size_t I> requires (I < std::tuple_size_v<StorageTuple>)
	static void AddSlotAndAssignDefaultValues(StorageTuple& values,
											  const DefaultsTuple& defaults)
	{
		auto& fieldsCol = std::get<I>(values);
		auto& defaultsRow = std::get<I>(defaults);
		assert(fieldsCol.size() == defaultsRow.size());

		for (size_t i = 0; i < fieldsCol.size(); ++i)
		{
			fieldsCol[i].emplace_back(defaultsRow[i]);
		}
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
	size_t AddField(uint32_t typeId);

	size_t NewValueSlot(uint32_t instanceIndex);
	size_t EraseValueSlot(size_t slotIndex);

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

		auto& valueSlot = valueSlotRow[slotIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			if (!valueSlot)
			{
				static_assert(sizeof(TrueType) <= InlineStorageType::Size);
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
				static_assert(sizeof(TrueType) <= InlineStorageType::Size);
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
	T* GetValue(size_t fieldIndex, size_t slotIndex)
	{
		using TrueType = std::remove_cvref_t<T>;
		using IndexingType = typename Traits<T>::IndexingType;

		auto& fieldsCol = GetFieldsColumn<IndexingType>();
		if (fieldIndex >= fieldsCol.size())
		{
			return nullptr;
		}

		auto& valueSlotRow = fieldsCol[fieldIndex];
		if (slotIndex >= valueSlotRow.size())
		{
			return nullptr;
		}

		auto& valueSlot = valueSlotRow[slotIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			static_assert(std::is_default_constructible_v<TrueType>);

			if (!valueSlot)
			{
				//valueSlot.template Emplace<TrueType>();
				return nullptr;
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
	const T* GetValue(size_t fieldIndex, size_t slotIndex) const
	{
		using TrueType = std::remove_cvref_t<T>;
		using IndexingType = typename Traits<T>::IndexingType;

		auto& fieldsCol = GetFieldsColumn<IndexingType>();
		if (fieldIndex >= fieldsCol.size())
		{
			return nullptr;
		}

		auto& valueSlotRow = fieldsCol[fieldIndex];
		if (slotIndex >= valueSlotRow.size())
		{
			return nullptr;
		}

		auto& valueSlot = valueSlotRow[slotIndex];

		if constexpr (std::same_as<IndexingType, InlineStorageType>)
		{
			if (!valueSlot)
			{
				//valueSlot.template Emplace<TrueType>();
				return nullptr;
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

	void ClearValueSlots();
	void Reset();

	void ReserveValueSlots(size_t count);
};

} // lua