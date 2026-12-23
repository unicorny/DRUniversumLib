#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_RENDERER_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_RENDERER_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/controller/BindToRenderer.h"

#include "DRCore2/Foundation/DRColor.h"

#include <SDL3/SDL_gpu.h>

namespace UniLib {
	namespace view {
		class Material;
	}
	namespace render {
		namespace sdl3gpu {
			class Texture;

			/*!
			 * \author Dario Rekowski
			 *
			 * \date 13.12.2026
			 *
			 * \brief BindToRenderer implementation for the SDL3 GPU API
			 *
			 * Shaders must be SPIR-V, so SDL uses its Vulkan backend.
			 * Per frame, from the render thread:
			 * \code
			 * renderer.beginFrame(DRColor(0.0f, 0.0f, 0.2f, 1.0f));
			 * material->bind();
			 * geometrie->render();
			 * renderer.endFrame();
			 * \endcode
			 * SDL GPU needs vertex layout and render target to build a pipeline, so bind() only remembers
			 * the material and everything is bound at draw time in Geometrie::render().
			 * Vertex input location = bit index of GeometrieDataType: VERTICES 0, COLORS 1, NORMALS 2, TEX2D_1..4 3..6.
			 * Destroy all textures, geometries and shaders before the renderer.
			 */
			class UNIVERSUMLIBSDL3GPU_EXPORT Renderer : public controller::BindToRenderer
			{
			public:
				//! \param window will be claimed for the swapchain, nullptr for offscreen rendering only
				Renderer(SDL_Window* window, bool debugMode = false);
				virtual ~Renderer();

				static inline Renderer* getInstance() { return mpInstance; }
				inline bool isValid() const { return mDevice != nullptr; }

				//! \return false if there is no swapchain image (minimized window, offscreen), call endFrame anyway
				bool beginFrame(const DRColor& clearColor);
				//! submit everything recorded since beginFrame
				void endFrame();

				// ------ used by the other sdl3gpu classes ------
				inline SDL_GPUDevice* getDevice() { return mDevice; }
				//! command buffer of the current frame, acquired on demand
				SDL_GPUCommandBuffer* getCommandBuffer();
				//! begins a render pass on the current target if needed, nullptr if there is nothing to render into
				SDL_GPURenderPass* getRenderPass();
				//! \param target nullptr for the swapchain, a texture target is cleared on first use
				void setRenderTarget(Texture* target);
				SDL_GPUTextureFormat getTargetFormat() const;
				SDL_GPUTextureFormat getTargetDepthFormat() const;
				inline void setCurrentMaterial(view::Material* material) { mCurrentMaterial = material; }
				inline view::Material* getCurrentMaterial() { return mCurrentMaterial; }
				inline SDL_GPUSampler* getDefaultSampler() { return mDefaultSampler; }

				//! upload with an own command buffer, so loading threads can call it
				bool uploadToBuffer(SDL_GPUBuffer* buffer, const void* data, Uint32 size);
				bool uploadToTexture(SDL_GPUTexture* texture, Uint32 width, Uint32 height, const void* rgbaPixels);

				// ------ BindToRenderer ------
				virtual view::Material* newMaterial();
				virtual view::TextureMaterial* newTextureMaterial();
				virtual view::MultiTextureMaterial* newMultiTextureMaterial(size_t textureCount);
				virtual view::BlockSector* newBlockSector();
				virtual view::Texture* newTexture(DRVector2i size, GLuint format);
				virtual view::Texture* newTexture(DHASH id, const char* fileName);
				virtual view::Geometrie* newGeometrie(std::shared_ptr<model::geometrie::BaseGeometrie> baseGeometrie);
				virtual view::FrameBuffer* newFrameBuffer(std::shared_ptr<view::Texture> texture);
				virtual view::FrameBuffer* newFrameBuffer();
				virtual model::Shader* newShader(const model::ShaderInformation& infos);
				virtual model::ShaderProgamBinary* newShaderProgamBinary(const char* name);
				virtual model::ShaderProgram* newShaderProgram(const char* name, std::vector<model::ShaderPtr> shaders, HASH id);
				virtual model::ShaderProgram* newShaderProgram(const char* name, std::shared_ptr<model::ShaderProgamBinary> shaderProgramBinary, HASH id);
				virtual model::UniformSet* newUniformSet();

			protected:
				void endRenderPass();
				bool ensureDepthTexture(Uint32 width, Uint32 height);
				bool upload(const void* data, Uint32 size, SDL_GPUBuffer* buffer, SDL_GPUTexture* texture, Uint32 width, Uint32 height);

				static Renderer* mpInstance;
				bool mVideoInitialized;
				SDL_GPUDevice* mDevice;
				SDL_Window* mWindow;
				SDL_GPUSampler* mDefaultSampler;
				SDL_GPUTexture* mDepthTexture;
				Uint32 mDepthWidth;
				Uint32 mDepthHeight;
				SDL_GPUTextureFormat mDepthFormat;

				// current frame
				SDL_GPUCommandBuffer* mCommandBuffer;
				SDL_GPURenderPass* mRenderPass;
				SDL_GPUTexture* mSwapchainTexture;
				Texture* mRenderTarget;
				bool mClearPending;
				bool mTargetClearPending;
				DRColor mClearColor;
				view::Material* mCurrentMaterial;
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_RENDERER_H
