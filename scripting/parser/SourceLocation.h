#pragma once

namespace lua {

struct SourceLocation
{
	size_t start = 0;
	size_t end = 0;

	constexpr bool operator<(const SourceLocation& rhs) const noexcept
	{
		return start < rhs.start;
	}
	constexpr bool operator>(const SourceLocation& rhs) const noexcept
	{
		return start > rhs.start;
	}
	constexpr bool operator==(const SourceLocation& rhs) const noexcept
	{
		return start == rhs.start && end == rhs.end;
	}
	constexpr bool Overlaps(const SourceLocation& rhs) const noexcept
	{
		return start < rhs.end && rhs.start < end;
	}
	constexpr bool Inside(const SourceLocation& rhs) const noexcept
	{
		return start >= rhs.start && end <= rhs.end;
	}
	constexpr bool Contains(size_t byteOffset) const noexcept
	{
		return start <= byteOffset && byteOffset <= end;
	}
	constexpr size_t Length() const noexcept
	{
		return (end > start) ? end - start : 0;
	}
};


} // lua