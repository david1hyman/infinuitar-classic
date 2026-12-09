/*
 *  DenormalGuard.h
 *  INFINUITAR Classic
 *
 *  Flushes denormals to zero for the lifetime of the object, then restores the previous
 *  floating-point mode (fix 11). x86_64: MXCSR FTZ | DAZ. arm64: FPCR.FZ. Elsewhere: no-op.
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace classic {

class ScopedFlushDenormals
{
public:
	ScopedFlushDenormals()
	{
#if defined(__x86_64__) || defined(_M_X64)
		saved = _mm_getcsr();
		_mm_setcsr(saved | 0x8040u);	// FTZ (bit 15) | DAZ (bit 6)
#elif defined(__aarch64__)
		uint64_t fpcr;
		__asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
		saved = fpcr;
		fpcr |= (uint64_t(1) << 24);	// FZ
		__asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr));
#endif
	}

	~ScopedFlushDenormals()
	{
#if defined(__x86_64__) || defined(_M_X64)
		_mm_setcsr(saved);
#elif defined(__aarch64__)
		uint64_t fpcr = saved;
		__asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr));
#endif
	}

	ScopedFlushDenormals(const ScopedFlushDenormals&) = delete;
	ScopedFlushDenormals& operator=(const ScopedFlushDenormals&) = delete;

private:
#if defined(__x86_64__) || defined(_M_X64)
	unsigned int saved = 0;
#else
	uint64_t saved = 0;
#endif
};

} // namespace classic
