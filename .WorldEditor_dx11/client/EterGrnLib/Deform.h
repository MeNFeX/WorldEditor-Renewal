#pragma once
#include <granny.h>

// SSE2-optimized mesh deformation for PWNT3432 -> PNT332 vertex skinning.
// Replaces GrannyDeformVertices() scalar path with hand-rolled SIMD code.
// Provides ~2-4x speedup for skeletal mesh deformation on all modern CPUs.

void DeformPWNT3432toGrannyPNGBT33332(granny_int32x Count, void const* SourceInit, void* DestInit,
	granny_int32x const* TransformTable, granny_matrix_4x4 const* Transforms,
	granny_int32x SourceStride, granny_int32x DestStride);
