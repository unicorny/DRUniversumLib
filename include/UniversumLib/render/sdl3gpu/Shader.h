#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_SHADER_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_SHADER_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/render/sdl3gpu/SpirvReflection.h"
#include "UniversumLib/model/Shader.h"

#include <SDL3/SDL_gpu.h>

#include <atomic>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			/*!
			 * \brief vertex or fragment shader from a SPIR-V file, entry point "main"
			 *
			 * Compile GLSL with "glslangValidator -V" or "glslc", use the descriptor sets
			 * documented at SDL_CreateGPUShader (uniforms: set 1 vertex, set 3 fragment).
			 */
			class UNIVERSUMLIBSDL3GPU_EXPORT Shader : public model::Shader
			{
			public:
				Shader(const model::ShaderInformation& infos);
				virtual ~Shader();

				virtual DRReturn compileOnGPU();
				virtual bool parsedOnGPU() { return mGPUShader != nullptr; }

				inline SDL_GPUShader* getGPUShader() { return mGPUShader; }
				inline ShaderType getType() const { return mType; }
				inline const SpirvResources& getResources() const { return mResources; }
			protected:
				std::atomic<SDL_GPUShader*> mGPUShader;
				SpirvResources mResources;
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_SHADER_H
