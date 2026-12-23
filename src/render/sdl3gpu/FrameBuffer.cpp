#include "UniversumLib/render/sdl3gpu/FrameBuffer.h"
#include "UniversumLib/render/sdl3gpu/Renderer.h"
#include "UniversumLib/render/sdl3gpu/Texture.h"

#include "DRCore2/DRCore2Main.h"

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			DRReturn FrameBuffer::setup()
			{
				if (!dynamic_cast<Texture*>(mTexture.get())) LOG_ERROR("frame buffer needs a sdl3gpu::Texture", DR_ERROR);
				if (!mTexture->uploadedToGPU()) mTexture->uploadToGPU();
				if (!isReady()) LOG_ERROR("couldn't create frame buffer texture", DR_ERROR);
				bind();
				return DR_OK;
			}

			void FrameBuffer::release()
			{
				Renderer::getInstance()->setRenderTarget(nullptr);
			}

			void FrameBuffer::bind()
			{
				Renderer::getInstance()->setRenderTarget(dynamic_cast<Texture*>(mTexture.get()));
			}

			bool FrameBuffer::isReady()
			{
				return mTexture && mTexture->uploadedToGPU();
			}
		}
	}
}
