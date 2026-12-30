#include "ComponentSchemaInstanceOrganizer.h"
#include "../../core/commonObjects.h"
#include <cassert>

namespace lua {

ComponentSchemaInstanceID 
ComponentSchemaInstanceOrganizer::MakeInstanceID(size_t instIndex) const noexcept
{
	assert(instIndex < packedData_.size());

	return InstanceIdOps::Pack(
		PackedOps::GetGeneration(packedData_[instIndex]),
		static_cast<uint32_t>(instIndex)
	);
}

size_t ComponentSchemaInstanceOrganizer::ActiveInstanceCount() const
{
	assert(freeIndexList_.size() <= packedData_.size());

	return packedData_.size() - freeIndexList_.size();
}
size_t ComponentSchemaInstanceOrganizer::TotalInstanceCount() const
{
	return packedData_.size();
}

bool ComponentSchemaInstanceOrganizer::IsInstanceValid(ComponentSchemaInstanceID instanceId) const
{
	const auto [gen, idx] = InstanceIdOps::Unpack(instanceId);

	return idx < packedData_.size() &&
		   PackedOps::GetGeneration(packedData_[idx]) == gen &&
		  !PackedOps::IsNullSlotKey(packedData_[idx]);
}

uint32_t ComponentSchemaInstanceOrganizer::NewInstance()
{
	if (!freeIndexList_.empty())
	{
		const auto freeIndex = static_cast<size_t>(freeIndexList_.back());
		assert(freeIndex < packedData_.size());

		const auto gen = PackedOps::GetGeneration(packedData_[freeIndex]);
		freeIndexList_.pop_back();

		if (gen < std::numeric_limits<uint8_t>::max())
		{
			return freeIndex;
		}
	}

	packedData_.emplace_back(PackedOps::NullifySlotKey(0));

	return packedData_.size() - 1;
}


ComponentSchemaInstanceID
ComponentSchemaInstanceOrganizer::FinalizeInstance(size_t instanceIndex, size_t schemaIndex, 
												   size_t valueSlotIndex)
{
	if (instanceIndex >= packedData_.size())
	{
		return Null<ComponentSchemaInstanceID>();
	}

	const auto slotKey = PackedOps::PackSlotKey(static_cast<uint8_t>(schemaIndex),
												static_cast<uint32_t>(valueSlotIndex));

	packedData_[instanceIndex] = PackedOps::SetSlotKey(packedData_[instanceIndex], slotKey);

	return MakeInstanceID(instanceIndex);
}

bool ComponentSchemaInstanceOrganizer::EraseInstance(ComponentSchemaInstanceID instanceIdToErase,
													 uint32_t instanceIndexToSwap)
{
	const auto idxToSwap = static_cast<size_t>(instanceIndexToSwap);

	if (!IsInstanceValid(instanceIdToErase) || idxToSwap >= packedData_.size())
	{
		return false;
	}

	const auto idxToErase = InstanceIdOps::GetIndex(instanceIdToErase);

	packedData_[idxToSwap] = PackedOps::SetSlotKey(
		packedData_[idxToSwap],
		PackedOps::GetSlotKey(packedData_[idxToErase])
	);

	packedData_[idxToErase] = PackedOps::NullifySlotKey(packedData_[idxToErase]);
	packedData_[idxToErase] = PackedOps::IncrementGeneration(packedData_[idxToErase]);

	freeIndexList_.emplace_back(idxToErase);

	return true;
}

uint32_t ComponentSchemaInstanceOrganizer::GetSlotKey(ComponentSchemaInstanceID instanceId) const
{
	if (!IsInstanceValid(instanceId))
	{
		return Null<uint32_t>();
	}

	return PackedOps::GetSlotKey(packedData_[InstanceIdOps::GetIndex(instanceId)]);
}

ComponentSchemaID 
ComponentSchemaInstanceOrganizer::GetSchemaID(ComponentSchemaInstanceID instanceId) const
{
	if (!IsInstanceValid(instanceId))
	{
		return Null<ComponentSchemaID>();
	}

	return PackedOps::GetSchemaId(packedData_[InstanceIdOps::GetIndex(instanceId)]);
}

void ComponentSchemaInstanceOrganizer::Clear()
{
	freeIndexList_.clear();

	for (auto& packed : packedData_)
	{
		packed = PackedOps::NullifySlotKey(packed);
	}
}

void ComponentSchemaInstanceOrganizer::Reset()
{
	std::vector<uint32_t>{}.swap(freeIndexList_);
	std::vector<PackedData>{}.swap(packedData_);
}

} // lua