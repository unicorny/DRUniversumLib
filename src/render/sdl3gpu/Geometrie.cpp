#include "UniversumLib/render/sdl3gpu/Geometrie.h"
#include "UniversumLib/render/sdl3gpu/Material.h"
#include "UniversumLib/render/sdl3gpu/Renderer.h"
#include "UniversumLib/render/sdl3gpu/ShaderProgram.h"
#include "UniversumLib/model/geometrie/BaseGeometrie.h"

#include "DRCore2/DRCore2Main.h"

#include <numeric>
#include <vector>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			Geometrie::Geometrie(model::geometrie::BaseGeometriePtr baseGeometrie)
				: view::Geometrie(baseGeometrie), mVertexBuffer(nullptr), mIndexBuffer(nullptr),
				mVertexCount(0), mIndexCount(0), mVertexFormat(GeometrieDataType::NONE), mPrimitiveType(SDL_GPU_PRIMITIVETYPE_TRIANGLELIST)
			{
			}

			Geometrie::~Geometrie()
			{
				Renderer* renderer = Renderer::getInstance();
				if (!renderer) return;
				if (mVertexBuffer) SDL_ReleaseGPUBuffer(renderer->getDevice(), mVertexBuffer);
				if (mIndexBuffer) SDL_ReleaseGPUBuffer(renderer->getDevice(), mIndexBuffer);
			}

			LoadingStateType Geometrie::detectLoadingState()
			{
				if (mVertexBuffer) return LoadingStateType::FULLY_LOADED;
				if (mGeometrieModel) return LoadingStateType::HAS_INFORMATIONS;
				return LoadingStateType::EMPTY;
			}

			DRReturn Geometrie::load(LoadingStateType target)
			{
				if (target != LoadingStateType::GPU_DATA_READY) LOG_ERROR("sdl3gpu::Geometrie can only load onto the gpu", DR_ERROR);
				return uploadToGPU();
			}

			DRReturn Geometrie::uploadToGPU()
			{
				Renderer* renderer = Renderer::getInstance();
				if (!renderer || !renderer->isValid()) LOG_ERROR("no SDL3 GPU renderer", DR_ERROR);
				if (mVertexBuffer) return DR_OK;
				auto model = mGeometrieModel;
				if (!model || !model->getVertices()) LOG_ERROR("geometrie has no vertices, call BaseGeometrie::copyToFastAccess first", DR_ERROR);

				Uint32 vertexCount = model->getVertexCount();
				GeometrieRenderMode mode = model->getRenderMode();
				std::vector<Uint32> indices(model->getIndices(), model->getIndices() + model->getIndexCount());
				if (indices.empty() && (GeometrieRenderMode::TRIANGLE_FAN == mode || GeometrieRenderMode::LINE_LOOP == mode)) {
					indices.resize(vertexCount);
					std::iota(indices.begin(), indices.end(), 0);
				}
				if (GeometrieRenderMode::TRIANGLE_FAN == mode) {
					std::vector<Uint32> list;
					for (size_t i = 1; i + 1 < indices.size(); i++) {
						list.insert(list.end(), { indices[0], indices[i], indices[i + 1] });
					}
					indices.swap(list);
				}
				else if (GeometrieRenderMode::LINE_LOOP == mode) {
					std::vector<Uint32> list;
					for (size_t i = 0; i < indices.size(); i++) {
						list.insert(list.end(), { indices[i], indices[(i + 1) % indices.size()] });
					}
					indices.swap(list);
				}

				SDL_GPUDevice* device = renderer->getDevice();
				SDL_GPUBufferCreateInfo info;
				SDL_zero(info);
				info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
				info.size = vertexCount * model->getVertexSize() * sizeof(float);
				SDL_GPUBuffer* vertexBuffer = SDL_CreateGPUBuffer(device, &info);
				if (!vertexBuffer || !renderer->uploadToBuffer(vertexBuffer, model->getVertices(), info.size)) {
					DRLog.writeToLog("vertex buffer: %s", SDL_GetError());
					if (vertexBuffer) SDL_ReleaseGPUBuffer(device, vertexBuffer);
					LOG_ERROR("couldn't upload vertices", DR_ERROR);
				}
				SDL_GPUBuffer* indexBuffer = nullptr;
				if (!indices.empty()) {
					info.usage = SDL_GPU_BUFFERUSAGE_INDEX;
					info.size = static_cast<Uint32>(indices.size() * sizeof(Uint32));
					indexBuffer = SDL_CreateGPUBuffer(device, &info);
					if (!indexBuffer || !renderer->uploadToBuffer(indexBuffer, indices.data(), info.size)) {
						DRLog.writeToLog("index buffer: %s", SDL_GetError());
						if (indexBuffer) SDL_ReleaseGPUBuffer(device, indexBuffer);
						SDL_ReleaseGPUBuffer(device, vertexBuffer);
						LOG_ERROR("couldn't upload indices", DR_ERROR);
					}
				}

				switch (mode) {
				case GeometrieRenderMode::POINTS: mPrimitiveType = SDL_GPU_PRIMITIVETYPE_POINTLIST; break;
				case GeometrieRenderMode::LINES:
				case GeometrieRenderMode::LINE_LOOP: mPrimitiveType = SDL_GPU_PRIMITIVETYPE_LINELIST; break;
				case GeometrieRenderMode::LINE_STRIP: mPrimitiveType = SDL_GPU_PRIMITIVETYPE_LINESTRIP; break;
				case GeometrieRenderMode::TRIANGLE_STRIP: mPrimitiveType = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP; break;
				default: mPrimitiveType = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
				}
				mVertexFormat = model->getFormatFlags();
				mVertexCount = vertexCount;
				mIndexCount = static_cast<Uint32>(indices.size());
				mIndexBuffer = indexBuffer;
				mVertexBuffer = vertexBuffer;
				// last, render() checks the state from other threads
				setLoadingState(LoadingStateType::FULLY_LOADED);
				return DR_OK;
			}

			DRReturn Geometrie::render()
			{
				if (checkLoadingState() != LoadingStateType::FULLY_LOADED) return DR_NOT_ERROR;
				Renderer* renderer = Renderer::getInstance();
				view::Material* material = renderer->getCurrentMaterial();
				if (!material) LOG_ERROR("bind a material before rendering a geometrie", DR_ERROR);
				auto program = std::dynamic_pointer_cast<ShaderProgram>(material->getShaderProgram());
				if (!program || program->checkLoadingState() != LoadingStateType::FULLY_LOADED) return DR_NOT_ERROR;
				SDL_GPURenderPass* pass = renderer->getRenderPass();
				if (!pass) return DR_NOT_ERROR;

				SDL_GPUGraphicsPipeline* pipeline = program->getPipeline(mVertexFormat, mPrimitiveType, renderer->getTargetFormat(), renderer->getTargetDepthFormat());
				if (!pipeline) LOG_ERROR("couldn't create pipeline", DR_ERROR);
				SDL_BindGPUGraphicsPipeline(pass, pipeline);
				// textures not uploaded yet
				if (!bindMaterial(material, *program, renderer->getCommandBuffer(), pass)) return DR_NOT_ERROR;

				SDL_GPUBufferBinding vertexBinding;
				SDL_zero(vertexBinding);
				vertexBinding.buffer = mVertexBuffer;
				SDL_BindGPUVertexBuffers(pass, 0, &vertexBinding, 1);
				if (mIndexBuffer) {
					SDL_GPUBufferBinding indexBinding;
					SDL_zero(indexBinding);
					indexBinding.buffer = mIndexBuffer;
					SDL_BindGPUIndexBuffer(pass, &indexBinding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
					SDL_DrawGPUIndexedPrimitives(pass, mIndexCount, 1, 0, 0, 0);
				}
				else {
					SDL_DrawGPUPrimitives(pass, mVertexCount, 1, 0, 0);
				}
				return DR_OK;
			}
		}
	}
}
