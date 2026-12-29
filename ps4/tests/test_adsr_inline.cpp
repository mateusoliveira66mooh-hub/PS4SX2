// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+
// (AI-assisted) Compare the shared PS4 inline envelope step to its prior body.
// The test uses a minimal state matching the production fields used by Calculate.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
using u32 = std::uint32_t;
using s32 = std::int32_t;
using s16 = std::int16_t;
#define pxAssume(cond) assert(cond)
#define __forceinline __attribute__((always_inline, unused))
#define __forceinline_odr __forceinline inline
struct State
{
	static constexpr int PHASE_STOPPED=0, PHASE_ATTACK=1,
		PHASE_DECAY=2, PHASE_SUSTAIN=3, PHASE_RELEASE=4;
	struct CachedADSR { bool Decr, Exp; std::uint8_t Shift; std::int8_t Step; s32 Target; };
	std::array<CachedADSR, 5> CachedPhases{};
	u32 Counter{};
	s32 Value{};
	std::uint8_t Phase{};
};
struct V_ADSR : State { bool Calculate(int); };
struct ReferenceADSR : State { bool Calculate(int); };
#include "../../pcsx2/SPU2/ADSRCalculate.inl"
// Force a real emitted definition in two translation units, as happens in the PS4 build.
using AdsrMethod = bool (V_ADSR::*)(int);
#if defined(ADSR_LINK_PEER)
AdsrMethod GetPeerADSR() { return &V_ADSR::Calculate; }
#else
AdsrMethod GetPeerADSR();
AdsrMethod GetLocalADSR() { return &V_ADSR::Calculate; }
bool ReferenceADSR::Calculate(int /*voiceidx*/)
{
	pxAssume(Phase != PHASE_STOPPED);

	auto& p = CachedPhases.at(Phase);

	// maybe not correct for the "infinite" settings
	u32 counter_inc = 0x8000 >> std::max(0, p.Shift - 11);
	s32 level_inc = p.Step << std::max(0, 11 - p.Shift);

	if (p.Exp)
	{
		if (!p.Decr && Value > 0x6000)
		{
			counter_inc >>= 2;
		}

		if (p.Decr)
		{
			level_inc = (s16)((level_inc * Value) >> 15);
		}
	}

	counter_inc = std::max<u32>(1, counter_inc);
	Counter += counter_inc;

	if (Counter >= 0x8000)
	{
		Counter = 0;
		Value = std::clamp<s32>(Value + level_inc, 0, INT16_MAX);
	}

	// Stay in sustain until key off or silence
	if (Phase == PHASE_SUSTAIN)
	{
		return Value != 0;
	}

	// Check if target is reached to advance phase
	if ((!p.Decr && Value >= p.Target) || (p.Decr && Value <= p.Target))
	{
		Phase++;
	}

	// All phases done, stop the voice
	if (Phase > PHASE_RELEASE)
	{
		return false;
	}

	return true;
}

int main()
{
	assert(GetPeerADSR() == GetLocalADSR());
	std::mt19937 rng(2026);
	for (unsigned trial=0; trial<240000; ++trial)
	{
		State state;
		state.Counter=rng()%0x8000;
		state.Value=rng()%0x8000;
		state.Phase=1+rng()%4;
		for (auto& p : state.CachedPhases)
		{
			p.Decr=(rng()&1)!=0;
			p.Exp=(rng()&1)!=0;
			p.Shift=rng()%32;
			p.Step=p.Decr ? -1-static_cast<int>(rng()%8) : 1+static_cast<int>(rng()%7);
			p.Target=rng()%0x8001;
		}
		V_ADSR actual;
		ReferenceADSR reference;
		static_cast<State&>(actual)=state;
		static_cast<State&>(reference)=state;
		const bool a=actual.Calculate(0);
		const bool b=reference.Calculate(0);
		assert(a==b && actual.Counter==reference.Counter && actual.Value==reference.Value && actual.Phase==reference.Phase);
	}
	std::cout << "240000 ADSR envelope equivalence cases and cross-TU linkage passed\n";
}
#endif
