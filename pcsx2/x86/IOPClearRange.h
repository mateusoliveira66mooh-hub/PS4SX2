// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <algorithm>
#include <cstdint>

// (AI-assisted) The existing invalidation predicate excludes addresses >= max_rec.
// Preserve the original 32-bit end arithmetic, but avoid iterating over that no-op tail.
constexpr std::uint32_t IOPClearRangeEnd(std::uint32_t addr, std::uint32_t words, std::uint32_t max_rec)
{
	return std::min(addr + words * 4u, max_rec);
}
