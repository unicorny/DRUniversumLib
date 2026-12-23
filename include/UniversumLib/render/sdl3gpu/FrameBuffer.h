#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_FRAME_BUFFER_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_FRAME_BUFFER_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/view/FrameBuffer.h"

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			//! render into a sdl3gpu::Texture created without pixels, release() switches back to the swapchain
			class UNIVERSUMLIBSDL3GPU_EXPORT FrameBuffer : public view::FrameBuffer
			{
			public:
				FrameBuffer(view::TexturePtr texture) : view::FrameBuffer(texture) {}
				FrameBuffer() {}

				//! upload the target texture if needed and bind
				virtual DRReturn setup();
				virtual void release();
				virtual void bind();
				virtual bool isReady();
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_FRAME_BUFFER_H
