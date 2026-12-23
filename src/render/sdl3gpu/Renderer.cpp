#include "UniversumLib/render/sdl3gpu/Renderer.h"
#include "UniversumLib/render/sdl3gpu/FrameBuffer.h"
#include "UniversumLib/render/sdl3gpu/Geometrie.h"
#include "UniversumLib/render/sdl3gpu/Material.h"
#include "UniversumLib/render/sdl3gpu/Shader.h"
#include "UniversumLib/render/sdl3gpu/ShaderProgram.h"
#include "UniversumLib/render/sdl3gpu/Texture.h"
#include "UniversumLib/render/sdl3gpu/UniformSet.h"
#include "UniversumLib/view/BlockSector.h"

#include "DRCore2/DRCore2Main.h"

#include <SDL3/SDL_init.h>

#include <cstring>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			Renderer* Renderer::mpInstance = nullptr;

			Renderer::Renderer(SDL_Window* window, bool debugMode/* = false*/)
				: mVideoInitialized(false), mDevice(nullptr), mWindow(nullptr), mDefaultSampler(nullptr),
				mDepthTexture(nullptr), mDepthWidth(0), mDepthHeight(0), mDepthFormat(SDL_GPU_TEXTUREFORMAT_D16_UNORM),
				mCommandBuffer(nullptr), mRenderPass(nullptr), mSwapchainTexture(nullptr), mRenderTarget(nullptr),
				mClearPending(false), mTargetClearPending(false), mClearColor(0.0f), mCurrentMaterial(nullptr)
			{
				if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
					DRLog.writeToLog("SDL_InitSubSystem: %s", SDL_GetError());
					LOG_ERROR_VOID("couldn't init SDL video");
				}
				mVideoInitialized = true;
				// shortcut: SPIR-V only, so SDL picks Vulkan; translate shaders with SDL_shadercross for D3D12/Metal
				mDevice = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, debugMode, nullptr);
				if (!mDevice) {
					DRLog.writeToLog("SDL_CreateGPUDevice: %s", SDL_GetError());
					LOG_ERROR_VOID("couldn't create SDL GPU device");
				}
				if (window) {
					if (!SDL_ClaimWindowForGPUDevice(mDevice, window)) {
						DRLog.writeToLog("SDL_ClaimWindowForGPUDevice: %s", SDL_GetError());
						LOG_ERROR_VOID("couldn't claim window for SDL GPU device");
					}
					mWindow = window;
				}

				SDL_GPUSamplerCreateInfo samplerInfo;
				SDL_zero(samplerInfo);
				samplerInfo.min_filter = SDL_GPU_FILTER_LINEAR;
				samplerInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
				samplerInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
				samplerInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
				samplerInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
				samplerInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
				mDefaultSampler = SDL_CreateGPUSampler(mDevice, &samplerInfo);

				if (SDL_GPUTextureSupportsFormat(mDevice, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
					mDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
				}
				mpInstance = this;
			}

			Renderer::~Renderer()
			{
				if (mDevice) {
					endFrame();
					SDL_WaitForGPUIdle(mDevice);
					if (mDepthTexture) SDL_ReleaseGPUTexture(mDevice, mDepthTexture);
					if (mDefaultSampler) SDL_ReleaseGPUSampler(mDevice, mDefaultSampler);
					if (mWindow) SDL_ReleaseWindowFromGPUDevice(mDevice, mWindow);
					SDL_DestroyGPUDevice(mDevice);
					mDevice = nullptr;
				}
				if (mVideoInitialized) SDL_QuitSubSystem(SDL_INIT_VIDEO);
				if (mpInstance == this) mpInstance = nullptr;
			}

			bool Renderer::beginFrame(const DRColor& clearColor)
			{
				if (!mDevice) return false;
				// submit offscreen work recorded outside of a frame
				endFrame();
				mCommandBuffer = SDL_AcquireGPUCommandBuffer(mDevice);
				if (!mCommandBuffer) {
					DRLog.writeToLog("SDL_AcquireGPUCommandBuffer: %s", SDL_GetError());
					LOG_ERROR("couldn't acquire command buffer", false);
				}
				mClearColor = clearColor;
				mClearPending = true;
				if (!mWindow) return false;

				Uint32 width = 0, height = 0;
				if (!SDL_WaitAndAcquireGPUSwapchainTexture(mCommandBuffer, mWindow, &mSwapchainTexture, &width, &height)) {
					DRLog.writeToLog("SDL_WaitAndAcquireGPUSwapchainTexture: %s", SDL_GetError());
					LOG_ERROR("couldn't acquire swapchain texture", false);
				}
				if (!mSwapchainTexture) return false;
				return ensureDepthTexture(width, height);
			}

			void Renderer::endFrame()
			{
				if (!mCommandBuffer) return;
				// clear the swapchain even if nothing was rendered into it
				if (mSwapchainTexture && mClearPending) {
					setRenderTarget(nullptr);
					getRenderPass();
				}
				endRenderPass();
				if (!SDL_SubmitGPUCommandBuffer(mCommandBuffer)) {
					DRLog.writeToLog("SDL_SubmitGPUCommandBuffer: %s", SDL_GetError());
					LOG_WARNING("couldn't submit command buffer");
				}
				mCommandBuffer = nullptr;
				mSwapchainTexture = nullptr;
				mRenderTarget = nullptr;
				mCurrentMaterial = nullptr;
			}

			SDL_GPUCommandBuffer* Renderer::getCommandBuffer()
			{
				if (!mCommandBuffer && mDevice) {
					mCommandBuffer = SDL_AcquireGPUCommandBuffer(mDevice);
				}
				return mCommandBuffer;
			}

			SDL_GPURenderPass* Renderer::getRenderPass()
			{
				if (mRenderPass) return mRenderPass;
				SDL_GPUCommandBuffer* commandBuffer = getCommandBuffer();
				if (!commandBuffer) return nullptr;

				SDL_GPUColorTargetInfo color;
				SDL_zero(color);
				color.store_op = SDL_GPU_STOREOP_STORE;
				if (mRenderTarget) {
					color.texture = mRenderTarget->getGPUTexture();
					if (!color.texture) return nullptr;
					color.load_op = mTargetClearPending ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
					mTargetClearPending = false;
					mRenderPass = SDL_BeginGPURenderPass(commandBuffer, &color, 1, nullptr);
					return mRenderPass;
				}
				if (!mSwapchainTexture) return nullptr;
				color.texture = mSwapchainTexture;
				color.load_op = mClearPending ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
				color.clear_color.r = mClearColor.r;
				color.clear_color.g = mClearColor.g;
				color.clear_color.b = mClearColor.b;
				color.clear_color.a = mClearColor.a;

				SDL_GPUDepthStencilTargetInfo depth;
				SDL_zero(depth);
				depth.texture = mDepthTexture;
				depth.clear_depth = 1.0f;
				depth.load_op = mClearPending ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
				depth.store_op = SDL_GPU_STOREOP_STORE;
				depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
				depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
				mClearPending = false;
				mRenderPass = SDL_BeginGPURenderPass(commandBuffer, &color, 1, &depth);
				return mRenderPass;
			}

			void Renderer::setRenderTarget(Texture* target)
			{
				if (target == mRenderTarget) return;
				endRenderPass();
				mRenderTarget = target;
				mTargetClearPending = target != nullptr;
			}

			SDL_GPUTextureFormat Renderer::getTargetFormat() const
			{
				if (mRenderTarget) return Texture::FORMAT;
				if (mWindow) return SDL_GetGPUSwapchainTextureFormat(mDevice, mWindow);
				return SDL_GPU_TEXTUREFORMAT_INVALID;
			}

			SDL_GPUTextureFormat Renderer::getTargetDepthFormat() const
			{
				if (mRenderTarget || !mDepthTexture) return SDL_GPU_TEXTUREFORMAT_INVALID;
				return mDepthFormat;
			}

			void Renderer::endRenderPass()
			{
				if (mRenderPass) {
					SDL_EndGPURenderPass(mRenderPass);
					mRenderPass = nullptr;
				}
			}

			bool Renderer::ensureDepthTexture(Uint32 width, Uint32 height)
			{
				if (mDepthTexture && mDepthWidth == width && mDepthHeight == height) return true;
				if (mDepthTexture) SDL_ReleaseGPUTexture(mDevice, mDepthTexture);
				SDL_GPUTextureCreateInfo info;
				SDL_zero(info);
				info.type = SDL_GPU_TEXTURETYPE_2D;
				info.format = mDepthFormat;
				info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
				info.width = width;
				info.height = height;
				info.layer_count_or_depth = 1;
				info.num_levels = 1;
				mDepthTexture = SDL_CreateGPUTexture(mDevice, &info);
				if (!mDepthTexture) {
					DRLog.writeToLog("SDL_CreateGPUTexture (depth): %s", SDL_GetError());
					LOG_ERROR("couldn't create depth texture", false);
				}
				mDepthWidth = width;
				mDepthHeight = height;
				return true;
			}

			bool Renderer::uploadToBuffer(SDL_GPUBuffer* buffer, const void* data, Uint32 size)
			{
				return upload(data, size, buffer, nullptr, 0, 0);
			}

			bool Renderer::uploadToTexture(SDL_GPUTexture* texture, Uint32 width, Uint32 height, const void* rgbaPixels)
			{
				return upload(rgbaPixels, width * height * 4, nullptr, texture, width, height);
			}

			bool Renderer::upload(const void* data, Uint32 size, SDL_GPUBuffer* buffer, SDL_GPUTexture* texture, Uint32 width, Uint32 height)
			{
				if (!mDevice || !data || !size) return false;
				SDL_GPUTransferBufferCreateInfo transferInfo;
				SDL_zero(transferInfo);
				transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
				transferInfo.size = size;
				SDL_GPUTransferBuffer* transferBuffer = SDL_CreateGPUTransferBuffer(mDevice, &transferInfo);
				if (!transferBuffer) {
					DRLog.writeToLog("SDL_CreateGPUTransferBuffer: %s", SDL_GetError());
					LOG_ERROR("couldn't create transfer buffer", false);
				}
				void* mapped = SDL_MapGPUTransferBuffer(mDevice, transferBuffer, false);
				if (!mapped) {
					SDL_ReleaseGPUTransferBuffer(mDevice, transferBuffer);
					LOG_ERROR("couldn't map transfer buffer", false);
				}
				memcpy(mapped, data, size);
				SDL_UnmapGPUTransferBuffer(mDevice, transferBuffer);

				SDL_GPUCommandBuffer* commandBuffer = SDL_AcquireGPUCommandBuffer(mDevice);
				if (!commandBuffer) {
					SDL_ReleaseGPUTransferBuffer(mDevice, transferBuffer);
					LOG_ERROR("couldn't acquire command buffer for upload", false);
				}
				SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(commandBuffer);
				if (buffer) {
					SDL_GPUTransferBufferLocation source;
					SDL_zero(source);
					source.transfer_buffer = transferBuffer;
					SDL_GPUBufferRegion destination;
					SDL_zero(destination);
					destination.buffer = buffer;
					destination.size = size;
					SDL_UploadToGPUBuffer(copyPass, &source, &destination, false);
				}
				else {
					SDL_GPUTextureTransferInfo source;
					SDL_zero(source);
					source.transfer_buffer = transferBuffer;
					SDL_GPUTextureRegion destination;
					SDL_zero(destination);
					destination.texture = texture;
					destination.w = width;
					destination.h = height;
					destination.d = 1;
					SDL_UploadToGPUTexture(copyPass, &source, &destination, false);
				}
				SDL_EndGPUCopyPass(copyPass);
				bool submitted = SDL_SubmitGPUCommandBuffer(commandBuffer);
				// SDL keeps the transfer buffer alive until the upload is done
				SDL_ReleaseGPUTransferBuffer(mDevice, transferBuffer);
				if (!submitted) {
					DRLog.writeToLog("SDL_SubmitGPUCommandBuffer (upload): %s", SDL_GetError());
					LOG_ERROR("couldn't submit upload", false);
				}
				return true;
			}

			// ------ BindToRenderer ------
			view::Material* Renderer::newMaterial() { return new Material; }
			view::TextureMaterial* Renderer::newTextureMaterial() { return new TextureMaterial; }
			view::MultiTextureMaterial* Renderer::newMultiTextureMaterial(size_t textureCount) { return new MultiTextureMaterial(textureCount); }
			view::BlockSector* Renderer::newBlockSector() { return new view::BlockSector(); }
			view::Texture* Renderer::newTexture(DRVector2i size, GLuint format) { return new Texture(size, format); }
			view::Texture* Renderer::newTexture(DHASH id, const char* fileName) { return new Texture(id, fileName); }
			view::Geometrie* Renderer::newGeometrie(std::shared_ptr<model::geometrie::BaseGeometrie> baseGeometrie) { return new Geometrie(baseGeometrie); }
			view::FrameBuffer* Renderer::newFrameBuffer(std::shared_ptr<view::Texture> texture) { return new FrameBuffer(texture); }
			view::FrameBuffer* Renderer::newFrameBuffer() { return new FrameBuffer(); }
			model::Shader* Renderer::newShader(const model::ShaderInformation& infos) { return new Shader(infos); }
			model::ShaderProgamBinary* Renderer::newShaderProgamBinary(const char* name) { return new ShaderProgramBinary(name); }
			model::ShaderProgram* Renderer::newShaderProgram(const char* name, std::vector<model::ShaderPtr> shaders, HASH id)
			{
				return new ShaderProgram(name, std::move(shaders), id);
			}
			model::ShaderProgram* Renderer::newShaderProgram(const char* name, std::shared_ptr<model::ShaderProgamBinary> shaderProgramBinary, HASH id)
			{
				LOG_ERROR("SDL3 GPU has no shader program binaries", nullptr);
			}
			model::UniformSet* Renderer::newUniformSet() { return new UniformSet; }
		}
	}
}
