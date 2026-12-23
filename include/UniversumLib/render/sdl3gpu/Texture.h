#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_TEXTURE_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_TEXTURE_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/view/Texture.h"

#include <SDL3/SDL_gpu.h>

#include <atomic>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			//! RGBA8 texture, created without pixel data it is a render target for FrameBuffer
			class UNIVERSUMLIBSDL3GPU_EXPORT Texture : public view::Texture
			{
			public:
				Texture(DHASH id, const char* fileName);
				Texture(DRVector2i size, GLenum format);
				virtual ~Texture();

				virtual void uploadToGPU();
				virtual bool uploadedToGPU() { return mGPUTexture != nullptr; }
				//! textures are bound by the material at draw time
				virtual void bind() {}
				//! shortcut: SDL GPU has no GL ids, use getGPUTexture()
				virtual GLuint getTextureId() { return 0; }

				inline SDL_GPUTexture* getGPUTexture() { return mGPUTexture; }

				static const SDL_GPUTextureFormat FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
			protected:
				std::atomic<SDL_GPUTexture*> mGPUTexture;
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_TEXTURE_H
