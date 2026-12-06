#pragma once
// Data the HLE audio code writes. With the PSP Media Engine running the audio task, the two
// CPUs' data caches are not coherent: a 64-byte cache line holding both audio state and
// main-CPU data would be written back by one CPU over the other's newer bytes. Everything the
// audio task writes is therefore wrapped in AudioMEPadded (64-byte aligned, size a multiple of
// 64) and kept in its own section "audiome", and RDRAM is accessed through gAudioRdram
// (uncached on the ME). Each wrapped variable is reached through a macro of its old name.
#include "Base/Types.h"
#include <cstdint>

template <typename T> struct alignas(64) AudioMEPadded { T v; };

#if defined(DAEDALUS_PSP) && defined(DAEDALUS_PSP_USE_ME)
#define AUDIO_ME_SHARED __attribute__((section("audiome")))
// The linker defines these for the orphan section "audiome".
extern "C" char __start_audiome[], __stop_audiome[];
inline bool AudioME_SectionIsolated()
{
  return (((uintptr_t)__start_audiome | (uintptr_t)__stop_audiome) & 63) == 0;
}
#else
#define AUDIO_ME_SHARED
#endif

// Base the audio HLE uses for RDRAM: g_pu8RamBase normally, its uncached mirror on the ME.
extern AudioMEPadded<u8 *> gAudioRdram_me;
#define gAudioRdram (gAudioRdram_me.v)

// ABI variant flags (ABI2.cpp)
extern AudioMEPadded<bool> isMKABI_me, isZeldaABI_me;
#define isMKABI (isMKABI_me.v)
#define isZeldaABI (isZeldaABI_me.v)

#ifdef DAEDALUS_AUTOLOAD
// Test harness: audio ucode signature words and the alist opcodes seen (HLEMain.cpp)
extern AudioMEPadded<u32[3]> gAutoloadAudioSig_me;
extern AudioMEPadded<u32> gAutoloadAudioOps_me;
#define gAutoloadAudioSig (gAutoloadAudioSig_me.v)
#define gAutoloadAudioOps (gAutoloadAudioOps_me.v)
#endif
