#include "UniversumLib/render/sdl3gpu/Shader.h"
#include "UniversumLib/render/sdl3gpu/Renderer.h"

#include "DRCore2/DRCore2Main.h"

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			Shader::Shader(const model::ShaderInformation& infos)
				: model::Shader(infos), mGPUShader(nullptr)
			{
			}

			Shader::~Shader()
			{
				Renderer* renderer = Renderer::getInstance();
				if (mGPUShader && renderer) SDL_ReleaseGPUShader(renderer->getDevice(), mGPUShader);
			}

			DRReturn Shader::compileOnGPU()
			{
				Renderer* renderer = Renderer::getInstance();
				if (!renderer || !renderer->isValid()) LOG_ERROR("no SDL3 GPU renderer", DR_ERROR);
				if (mGPUShader) return DR_OK;

				SDL_GPUShaderStage stage;
				if (ShaderType::VERTEX == mType) stage = SDL_GPU_SHADERSTAGE_VERTEX;
				else if (ShaderType::FRAGMENT == mType) stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
				else {
					DRLog.writeToLog("shader: %s", mFileName.data());
					LOG_ERROR("SDL3 GPU supports only vertex and fragment shaders", DR_ERROR);
				}
				if (!reflectSpirv(mShaderSource.data(), mShaderSource.size(), mResources)) {
					DRLog.writeToLog("shader: %s", mFileName.data());
					LOG_ERROR("shader file isn't SPIR-V", DR_ERROR);
				}

				SDL_GPUShaderCreateInfo info;
				SDL_zero(info);
				info.code = reinterpret_cast<const Uint8*>(mShaderSource.data());
				info.code_size = mShaderSource.size();
				info.entrypoint = "main";
				info.format = SDL_GPU_SHADERFORMAT_SPIRV;
				info.stage = stage;
				info.num_samplers = mResources.samplerCount;
				info.num_storage_textures = mResources.storageTextureCount;
				info.num_storage_buffers = mResources.storageBufferCount;
				info.num_uniform_buffers = mResources.uniformBufferCount;
				SDL_GPUShader* shader = SDL_CreateGPUShader(renderer->getDevice(), &info);
				if (!shader) {
					DRLog.writeToLog("SDL_CreateGPUShader (%s): %s", mFileName.data(), SDL_GetError());
					LOG_ERROR("couldn't create shader", DR_ERROR);
				}
				mGPUShader = shader;
				setLoadingState(LoadingStateType::FULLY_LOADED);
				return DR_OK;
			}
		}
	}
}
