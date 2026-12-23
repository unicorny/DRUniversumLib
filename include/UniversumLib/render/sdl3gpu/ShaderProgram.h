#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_SHADER_PROGRAM_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_SHADER_PROGRAM_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/model/ShaderProgram.h"
#include "UniversumLib/model/ShaderProgramBinary.h"
#include "UniversumLib/type/GeometrieDataType.h"

#include <SDL3/SDL_gpu.h>

#include <map>
#include <tuple>
#include <vector>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			class Shader;

			/*!
			 * \brief vertex + fragment shader, builds a pipeline per vertex format, primitive type and render target
			 *        and keeps the uniform block data until Geometrie::render() pushes it
			 */
			class UNIVERSUMLIBSDL3GPU_EXPORT ShaderProgram : public model::ShaderProgram
			{
			public:
				ShaderProgram(const char* name, std::vector<model::ShaderPtr> shaders, HASH id);
				virtual ~ShaderProgram();

				//! nothing to do, sdl3gpu::Material binds at draw time
				virtual void bind() const {}
				virtual void unbind() {}

				SDL_GPUGraphicsPipeline* getPipeline(GeometrieDataType vertexFormat, SDL_GPUPrimitiveType primitiveType,
					SDL_GPUTextureFormat colorFormat, SDL_GPUTextureFormat depthFormat);
				//! copy into the uniform block of every stage which has a member called name
				void writeUniform(const std::string& name, const void* data, size_t size);
				void pushUniforms(SDL_GPUCommandBuffer* commandBuffer);
				Uint32 getVertexSamplerCount();
				Uint32 getFragmentSamplerCount();

			protected:
				virtual DRReturn attachShaderToProgam();
				virtual LoadingStateType detectLoadingState();

				std::shared_ptr<Shader> mVertexShader;
				std::shared_ptr<Shader> mFragmentShader;
				//! uniform block data, 0 = vertex, 1 = fragment
				std::vector<Uint8> mUniformData[2];
				std::map<std::tuple<int, int, int, int>, SDL_GPUGraphicsPipeline*> mPipelines;
			};

			//! SDL GPU has no program binaries, so ShaderManager always compiles from the shader files
			class UNIVERSUMLIBSDL3GPU_EXPORT ShaderProgramBinary : public model::ShaderProgamBinary
			{
			public:
				ShaderProgramBinary(const char* fileName) : model::ShaderProgamBinary(fileName) {}
				virtual bool isFileExist() { return false; }
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_SHADER_PROGRAM_H
