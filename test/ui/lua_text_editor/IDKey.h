#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "StrongIndex.h"
#include "../../core/TypeInfo.h"

namespace ui {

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

	constexpr bool operator==(const IDKey&) const noexcept = default;
};

} // ui

#endif