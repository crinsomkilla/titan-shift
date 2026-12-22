#pragma once
// Deterministic, single-threaded stand-ins for tests of the game/update
// bridges. Assert lock ordering and simulate contention without threads.
#include <cstdint>
#include <cassert>
using LONG = int32_t;
using DWORD = uint32_t;
using SRWLOCK = int;
#define SRWLOCK_INIT 0
#ifndef __try
#define __try try
#endif
#define __except(condition) catch(...)
static inline void AcquireSRWLockShared(int* l) { assert(!*l); ++*l; }
static inline bool TryAcquireSRWLockShared(int* l) { if (*l) return false; ++*l; return true; }
static inline void ReleaseSRWLockShared(int* l) { assert(*l == 1); --*l; }
static inline void AcquireSRWLockExclusive(int* l) { AcquireSRWLockShared(l); }
static inline bool TryAcquireSRWLockExclusive(int* l) { return TryAcquireSRWLockShared(l); }
static inline void ReleaseSRWLockExclusive(int* l) { ReleaseSRWLockShared(l); }
static inline LONG InterlockedExchange(volatile LONG* p,LONG n) { const LONG prev = *p; *p = n; return prev; }
static inline LONG InterlockedIncrement(volatile LONG* p) { return ++*p; }
static inline LONG InterlockedCompareExchange(volatile LONG* p,LONG n,LONG old) {
    const LONG prev = *p; if (prev == old) *p = n; return prev;
}
using LONG64 = int64_t;
static inline void InterlockedExchange64(volatile LONG64* p, LONG64 n) { *p = n; }
static inline void InterlockedOr64(volatile LONG64* p, LONG64 n) { *p |= n; }
