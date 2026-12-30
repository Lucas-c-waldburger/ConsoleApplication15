#include "ComponentSchemaFieldValueStorage.h"

namespace lua {

size_t ComponentSchemaFieldValueStorage::EraseValueSlot(size_t slotIndex)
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

	const auto backInst = instances_.back();

	std::swap(instances_[slotIndex], instances_.back());
	instances_.pop_back();

	return static_cast<size_t>(backInst);
}

size_t ComponentSchemaFieldValueStorage::AddField(uint32_t typeId)
{
	const auto colIndex = GetFieldsColumnIndexForTypeId(typeId);
	if (colIndex == Null<size_t>())
	{
		return Null<size_t>();
	}

	return kAddFieldDispatchTable[colIndex](values_, defaults_);
}

size_t ComponentSchemaFieldValueStorage::NewValueSlot(uint32_t instanceIndex)
{
	const auto slotIndex = instances_.size();

	static constexpr auto impl = []<size_t... Is>(
		StorageTuple & values, const DefaultsTuple & defaults,
		std::index_sequence<Is...>) {
		((ComponentSchemaFieldValueStorage::AddSlotAndAssignDefaultValues<Is>(
			values, defaults)), ...);
	};

	impl(values_, defaults_,
		std::make_index_sequence<std::tuple_size_v<StorageTuple>>{});

	instances_.emplace_back(instanceIndex);

	return slotIndex;
}

void ComponentSchemaFieldValueStorage::ClearValueSlots()
{
	static constexpr auto clearCol = [](auto& col) {
		for (auto& row : col) { row.clear(); }
		};

	std::apply([](auto&...cols) {
		((clearCol(cols)), ...);
	}, values_);

	instances_.clear();
}

void ComponentSchemaFieldValueStorage::Reset()
{
	static constexpr auto resetCol = [](auto& col) {
		std::remove_cvref_t<decltype(col)>{}.swap(col);
		};

	std::apply([](auto&...cols) {
		((resetCol(cols)), ...);
	}, values_);
	std::apply([](auto&...cols) {
		((resetCol(cols)), ...);
	}, defaults_);

	std::vector<uint32_t>{}.swap(instances_);
}

void ComponentSchemaFieldValueStorage::ReserveValueSlots(size_t count)
{
	static constexpr auto reserve = [](auto& col, size_t cnt) {
		for (auto& row : col) { row.reserve(cnt); }
		};

	std::apply([count](auto&...cols) {
		((reserve(cols, count)), ...);
	}, values_);
}

} // lua