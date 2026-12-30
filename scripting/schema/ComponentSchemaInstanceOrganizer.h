#pragma once
#include <vector>
#include "ComponentSchemaCommon.h"

namespace lua {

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
		static constexpr uint64_t NullifySlotKey(PackedData packed) noexcept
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

	ComponentSchemaInstanceID MakeInstanceID(size_t instIndex) const noexcept;

	std::vector<uint32_t> freeIndexList_;
	std::vector<PackedData> packedData_;

public:
	size_t ActiveInstanceCount() const;
	size_t TotalInstanceCount() const;

	bool IsInstanceValid(ComponentSchemaInstanceID instanceId) const;

	uint32_t NewInstance();
	ComponentSchemaInstanceID FinalizeInstance(size_t instanceIndex, size_t schemaIndex, 
											   size_t valueSlotIndex);
	bool EraseInstance(ComponentSchemaInstanceID instanceIdToErase,
					   uint32_t instanceIndexToSwap);

	uint32_t GetSlotKey(ComponentSchemaInstanceID instanceId) const;
	ComponentSchemaID GetSchemaID(ComponentSchemaInstanceID instanceId) const;

	void Clear();
	void Reset();
};


} // lua