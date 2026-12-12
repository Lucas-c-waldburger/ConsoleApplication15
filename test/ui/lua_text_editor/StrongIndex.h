#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "../../core/commonObjects.h"
#include <vector>

namespace ui {

template <size_t unique>
struct StrongIndex
{
	uint32_t value = Null<uint32_t>();
	explicit constexpr operator bool() const noexcept { return value != Null<uint32_t>(); }
	constexpr bool operator!() const noexcept { return value == Null<uint32_t>(); }

	constexpr auto operator<=>(const StrongIndex& other) const noexcept = default;
	constexpr auto operator<=>(size_t i) const noexcept
	{
		return static_cast<size_t>(value) <=> i;
	}

	constexpr StrongIndex& operator++() { return ++value; }
};

} // ui

namespace std {

template <size_t unique>
struct hash<ui::StrongIndex<unique>> {
	size_t operator()(const ui::StrongIndex<unique> id) const noexcept {
		return std::hash<uint32_t>{}(id.value);
	}
};

} // std

namespace ui {

template <typename> struct is_strong_index : std::false_type {};
template <size_t unique> struct is_strong_index<StrongIndex<unique>> : std::true_type {};

template <typename ID, typename T> requires is_strong_index<ID>::value
	class StrongIndexVector
{
public:
	template <typename U> requires std::convertible_to<U, T>
	void push_back(U&& u) { data_.push_back(std::forward<U>(u)); }

	template <typename...Args> requires std::constructible_from<T, Args...>
	T& emplace_back(Args&&...args) { return data_.emplace_back(std::forward<Args>(args)...); }

	T& operator[](ID id) { return data_[static_cast<size_t>(id.value)]; }
	const T& operator[](ID id) const { return data_[static_cast<size_t>(id.value)]; }

	auto begin() { return data_.begin(); }
	auto begin() const { return data_.begin(); }
	auto end() { return data_.end(); }
	auto end() const { return data_.end(); }

	bool empty() const noexcept { return data_.empty(); }
	size_t size() const noexcept { return data_.size(); }

	T& front() { return data_.front(); }
	const T& front() const { return data_.front(); }
	T& back() { return data_.back(); }
	const T& back() const { return data_.back(); }

	void swap(StrongIndexVector& other) noexcept { data_.swap(other.data_); }

	void clear() noexcept { data_.clear(); }

private:
	std::vector<T> data_;
};


} // ui

#endif