// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
#pragma once
#include <cstdint>

// (AI-assisted) Exact little-endian pair used by the PS4 EE manual block guard.
constexpr std::uint64_t PackEEGuardWords(std::uint32_t low, std::uint32_t high)
{
	return static_cast<std::uint64_t>(low) | (static_cast<std::uint64_t>(high) << 32);
}
