#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_GEOMETRIE_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_GEOMETRIE_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/view/Geometrie.h"
#include "UniversumLib/type/GeometrieDataType.h"

#include <SDL3/SDL_gpu.h>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			/*!
			 * \brief vertex and index buffer of a BaseGeometrie
			 *
			 * render() draws with the material bound before (Material::bind()),
			 * TRIANGLE_FAN and LINE_LOOP are converted to lists, SDL GPU doesn't have them.
			 */
			class UNIVERSUMLIBSDL3GPU_EXPORT Geometrie : public view::Geometrie
			{
			public:
				Geometrie(model::geometrie::BaseGeometriePtr baseGeometrie);
				virtual ~Geometrie();

				virtual DRReturn render();
				//! only LoadingStateType::GPU_DATA_READY, expects BaseGeometrie::copyToFastAccess() was called
				virtual DRReturn load(LoadingStateType target);

			protected:
				virtual LoadingStateType detectLoadingState();
				DRReturn uploadToGPU();

				SDL_GPUBuffer* mVertexBuffer;
				SDL_GPUBuffer* mIndexBuffer;
				Uint32 mVertexCount;
				Uint32 mIndexCount;
				GeometrieDataType mVertexFormat;
				SDL_GPUPrimitiveType mPrimitiveType;
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_GEOMETRIE_H
