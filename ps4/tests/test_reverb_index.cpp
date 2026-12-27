// SPDX-License-Identifier: GPL-3.0+
// Exact equivalence test for the PS4 reverb indexing optimization (AI-assisted).
#include "../../pcsx2/SPU2/ReverbIndexPS4.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>

int main()
{
	std::mt19937 rng(0x53505532);
	constexpr std::array<std::uint32_t, 13> divisors = {
		1, 2, 3, 7, 255, 256, 65535, 65536, 65537, 0x100000,
		0x3fffff, 0x80000000, 0xffffffff};
	constexpr std::array<std::uint32_t, 8> values = {
		0, 1, 2, 0x7fffffff, 0x80000000, 0xfffffffd, 0xfffffffe, 0xffffffff};
	for (const auto d : divisors)
	{
		const SPU2PS4::ReverbModulo reducer(d);
		for (const auto v : values)
			assert(reducer.Reduce(v) == v % d);
		for (unsigned i = 0; i < 100000; i++)
		{
			const std::uint32_t v = rng();
			assert(reducer.Reduce(v) == v % d);
		}
	}
	for (unsigned i = 0; i < 1000000; i++)
	{
		const std::uint32_t d = rng() | 1u;
		const std::uint32_t v = rng();
		const SPU2PS4::ReverbModulo reducer(d);
		assert(reducer.Reduce(v) == v % d);
		// Unsigned wrap and final SPU RAM address mask match the original.
		const std::uint32_t cycle = rng();
		const std::uint32_t offset = rng();
		const std::uint32_t start = rng() & 0x3fffff;
		assert(((start + reducer.Reduce((cycle >> 1) + offset)) & 0xfffff) ==
		       ((start + ((cycle >> 1) + offset) % d) & 0xfffff));
	}
	std::cout << "PS4 reverb index equivalence passed\n";
}
