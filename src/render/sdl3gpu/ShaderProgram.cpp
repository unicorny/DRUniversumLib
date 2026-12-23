#include "UniversumLib/render/sdl3gpu/ShaderProgram.h"
#include "UniversumLib/render/sdl3gpu/Renderer.h"
#include "UniversumLib/render/sdl3gpu/Shader.h"

#include "DRCore2/DRCore2Main.h"

#include <algorithm>
#include <cstring>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			ShaderProgram::ShaderProgram(const char* name, std::vector<model::ShaderPtr> shaders, HASH id)
				: model::ShaderProgram(name, std::move(shaders), id)
			{
			}

			ShaderProgram::~ShaderProgram()
			{
				Renderer* renderer = Renderer::getInstance();
				if (!renderer) return;
				for (auto& it : mPipelines) {
					SDL_ReleaseGPUGraphicsPipeline(renderer->getDevice(), it.second);
				}
			}

			DRReturn ShaderProgram::attachShaderToProgam()
			{
				UNIQUE_LOCK;
				for (auto& shader : mShaders) {
					auto sdlShader = std::dynamic_pointer_cast<Shader>(shader);
					if (!sdlShader || !sdlShader->getGPUShader()) LOG_ERROR("shader isn't compiled", DR_ERROR);
					if (ShaderType::VERTEX == sdlShader->getType()) mVertexShader = sdlShader;
					else if (ShaderType::FRAGMENT == sdlShader->getType()) mFragmentShader = sdlShader;
				}
				if (!mVertexShader || !mFragmentShader) {
					DRLog.writeToLog("shader program: %s", mName.data());
					LOG_ERROR("SDL3 GPU needs a vertex and a fragment shader", DR_ERROR);
				}
				mUniformData[0].assign(mVertexShader->getResources().uniformBlockSize, 0);
				mUniformData[1].assign(mFragmentShader->getResources().uniformBlockSize, 0);
				setLoadingState(LoadingStateType::FULLY_LOADED);
				return DR_OK;
			}

			LoadingStateType ShaderProgram::detectLoadingState()
			{
				UNIQUE_LOCK;
				if (mVertexShader && mFragmentShader) return LoadingStateType::FULLY_LOADED;
				return mShaders.empty() ? LoadingStateType::EMPTY : LoadingStateType::HAS_INFORMATIONS;
			}

			SDL_GPUGraphicsPipeline* ShaderProgram::getPipeline(GeometrieDataType vertexFormat, SDL_GPUPrimitiveType primitiveType,
				SDL_GPUTextureFormat colorFormat, SDL_GPUTextureFormat depthFormat)
			{
				UNIQUE_LOCK;
				if (!mVertexShader || !mFragmentShader) return nullptr;
				auto key = std::make_tuple(static_cast<int>(vertexFormat), static_cast<int>(primitiveType), static_cast<int>(colorFormat), static_cast<int>(depthFormat));
				auto it = mPipelines.find(key);
				if (it != mPipelines.end()) return it->second;

				// same order as BaseGeometrie::copyToFastAccess, location = bit index of the data type
				SDL_GPUVertexAttribute attributes[7];
				Uint32 attributeCount = 0;
				Uint32 offset = 0;
				for (Uint32 location = 0; location < 7; location++) {
					int type = 1 << location;
					if (!(static_cast<int>(vertexFormat) & type)) continue;
					Uint32 components = 3;
					if (type & static_cast<int>(GeometrieDataType::VECTOR2D)) components = 2;
					else if (type & static_cast<int>(GeometrieDataType::VECTOR4D)) components = 4;
					SDL_GPUVertexAttribute& attribute = attributes[attributeCount++];
					attribute.location = location;
					attribute.buffer_slot = 0;
					attribute.format = 2 == components ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2
						: (3 == components ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4);
					attribute.offset = offset;
					offset += components * sizeof(float);
				}
				SDL_GPUVertexBufferDescription vertexBuffer;
				SDL_zero(vertexBuffer);
				vertexBuffer.pitch = offset;
				vertexBuffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

				SDL_GPUColorTargetDescription colorTarget;
				SDL_zero(colorTarget);
				colorTarget.format = colorFormat;

				SDL_GPUGraphicsPipelineCreateInfo info;
				SDL_zero(info);
				info.vertex_shader = mVertexShader->getGPUShader();
				info.fragment_shader = mFragmentShader->getGPUShader();
				info.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
				info.vertex_input_state.num_vertex_buffers = 1;
				info.vertex_input_state.vertex_attributes = attributes;
				info.vertex_input_state.num_vertex_attributes = attributeCount;
				info.primitive_type = primitiveType;
				info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
				info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
				info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
				info.target_info.color_target_descriptions = &colorTarget;
				info.target_info.num_color_targets = 1;
				if (depthFormat != SDL_GPU_TEXTUREFORMAT_INVALID) {
					info.target_info.has_depth_stencil_target = true;
					info.target_info.depth_stencil_format = depthFormat;
					info.depth_stencil_state.enable_depth_test = true;
					info.depth_stencil_state.enable_depth_write = true;
					info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
				}
				SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(Renderer::getInstance()->getDevice(), &info);
				if (!pipeline) {
					DRLog.writeToLog("SDL_CreateGPUGraphicsPipeline (%s): %s", mName.data(), SDL_GetError());
					LOG_ERROR("couldn't create pipeline", nullptr);
				}
				mPipelines[key] = pipeline;
				return pipeline;
			}

			void ShaderProgram::writeUniform(const std::string& name, const void* data, size_t size)
			{
				UNIQUE_LOCK;
				const std::shared_ptr<Shader> shaders[2] = { mVertexShader, mFragmentShader };
				for (int stage = 0; stage < 2; stage++) {
					if (!shaders[stage]) continue;
					const auto& offsets = shaders[stage]->getResources().uniformOffsets;
					auto offset = offsets.find(name);
					std::vector<Uint8>& block = mUniformData[stage];
					if (offset == offsets.end() || offset->second >= block.size()) continue;
					memcpy(block.data() + offset->second, data, std::min(size, block.size() - offset->second));
				}
			}

			void ShaderProgram::pushUniforms(SDL_GPUCommandBuffer* commandBuffer)
			{
				UNIQUE_LOCK;
				if (!mUniformData[0].empty()) SDL_PushGPUVertexUniformData(commandBuffer, 0, mUniformData[0].data(), static_cast<Uint32>(mUniformData[0].size()));
				if (!mUniformData[1].empty()) SDL_PushGPUFragmentUniformData(commandBuffer, 0, mUniformData[1].data(), static_cast<Uint32>(mUniformData[1].size()));
			}

			Uint32 ShaderProgram::getVertexSamplerCount()
			{
				UNIQUE_LOCK;
				return mVertexShader ? mVertexShader->getResources().samplerCount : 0;
			}

			Uint32 ShaderProgram::getFragmentSamplerCount()
			{
				UNIQUE_LOCK;
				return mFragmentShader ? mFragmentShader->getResources().samplerCount : 0;
			}
		}
	}
}
