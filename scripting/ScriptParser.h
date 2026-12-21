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
using ComponentSchemaFieldID = uint32_t;
using ComponentSchemaInstanceID = uint64_t;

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
	operator bool& () { return value; }
	bool& operator=(bool val) { value = val; return value; }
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

namespace detail {
template <typename T> requires std::is_default_constructible_v<T>
constexpr std::optional<std::tuple<T&>> GetMutableNullSchemaFieldValue()
{
	static T nullValue_{};
	return std::optional<std::tuple<T&>>{std::tuple<T&>{nullValue_}};
}

} // detail

template <typename T>
struct OptionalSchemaFieldValue
{
	OptionalSchemaFieldValue() : value_(nullptr) {}
	explicit OptionalSchemaFieldValue(T& val) : value_(&val) {}

	constexpr operator bool() const noexcept { return value_; }
	constexpr bool operator!() const noexcept { return !value_; }
	constexpr bool has_value() const noexcept { return value_ != nullptr; }

	constexpr T& operator*() noexcept
	{
		assert(value_);
		return *value_;
	}
	constexpr const T& operator*() const noexcept
	{
		assert(value_);
		return *value_;
	}

	constexpr T* operator->() noexcept 
	{
		assert(value_);
		return std::addressof(*value_);
	}

	constexpr T* operator->() const noexcept 
	{
		assert(value_);
		return std::addressof(*value_);
	}

private:
	T* value_ = nullptr;
};

static constexpr size_t kComponentSchemaStorageDefaultValuesIndex = 0;

struct ComponentSchemaMapping
{
	std::vector<size_t> keyWithSchemaToGetIndex; // sparse
	std::vector<ComponentSchemaID> keyWithIndexToGetSchema; // dense

	ComponentSchemaID NewSchema()
	{
		const auto newSchemaId = static_cast<ComponentSchemaID>(keyWithSchemaToGetIndex.size());
		const auto newIdx = keyWithIndexToGetSchema.size();

		keyWithSchemaToGetIndex.emplace_back(newIdx);
		keyWithIndexToGetSchema.emplace_back(newSchemaId);

		return newSchemaId;
	}

	bool EraseSchema(ComponentSchemaID schemaId)
	{
		if (static_cast<size_t>(schemaId) >= keyWithSchemaToGetIndex.size())
		{
			return false;
		}

		const auto indexToOverwrite = keyWithSchemaToGetIndex[static_cast<size_t>(schemaId)];
		const auto backIndex = keyWithIndexToGetSchema.size() - 1;

		if (indexToOverwrite != backIndex)
		{
			const auto backSchema = keyWithIndexToGetSchema[backIndex];

			keyWithSchemaToGetIndex[static_cast<size_t>(backSchema)] = indexToOverwrite;
			keyWithIndexToGetSchema[indexToOverwrite] = backSchema;
		}

		keyWithIndexToGetSchema.pop_back();

		return true;
	}

	size_t GetSchemaIndex(ComponentSchemaID schemaId) const
	{
		if (static_cast<size_t>(schemaId) >= keyWithSchemaToGetIndex.size())
		{
			return Null<size_t>();
		}
		return keyWithSchemaToGetIndex[static_cast<size_t>(schemaId)];
	}
};

struct ComponentSchemaInfo
{
	std::vector<std::string> schemaNames;
	std::vector<std::vector<std::string>> fieldNames;
	std::vector<std::vector<uint32_t>> fieldTypes;
	ComponentSchemaMapping schemaMapping;

	size_t SchemaCount() const
	{
		const auto sz = schemaNames.size();
		assert(sz == schemaMapping.keyWithIndexToGetSchema.size());
		assert(sz == fieldNames.size());
		assert(sz == fieldTypes.size());

		return sz;
	}

	ComponentSchemaID AddSchema(std::string_view schemaName)
	{
		const auto schemaId = schemaMapping.NewSchema();
		assert(schemaMapping.GetSchemaIndex(schemaId) == schemaNames.size());

		schemaNames.emplace_back(schemaName);
		fieldNames.emplace_back();
		fieldTypes.emplace_back();

		return schemaId;
	}

	bool EraseSchema(ComponentSchemaID schemaId)
	{
		const auto schemaIndex = schemaMapping.GetSchemaIndex(schemaId);

		if (!schemaMapping.EraseSchema(schemaId))
		{
			return false;
		}
		
		assert(schemaIndex < schemaNames.size());
		if (schemaIndex != schemaNames.size() - 1)
		{
			std::swap(schemaNames[schemaIndex], schemaNames.back());
			std::swap(fieldNames[schemaIndex], fieldNames.back());
			std::swap(fieldTypes[schemaIndex], fieldTypes.back());
		}

		schemaNames.pop_back();
		fieldNames.pop_back();
		fieldTypes.pop_back();

		return true;
	}

	ComponentSchemaFieldID AddField(ComponentSchemaID schemaId, std::string_view fieldName, 
									uint32_t fieldType)
	{
		const auto schemaIndex = schemaMapping.GetSchemaIndex(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return Null<ComponentSchemaFieldID>();
		}

		fieldNames[schemaIndex].emplace_back(fieldName);
		fieldTypes[schemaIndex].emplace_back(fieldType);

		return static_cast<ComponentSchemaFieldID>(fieldNames[schemaIndex].size() - 1);
	}

	size_t GetFieldCount(ComponentSchemaID schemaId) const
	{
		const auto schemaIndex = schemaMapping.GetSchemaIndex(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return 0;
		}

		assert(schemaIndex < fieldNames.size());

		return fieldNames[schemaIndex].size();
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, ComponentSchemaFieldID fieldId) const
	{
		const auto schemaIndex = schemaMapping.GetSchemaIndex(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return kInvalidLuaTypeId;
		}

		assert(schemaIndex < fieldTypes.size());
		const auto& schemaFieldTypes = fieldTypes[schemaIndex];
		if (static_cast<size_t>(fieldId) >= schemaFieldTypes.size())
		{
			return kInvalidLuaTypeId;
		}

		return schemaFieldTypes[static_cast<size_t>(fieldId)];
	}

	ComponentSchemaFieldID GetFieldID(ComponentSchemaID schemaId, std::string_view fieldName) const
	{
		const auto schemaIndex = schemaMapping.GetSchemaIndex(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return Null<ComponentSchemaFieldID>();
		}

		assert(fieldNames.size() == schemaNames.size());
		for (size_t i = 0; i < fieldNames[schemaIndex].size(); ++i)
		{
			if (fieldNames[schemaIndex][i] == fieldName)
			{
				return static_cast<ComponentSchemaFieldID>(i);
			}
		}

		return Null<ComponentSchemaFieldID>();
	}

	bool ReloadSchema(ComponentSchemaID schemaId, std::string_view newSchemaName)
	{
		const auto schemaIndex = schemaMapping.GetSchemaIndex(schemaId);
		if (schemaIndex >= schemaNames.size())
		{
			return false;
		}

		schemaNames[static_cast<size_t>(schemaId)] = newSchemaName;
		fieldNames[static_cast<size_t>(schemaId)].clear();
		fieldTypes[static_cast<size_t>(schemaId)].clear();

		return true;
	}
};

struct ComponentSchemaInstanceMapping
{
	struct SchemaIndexPair
	{
		ComponentSchemaID schemaId = Null<ComponentSchemaID>();
		size_t valueIndex = Null<size_t>();

		constexpr bool operator!() const noexcept 
		{ 
			return schemaId == Null<ComponentSchemaID>() || 
			valueIndex == Null<size_t>(); 
		}

		constexpr bool operator==(const SchemaIndexPair&) const noexcept = default;
	};

	std::vector<SchemaIndexPair> keyWithInstanceToGetIndex; // sparse
	std::vector<std::vector<ComponentSchemaInstanceID>> keyWithIndexToGetInstance; // dense per schema

	ComponentSchemaInstanceID NewInstance(ComponentSchemaID schemaId)
	{
		if (static_cast<size_t>(schemaId) >= keyWithIndexToGetInstance.size())
		{
			return Null<ComponentSchemaInstanceID>();
		}

		auto& instancesForSchema = keyWithIndexToGetInstance[static_cast<size_t>(schemaId)];

		const auto newInstId = static_cast<ComponentSchemaInstanceID>(keyWithInstanceToGetIndex.size());
		const auto newValIdx = instancesForSchema.size();

		keyWithInstanceToGetIndex.emplace_back(schemaId, newValIdx);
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
			instancesForSchema[valueIndex] = backIndex;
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
		std::vector<std::vector<T>>& GetFieldTypeColumn()
		{
			return std::get<FieldTypeColumn<T>>(values);
		}
		template <SomeComponentSchemaFieldHeldType T>
		const std::vector<std::vector<T>>& GetFieldTypeColumn() const
		{
			return std::get<FieldTypeColumn<T>>(values);
		}
		template <size_t I> requires (I < kValueTypeCount)
		const FieldTypeColumn<std::tuple_element_t<I, Values>>& GetFieldTypeColumn() const
		{
			return std::get<FieldTypeColumn<std::tuple_element_t<I, Values>>>(values);
		}

		template <typename T> requires (Traits<T>::HeldTypeInValues())
		consteval size_t FieldTypeIndex() 
		{ 
			return index_of_v<FieldTypeColumn<typename Traits<T>::HeldType>, Values>;
		}

		void AddInstance(size_t valIndex)
		{
			static constexpr auto addInst = [](auto& typeCol, size_t expected,
											   size_t defaultValsIdx) {
				for (auto& row : typeCol)
				{
					const auto newIdx = row.size();
					assert(newIdx == expected);

					if (newIdx != defaultValsIdx)
					{
						assert(defaultValsIdx < newIdx);
						row.emplace_back(row[defaultValsIdx]);
					}
					else
					{
						row.emplace_back();
					}
				}
			};

			std::apply([defaultValIdx = defaultValuesIndex, valIndex](auto&...cols) {
				((addInst(cols, valIndex, defaultValIdx)), ...);
			}, values);
		}

		template <typename T> 
		bool SetValue(ComponentSchemaFieldID fieldId, size_t valIndex, T&& val)
		{
			using TrueType = std::remove_cvref_t<T>;
			using IndexingType = Traits<TrueType>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();
			if (static_cast<size_t>(fieldId) >= fieldTypeCol.size())
			{
				return false;
			}

			auto& fieldRow = fieldTypeCol[static_cast<size_t>(fieldId)];
			if (valIndex >= fieldRow.size())
			{
				return false;
			}
			
			auto& fieldValue = fieldRow[valIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(inlineStorageTypes.size() == fieldTypeCol.size());

				if (inlineStorageTypes[static_cast<size_t>(fieldId)] != TypeInfo<TrueType>::hash32)
				{
					return false;
				}

				if (!fieldValue)
				{
					fieldValue.Emplace<TrueType>(std::forward<T>(val));

					return true;
				}
			}

			fieldValue = std::forward<T>(val);

			return true;
		}

		bool SetValue(ComponentSchemaFieldID fieldId, size_t valIndex)
		{

		}

		void SwapAndPopValues(size_t valIndex)
		{
			static constexpr auto swapInst = [](auto& typeCol, size_t idx,
												size_t& defaultValsIdx) {
				for (auto& row : typeCol)
				{
					const auto backIdx = row.size() - 1;
					assert(backIdx >= idx);

					if (backIdx != idx)
					{
						if (backIdx == defaultValsIdx)
						{
							defaultValsIdx = idx;
						}
						std::swap(row[idx], row[backIdx]);
					}
					row.pop_back();
				}
			};

			std::apply([this, valIndex](auto&...cols) {
				((swapInst(cols, valIndex, defaultValuesIndex)), ...);
			}, values);
		}

		template <typename T> requires NoCvRef<T>
		OptionalSchemaFieldValue<T> GetValue(ComponentSchemaFieldID fieldId, 
											 size_t valIndex)
		{
			using IndexingType = typename Traits<T>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();

			assert(static_cast<size_t>(fieldId) < fieldTypeCol.size());
			auto& fieldRow = fieldTypeCol[static_cast<size_t>(fieldId)];

			assert(valIndex < fieldRow.size());
			auto& fieldValue = fieldRow[valIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(static_cast<size_t>(fieldId) < inlineStorageTypes.size());

				if (TypeInfo<T>::hash32 != inlineStorageTypes[static_cast<size_t>(fieldId)])
				{
					return {};
				}

				return OptionalSchemaFieldValue<T>(fieldValue.Get<T>());
			}
			else if constexpr (std::same_as<T, bool>)
			{
				return OptionalSchemaFieldValue<T>(fieldValue.value);
			}
			else
			{
				return OptionalSchemaFieldValue<T>(fieldValue);
			}
		}

		template <typename Fn> 
			requires (HasFuncTraits<Fn> && func_traits<Fn>::argCount == 1 &&
			is_const_reference_v<std::remove_cvref_t<typename func_traits<Fn>::template arg_at<0>>> &&
			std::same_as<typename func_traits<Fn>::return_type, bool>)
		bool ReadValue(ComponentSchemaFieldID fieldId, size_t valIndex,  Fn&& fn) const
		{
			using TrueType = std::remove_cvref_t<typename func_traits<Fn>::template arg_at<0>>;
			using IndexingType = typename Traits<TrueType>::IndexingType;

			auto& fieldTypeCol = GetFieldTypeColumn<IndexingType>();

			assert(static_cast<size_t>(fieldId) < fieldTypeCol.size());
			auto& fieldRow = fieldTypeCol[static_cast<size_t>(fieldId)];

			assert(valIndex < fieldRow.size());
			auto& fieldValue = fieldRow[valIndex];

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				assert(static_cast<size_t>(fieldId) < inlineStorageTypes.size());

				if (TypeInfo<TrueType>::hash32 != inlineStorageTypes[static_cast<size_t>(fieldId)])
				{
					return false;
				}	

				return std::invoke(fn, fieldValue.Get<TrueType>());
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

		void ClearValues()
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

		void Reset()
		{
			static constexpr auto resetCol = [](auto& col) {
				std::remove_cvref_t<decltype(col)>{}.swap(col);
			};

			std::apply([](auto&...cols) {
				((resetCol(cols)), ...);
			}, values);

			inlineStorageTypes.clear();
		}

		Values values;
		std::vector<uint32_t> inlineStorageTypes;
		size_t defaultValuesIndex = 0;
	};

	template <typename...Ts>
	struct DispatchTablesImpl
	{
		template <typename T> requires NoCvRef<T>
		static ComponentSchemaFieldID InitStorageVector(PerSchemaStorage& perSchemaStorage,
														uint32_t inlineStorageType)
		{
			using IndexingType = typename PerSchemaStorage::Traits<T>::IndexingType;

			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				perSchemaStorage.inlineStorageTypes.emplace_back(inlineStorageType);
			}

			auto& typeCol = perSchemaStorage.GetFieldTypeColumn<IndexingType>();
			const auto fieldId = static_cast<ComponentSchemaFieldID>(typeCol.size());

			typeCol.emplace_back();
			++perSchemaStorage.fieldCount;

			return fieldId;
		}

		template <typename T> requires NoCvRef<T>
		static bool SetRuntimeTypedValue(PerSchemaStorage& perSchemaStorage,
										 ComponentSchemaFieldID fieldId,
										 size_t valIndex, uint32_t typeId)
		{
			using IndexingType = typename PerSchemaStorage::Traits<T>::IndexingType;
			
			if constexpr (std::same_as<IndexingType, InlineStorage<32>>)
			{
				if (static_cast<size_t>(fieldId) >= perSchemaStorage.inlineStorageTypes.size() ||
					typeId != perSchemaStorage.inlineStorageTypes[static_cast<size_t>(fieldId)])
				{
					return false;
				}
			}

			auto& typeCol = perSchemaStorage.GetFieldTypeColumn<IndexingType>();
			if (static_cast<size_t>(fieldId) >= typeCol.size())
			{
				return false;
			}

			auto& fieldRow = typeCol[static_cast<size_t>(fieldId)];
			if (valIndex >= fieldRow.size())
			{
				return false;
			}


		}

		using InitStorageVectorSig = ComponentSchemaFieldID(*)(PerSchemaStorage&, uint32_t);
		static constexpr InitStorageVectorSig kInitStorageVectorTable[] = { &InitStorageVector<Ts>... };
	};

	using DispatchTables = DispatchTablesImpl<int64_t, bool, std::string, double, InlineStorage<32>>;
	using Storage = std::vector<PerSchemaStorage>;

	ComponentSchemaID NewSchema(std::string_view schemaName)
	{
		const auto schemaId = schemaInfo_.AddSchema(schemaName);
		const auto schemaIdx = schemaInfo_.schemaMapping.GetSchemaIndex(schemaId);

		assert(schemaIdx == storage_.size());
		assert(schemaIdx == instanceMapping_.keyWithIndexToGetInstance.size());

		storage_.emplace_back();
		instanceMapping_.keyWithIndexToGetInstance.emplace_back();

		return schemaId;
	}

	ComponentSchemaFieldID AddField(ComponentSchemaID schemaId, std::string_view fieldName,
									uint32_t fieldType)
	{
		if (schemaId >= SchemaCount())
		{
			return Null<ComponentSchemaFieldID>();
		}

		const auto infoFieldId = schemaInfo_.AddField(schemaId, fieldName, fieldType);
		if (infoFieldId == Null<ComponentSchemaFieldID>())
		{
			return Null<ComponentSchemaFieldID>();
		}

		const auto valTypeIdx = GetFieldValueTypeIndex(fieldType);
		assert(valTypeIdx < PerSchemaStorage::kValueTypeCount);

		const auto storageFieldId = DispatchTables::kInitStorageVectorTable[valTypeIdx](
			storage_[static_cast<size_t>(schemaId)], fieldType
		);

		assert(storageFieldId == infoFieldId);

		return storageFieldId;
	}

	ComponentSchemaInstanceID NewSchemaInstance(ComponentSchemaID schemaId)
	{
		if (schemaId >= SchemaCount())
		{
			return Null<ComponentSchemaInstanceID>();
		}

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
	OptionalSchemaFieldValue<T> 
	GetValue(ComponentSchemaInstanceID instanceId, ComponentSchemaFieldID fieldId)
	{
		const auto schemaIndexPair = instanceMapping_.GetSchemaIndexPair(instanceId);
		if (!schemaIndexPair)
		{
			return {};
		}

		return storage_[static_cast<size_t>(schemaIndexPair.schemaId)]
			.GetValue<T>(fieldId, schemaIndexPair.valueIndex);
	}

	template <typename T>
	bool SetValue(ComponentSchemaInstanceID instanceId, 
				  ComponentSchemaFieldID fieldId, T&& value)
	{
		const auto schemaIndexPair = instanceMapping_.GetSchemaIndexPair(instanceId);
		if (!schemaIndexPair)
		{
			return {};
		}
		
		return storage_[static_cast<size_t>(schemaIndexPair.schemaId)].SetValue(
			fieldId, schemaIndexPair.valueIndex, std::forward<T>(value));
	}

	template <typename Fn>
		requires (HasFuncTraits<Fn>&& func_traits<Fn>::argCount == 1 &&
		is_const_reference_v<std::remove_cvref_t<typename func_traits<Fn>::template arg_at<0>>> &&
		std::same_as<typename func_traits<Fn>::return_type, bool>)
	bool ReadValue(ComponentSchemaInstanceID instanceId,
				   ComponentSchemaFieldID fieldId, Fn&& fn) const
	{
		const auto schemaIndexPair = instanceMapping_.GetSchemaIndexPair(instanceId);
		if (!schemaIndexPair)
		{
			return {};
		}

		return storage_[static_cast<size_t>(schemaIndexPair.schemaId)].ReadValue(
			fieldId, schemaIndexPair.valueIndex, std::forward<Fn>(fn));
	}

	bool EraseSchema(ComponentSchemaID schemaId)
	{
		const auto schemaIndex = schemaInfo_.schemaMapping.GetSchemaIndex(schemaId);
		if (schemaIndex >= SchemaCount())
		{
			return false;
		}

		[[maybe_unused]] const bool erasedFromInfo = schemaInfo_.EraseSchema(schemaId);
		assert(erasedFromInfo);

		storage_[schemaIndex].Reset();

		return true;
	}

	bool ReloadSchema(ComponentSchemaID schemaId, std::string_view newSchemaName)
	{
		//const auto schemaIndex = schemaInfo_.schemaMapping.GetSchemaIndex(schemaId);
		//if (schemaIndex >= SchemaCount())
		//{
		//	return false;
		//}

		//[[maybe_unused]] const auto reloadedInfo = schemaInfo_.ReloadSchema(schemaId, newSchemaName);
		//assert(reloadedInfo);



		//const auto prevInstanceCount = storage_[static_cast<size_t>(schemaId)].Clear();
		//for (size_t i = 0; i < prevInstanceCount; ++i)
		//{
		//	storage_[static_cast<size_t>(schemaId)].AddInstance();
		//}

		//return true;
	}

	size_t SchemaCount() const
	{
		const auto sz = storage_.size();
		assert(sz == schemaInfo_.SchemaCount());
		assert(sz == instanceMapping_.keyWithIndexToGetInstance.size());

		return sz;
	}

	ComponentSchemaFieldID GetFieldID(ComponentSchemaID schemaId, std::string_view fieldName) const
	{
		return schemaInfo_.GetFieldID(schemaId, fieldName);
	}

	size_t GetFieldCount(ComponentSchemaID schemaId)
	{
		return schemaInfo_.GetFieldCount(schemaId);
	}

	uint32_t GetFieldType(ComponentSchemaID schemaId, ComponentSchemaFieldID fieldId) const
	{
		return schemaInfo_.GetFieldType(schemaId, fieldId);
	}

	uint32_t GetFieldTypeForInstance(ComponentSchemaInstanceID instanceId, ComponentSchemaFieldID fieldId) const
	{
		const auto schemaId = GetSchemaIDForInstance(instanceId);
		if (schemaId >= SchemaCount())
		{
			return kInvalidLuaTypeId;
		}

		assert(schemaInfo_.fieldTypes.size() < static_cast<size_t>(schemaId));
		const auto& types = schemaInfo_.fieldTypes[static_cast<size_t>(schemaId)];

		if (static_cast<size_t>(fieldId) >= types.size())
		{
			return kInvalidLuaTypeId;
		}

		return types[static_cast<size_t>(fieldId)];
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

private:
	Storage storage_;
	ComponentSchemaInfo schemaInfo_;
	ComponentSchemaInstanceMapping instanceMapping_;
};

class ComponentSchemaInstanceView
{
public:
	ComponentSchemaInstanceView() = default;

	template <typename T>
	OptionalSchemaFieldValue<T> GetField(ComponentSchemaFieldID fieldId) const
	{
		return (storage_)
			? storage_->GetValue<T>(instanceId_, fieldId)
			: OptionalSchemaFieldValue<T>{};
	}

	template <typename T>
	const OptionalSchemaFieldValue<T> GetField(ComponentSchemaFieldID fieldId) const
	{
		return (storage_)
			? storage_->GetValue<T>(instanceId_, fieldId)
			: OptionalSchemaFieldValue<T>{};
	}

	template <typename T>
	bool SetField(ComponentSchemaFieldID fieldId, T&& value)
	{
		return storage_ && storage_->SetValue(instanceId_, fieldId, std::forward<T>(value));
	}

	template <typename Fn>
	bool ReadField(ComponentSchemaFieldID fieldId, Fn&& fn)
	{
		return storage_ && storage_->ReadValue(instanceId_, fieldId, std::forward<Fn>(fn));
	}

	ComponentSchemaID GetSchemaID() const
	{
		return (storage_) 
			? storage_->GetSchemaIDForInstance(instanceId_) 
			: Null<ComponentSchemaID>();
	}

	uint32_t GetFieldType(ComponentSchemaFieldID fieldId) const
	{
		return (storage_) 
			? storage_->GetFieldTypeForInstance(instanceId_, fieldId) 
			: kInvalidLuaTypeId;
	}

	template <typename T> requires NoCvRef<T>
	bool FieldTypeIs(ComponentSchemaFieldID fieldId) const
	{
		const auto fieldTypeId = GetFieldType(fieldId);

		return fieldTypeId != kInvalidLuaTypeId && 
			   TypeInfo<T>::hash32 == fieldTypeId);
	}

private:
	friend class ComponentSchemaFieldValueStorage;

	ComponentSchemaInstanceView(ComponentSchemaInstanceID id, 
								ComponentSchemaFieldValueStorage& store) :
		instanceId_(id), storage_(&store) {}

	ComponentSchemaInstanceID instanceId_ = Null<ComponentSchemaInstanceID>();
	ComponentSchemaFieldValueStorage* storage_ = nullptr;
};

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

	if (intEc == std::errc{} && intPtr == end)
	{
		return TypeInfo<int64_t>::hash32;
	}

	return TypeInfo<double>::hash32;

	//double doubleVal = 0.0;
	//auto [doublePtr, doubleEc] = std::from_chars(begin, end, doubleVal);

	//if (doubleEc == std::errc{} && doublePtr == end)
	//{
	//	return TypeInfo<double>::hash32;
	//}

	//return kInvalidLuaTypeId;
}

void SetNumberDefaultValue(std::string_view defaultValSv, ComponentSchemaID schemaId,
						   ComponentSchemaFieldID fieldId, ComponentSchemaInstanceID defaultInstId, 
						   ComponentSchemaFieldValueStorage& storage, std::vector<Error>& errors)
{
	if (defaultValSv.empty())
	{
		return;
	}

	const char* begin = defaultValSv.data();
	const char* end = defaultValSv.data() + defaultValSv.size();

	const auto fieldType = storage.GetFieldType(schemaId, fieldId);
	if (fieldType == TypeInfo<int64_t>::hash32)
	{
		int64_t intVal = 0;
		auto [intPtr, intEc] = std::from_chars(begin, end, intVal);

		if (intEc == std::errc{} && intPtr == end)
		{
			[[maybe_unused]] const bool success = 
				storage.SetValue(defaultInstId, fieldId, intVal);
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
				storage.SetValue(defaultInstId, fieldId, doubleVal);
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

bool InitializeComponentSchemaFields(const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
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
}

bool SetDefaultComponentSchemaValues(const std::vector<lua::ComponentSchemaParser::ParsedComponentField>& fields,
									 ComponentSchemaID schemaId, ComponentSchemaInstanceID defaultInstId,
									 ComponentSchemaFieldValueStorage& storage,
									 std::vector<Error>& errors)
{
	const auto fieldCount = storage.GetFieldCount(schemaId);

	for (size_t i = 0; i < fields.size(); ++i)
	{
		const auto& field = fields[i];
		if (field.name.empty() || field.defaultValue.empty())
		{
			continue;
		}
		assert(i < fieldCount);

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
}

void LoadParsedComponentSchemasToStorage(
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
