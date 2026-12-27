// SPDX-License-Identifier: GPL-3.0+
// PS4 reverb address reduction (AI-assisted). Preserve unsigned 32-bit wrap.
#pragma once

#include <cstdint>

namespace SPU2PS4
{
class ReverbModulo
{
public:
	explicit ReverbModulo(std::uint32_t divisor)
		: m_divisor(divisor), m_reciprocal((std::uint64_t{1} << 32) / divisor)
	{
	}

	std::uint32_t Reduce(std::uint32_t value) const
	{
		// floor(value * floor(2^32/divisor) / 2^32) is at most one below
		// the exact quotient. One conditional subtraction gives the exact remainder.
		const auto quotient = static_cast<std::uint32_t>((std::uint64_t{value} * m_reciprocal) >> 32);
		const std::uint32_t remainder = value - quotient * m_divisor;
		return remainder >= m_divisor ? remainder - m_divisor : remainder;
	}

private:
	std::uint32_t m_divisor;
	std::uint64_t m_reciprocal;
};
} // namespace SPU2PS4
