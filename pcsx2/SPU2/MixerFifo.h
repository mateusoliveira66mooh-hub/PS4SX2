// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <cstdint>

// PS4 mixer fast paths (AI-assisted). Keep the ring fallback for arbitrary saved positions.
namespace SPU2MixerFifo
{
inline void CopyFour(std::int32_t* fifo, std::uint32_t pos, const std::int16_t* src)
{
	const unsigned start = pos & 31;
	if (start <= 28) [[likely]]
	{
		for (unsigned i = 0; i < 4; i++)
			fifo[start + i] = src[i];
	}
	else
	{
		for (unsigned i = 0; i < 4; i++)
			fifo[(pos + i) & 31] = src[i];
	}
}

inline std::int32_t Interpolate(const std::int32_t* fifo, std::uint32_t pos, const std::int16_t* coeff)
{
	const unsigned start = pos & 31;
	std::int32_t out = 0;
	if (start <= 28) [[likely]]
	{
		for (unsigned i = 0; i < 4; i++)
			out += (coeff[i] * fifo[start + i]) >> 15;
	}
	else
	{
		for (unsigned i = 0; i < 4; i++)
			out += (coeff[i] * fifo[(pos + i) & 31]) >> 15;
	}
	return out;
}
} // namespace SPU2MixerFifo
