// checks the SPIR-V reflection against the precompiled test shaders of SDL (dependencies/SDL/test)
#include "UniversumLib/render/sdl3gpu/SpirvReflection.h"

#include "testgpu/cube.frag.spv.h"
#include "testgpu/cube.vert.spv.h"
#include "testgpu/overlay.frag.spv.h"
#include "testgpurender_effects_CRT.frag.spv.h"

#include <cstdio>

using namespace UniLib::render::sdl3gpu;

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

int main()
{
	SpirvResources resources;

	// cbuffer UBO : register(b0, space1) { float4x4 ModelViewProj; };
	CHECK(reflectSpirv(cube_vert_spv, cube_vert_spv_len, resources));
	CHECK(resources.uniformBufferCount == 1);
	CHECK(resources.samplerCount == 0);
	CHECK(resources.uniformOffsets.count("ModelViewProj") == 1 && resources.uniformOffsets["ModelViewProj"] == 0);
	CHECK(resources.uniformBlockSize == 64);

	CHECK(reflectSpirv(cube_frag_spv, cube_frag_spv_len, resources));
	CHECK(resources.uniformBufferCount == 0 && resources.samplerCount == 0 && resources.uniformBlockSize == 0);

	// Texture2D t0 + SamplerState s0 in space2 count as one sampler
	CHECK(reflectSpirv(overlay_frag_spv, overlay_frag_spv_len, resources));
	CHECK(resources.samplerCount == 1 && resources.uniformBufferCount == 0);

	// texture + sampler in space2, cbuffer Context : register(b0, space3) { float2 resolution; };
	CHECK(reflectSpirv(testgpurender_effects_CRT_frag_spv, testgpurender_effects_CRT_frag_spv_len, resources));
	CHECK(resources.samplerCount == 1);
	CHECK(resources.uniformBufferCount == 1);
	CHECK(resources.uniformOffsets.count("resolution") == 1 && resources.uniformOffsets["resolution"] == 0);
	CHECK(resources.uniformBlockSize == 8);

	// invalid input
	CHECK(!reflectSpirv("not spirv", 9, resources));
	CHECK(!reflectSpirv(cube_vert_spv, 24, resources)); // instruction cut off
	CHECK(!reflectSpirv(nullptr, 0, resources));

	if (failures) {
		printf("%d SPIR-V reflection checks failed\n", failures);
		return 1;
	}
	printf("all SPIR-V reflection checks passed\n");
	return 0;
}
