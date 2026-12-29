// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
// (AI-assisted) Check pair packing and scalar-tail equivalence with the original 32-bit guard.
#include "../../pcsx2/x86/EEGuardWords.h"
#include <array>
#include <cassert>
#include <cstring>
#include <random>
#include <iostream>

bool original(const std::uint32_t* expected, const std::uint32_t* actual, unsigned words)
{
	for (unsigned i = 0; i < words; i++)
		if (expected[i] != actual[i]) return false;
	return true;
}
bool paired(const std::uint32_t* expected, const std::uint32_t* actual, unsigned words)
{
	unsigned i = 0;
	for (; i + 1 < words; i += 2)
	{
		std::uint64_t got;
		std::memcpy(&got, actual + i, sizeof(got));
		if (got != PackEEGuardWords(expected[i], expected[i+1])) return false;
	}
	return i == words || expected[i] == actual[i];
}
int main()
{
	static_assert(PackEEGuardWords(0xffffffffu, 0x80000000u) == 0x80000000ffffffffull);
	static_assert(PackEEGuardWords(0, 0xffffffffu) == 0xffffffff00000000ull);
	std::mt19937 rng(23);
	for (unsigned trial = 0; trial < 120000; trial++)
	{
		alignas(16) std::array<std::uint32_t, 129> a{}, b{};
		for (auto& v : a) v = rng();
		b = a;
		const unsigned offset = trial & 1;
		const unsigned words = rng() % 129;
		assert(paired(a.data()+offset, b.data()+offset, words));
		if (words)
		{
			const unsigned changed = offset + rng() % words;
			b[changed] ^= 1u << (rng() % 32);
			assert(!original(a.data()+offset, b.data()+offset, words));
			assert(!paired(a.data()+offset, b.data()+offset, words));
		}
	}
	std::cout << "120000 EE guard pair/tail cases passed\n";
}
