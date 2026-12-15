#pragma once

#if defined(_MSC_VER)
#define FORCE_INLINE __forceinline

#elif defined(__clang__)
#define FORCE_INLINE inline __attribute__((always_inline))

#elif defined(__GNUC__)
/* GCC / MinGW-w64 (GCC 后端) */
#define FORCE_INLINE inline __attribute__((always_inline))

#elif defined(__INTEL_COMPILER) || defined(__ICC)
#define FORCE_INLINE __forceinline

#else
#define FORCE_INLINE inline
#endif