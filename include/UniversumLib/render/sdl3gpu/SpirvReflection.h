#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_SPIRV_REFLECTION_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_SPIRV_REFLECTION_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			//! what SDL_CreateGPUShader needs to know about a shader, plus the uniform block layout
			struct SpirvResources
			{
				uint32_t samplerCount = 0;
				uint32_t storageTextureCount = 0;
				uint32_t storageBufferCount = 0;
				uint32_t uniformBufferCount = 0;
				//! member name -> byte offset inside the uniform block at binding 0
				std::map<std::string, uint32_t> uniformOffsets;
				uint32_t uniformBlockSize = 0;
			};

			/*!
			 * \brief read resource counts and uniform offsets from SPIR-V
			 *
			 * Expects the descriptor set layout SDL_CreateGPUShader documents:
			 * set 0/2 = textures, storage textures, storage buffers (vertex/fragment), set 1/3 = uniform buffers.
			 * Uniform names need debug names in the SPIR-V (don't strip them).
			 * \return false if code isn't valid SPIR-V
			 */
			bool reflectSpirv(const void* code, size_t size, SpirvResources& out);
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_SPIRV_REFLECTION_H
