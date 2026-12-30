#pragma once
#include <numeric>
#include <cstdint>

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

inline constexpr uint64_t IncrementPacked64_High8(uint64_t packed) noexcept
{
	auto high = ExtractPacked64_High8(packed);
	return (high >= std::numeric_limits<uint8_t>::max())
		? packed
		: Pack64From_8_32(high + 1, ExtractPacked64_Low32(packed));
}