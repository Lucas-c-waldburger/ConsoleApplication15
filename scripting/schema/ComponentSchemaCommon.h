#pragma once
#include "../../core/BitPackUtils.h"

namespace lua {

using ComponentSchemaID = uint8_t;
using ComponentSchemaInstanceID = uint32_t;

struct BoolProxy
{
	bool value = false;
	constexpr operator bool& () { return value; }
	constexpr bool& operator=(bool val) { value = val; return value; }
};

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
	static constexpr uint32_t Pack(uint8_t gen, uint32_t instIdx) noexcept
	{
		return Pack32From_8_24(gen, instIdx);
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
	static constexpr uint32_t Pack(uint8_t schema, uint32_t slotIdx) noexcept
	{
		return Pack32From_8_24(schema, slotIdx);
	}
	static constexpr std::pair<uint8_t, uint32_t> Unpack(uint32_t packed) noexcept
	{
		return Unpack32To_8_24(packed);
	}
};

} // lua