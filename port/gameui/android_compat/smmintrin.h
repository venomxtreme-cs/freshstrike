/*
 * Android (ARM) shim for SDK headers that unconditionally include x86 SIMD
 * intrinsic headers (engine/osconfig.h includes xmmintrin.h/smmintrin.h).
 * Nothing in the code paths we build uses the intrinsics, so the header is
 * intentionally empty on non-x86 targets.
 */
#ifndef FRESHSTRIKE_ANDROID_SMMINTRIN_SHIM_H
#define FRESHSTRIKE_ANDROID_SMMINTRIN_SHIM_H
#endif
