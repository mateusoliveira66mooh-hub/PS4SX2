// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
// PS4 (AI-assisted): test the real chunked array against the former index search.
#include "../../pcsx2/x86/BaseblockEx.h"
#include <cassert>
#include <iostream>
#include <random>

int old_search(const BaseBlockArray& a, u32 key)
{
	if (!a.size()) return -1;
	int lo = 0, hi = a.size() - 1;
	while (lo != hi)
	{
		const int mid = (lo + hi + 1) >> 1;
		if (a[mid].startpc > key) hi = mid - 1;
		else lo = mid;
	}
	return lo;
}

int main()
{
	BaseBlockArray a(0);
	std::mt19937 rng(12345);
	assert(a.LastIndex(0) == -1);
	for (unsigned i = 0; i < 85000; i++)
	{
		// Mixed order, including duplicate keys spanning several chunks.
		const u32 key = i < 1500 ? 8192u : (rng() & 0x7ffffcu) + 4;
		auto* block = a.insert(key, i + 1);
		block->size = 1 + rng() % 1024;
	}
	for (unsigned i = 0; i < 3000; i++)
	{
		const u32 key = i % 7 == 0 ? 8192 : rng() & 0xffffffu;
		assert(a.LastIndex(key) == old_search(a, key));
	}
	assert(a.LastIndex(0) == old_search(a, 0));
	assert(a.LastIndex(0xffffffffu) == old_search(a, 0xffffffffu));
	for (unsigned trial = 0; trial < 600; ++trial)
	{
		const int first = rng() % a.size();
		const int last = std::min<int>(a.size(), first + 1 + rng() % 128);
		a.erase(first, last);
		auto* b = a.insert(rng() & 0xffffffu, trial + 1);
		b->size = 1 + rng() % 1024;
		const u32 addr = rng() & 0xffffffu;
		const u32 end = trial % 20 == 0 ? addr - 4 : addr + (rng() & 0xffffu);
		std::vector<uptr> expected, actual;
		auto match = [addr,end](const BASEBLOCKEX& block) {
			const u32 blockend = block.startpc + block.size * 4;
			return (block.startpc >= addr && block.startpc < end) ||
				(block.startpc < addr && blockend > addr);
		};
		for (u32 i = 0; i < a.size(); ++i)
			if (match(a[i])) expected.push_back(a[i].fnptr);
		a.ForEachBefore(std::max(addr, end), [&](const BASEBLOCKEX& block) {
			if (match(block)) actual.push_back(block.fnptr);
		});
		assert(expected == actual);
		assert(a.LastIndex(addr) == old_search(a, addr));
		assert(a.LastIndex(8192) == old_search(a, 8192));
	}
	a.clear();
	assert(a.LastIndex(0) == -1);
	a.ForEachBefore(42, [](const BASEBLOCKEX&) { assert(false); });
	std::cout << "85000 inserts, 4200+ searches and 600 range checks passed\n";
}
