#include "UniversumLib/render/sdl3gpu/Texture.h"
#include "UniversumLib/render/sdl3gpu/Renderer.h"

#include "DRCore2/DRCore2Main.h"

#include <vector>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			Texture::Texture(DHASH id, const char* fileName)
				: view::Texture(id, fileName), mGPUTexture(nullptr)
			{
				// view::Texture keeps no model for file textures, but load() reads the file into it
				if (!mTextureModel) mTextureModel = std::make_shared<model::Texture>();
			}

			Texture::Texture(DRVector2i size, GLenum format)
				: view::Texture(size, format), mGPUTexture(nullptr)
			{
			}

			Texture::~Texture()
			{
				Renderer* renderer = Renderer::getInstance();
				if (mGPUTexture && renderer) SDL_ReleaseGPUTexture(renderer->getDevice(), mGPUTexture);
			}

			void Texture::uploadToGPU()
			{
				Renderer* renderer = Renderer::getInstance();
				if (!renderer || !renderer->isValid()) LOG_ERROR_VOID("no SDL3 GPU renderer");
				if (mGPUTexture) return;
				DRVector2i size = mTextureModel->getSize();
				if (size.x <= 0 || size.y <= 0) LOG_ERROR_VOID("texture without size");
				const u8* pixels = mTextureModel->getPixels();

				SDL_GPUTextureCreateInfo info;
				SDL_zero(info);
				info.type = SDL_GPU_TEXTURETYPE_2D;
				info.format = FORMAT;
				info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
				// without pixels it is a render target, filled by a FrameBuffer
				if (!pixels) info.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
				info.width = size.x;
				info.height = size.y;
				info.layer_count_or_depth = 1;
				info.num_levels = 1;
				SDL_GPUTexture* texture = SDL_CreateGPUTexture(renderer->getDevice(), &info);
				if (!texture) {
					DRLog.writeToLog("SDL_CreateGPUTexture (%s): %s", mTextureName.data(), SDL_GetError());
					LOG_ERROR_VOID("couldn't create texture");
				}

				if (pixels) {
					std::vector<u8> rgba;
					GLenum format = mTextureModel->getFormat();
					if (GL_RGB == format) {
						// SDL GPU has no 24 bit format
						size_t pixelCount = static_cast<size_t>(size.x) * size.y;
						rgba.resize(pixelCount * 4);
						for (size_t i = 0; i < pixelCount; i++) {
							rgba[i * 4] = pixels[i * 3];
							rgba[i * 4 + 1] = pixels[i * 3 + 1];
							rgba[i * 4 + 2] = pixels[i * 3 + 2];
							rgba[i * 4 + 3] = 255;
						}
						pixels = rgba.data();
					}
					else if (GL_RGBA != format) {
						SDL_ReleaseGPUTexture(renderer->getDevice(), texture);
						LOG_ERROR_VOID("texture format not supported, use GL_RGB or GL_RGBA");
					}
					if (!renderer->uploadToTexture(texture, size.x, size.y, pixels)) {
						SDL_ReleaseGPUTexture(renderer->getDevice(), texture);
						LOG_ERROR_VOID("couldn't upload texture");
					}
				}
				mGPUTexture = texture;
				setLoadingState(LoadingStateType::FULLY_LOADED);
			}
		}
	}
}
