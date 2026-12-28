// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
// (AI-assisted) Compare bit-exact FIFO and interpolation against the original scalar expressions.
#include "../../pcsx2/SPU2/MixerFifo.h"
#include "../../pcsx2/x86/IOPClearRange.h"
#include <array>
#include <cassert>
#include <random>
#include <iostream>

int main()
{
	std::mt19937 rng(42);
	for (unsigned trial = 0; trial < 20000; ++trial)
	{
		std::array<std::int32_t, 32> initial{};
		std::array<std::int16_t, 4> src{}, coeff{};
		for (auto& v : initial) v = static_cast<int>(rng() & 65535) - 32768;
		for (auto& v : src) v = static_cast<int>(rng() & 65535) - 32768;
		for (auto& v : coeff) v = static_cast<int>(rng() & 65535) - 32768;
		for (unsigned offset = 0; offset < 32; ++offset)
		{
			// Include wrap of the full 32-bit position and every possible ring offset.
			const std::uint32_t pos = (trial & 1 ? 0xffffffe0u : (rng() & ~31u)) | offset;
			auto actual = initial, expected = initial;
			for (unsigned i = 0; i < 4; ++i) expected[(pos + i) % 32] = src[i];
			SPU2MixerFifo::CopyFour(actual.data(), pos, src.data());
			assert(actual == expected);
			int ref = 0;
			for (unsigned i = 0; i < 4; ++i) ref += (coeff[i] * expected[(pos + i) % 32]) >> 15;
			assert(SPU2MixerFifo::Interpolate(actual.data(), pos, coeff.data()) == ref);
		}
	}
	for (unsigned trial = 0; trial < 100000; ++trial)
	{
		const std::uint32_t addr = rng() % 4096, words = rng() % 1024, max_rec = rng() % 8192;
		unsigned original = 0, optimized = 0;
		for (auto pc = addr; pc < addr + words * 4; pc += 4)
			original += pc < max_rec;
		for (auto pc = addr; pc < IOPClearRangeEnd(addr, words, max_rec); pc += 4)
			++optimized;
		assert(original == optimized);
	}
	assert(IOPClearRangeEnd(0xfffffffcu, 2, 0x1000) == 4);
	std::cout << "640000 FIFO/interpolation and 100000 IOP range cases passed\n";
}
