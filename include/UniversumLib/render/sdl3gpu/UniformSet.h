#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_UNIFORM_SET_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_UNIFORM_SET_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/model/UniformSet.h"

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			/*!
			 * \brief uniforms are members of the uniform block at binding 0 (set 1 vertex, set 3 fragment),
			 *        found by name, values are copied in std140 offsets and pushed at draw time
			 *
			 * shortcut: scalar arrays are copied tightly packed, std140 wants 16 byte stride; matrices and vectors are fine
			 */
			class UNIVERSUMLIBSDL3GPU_EXPORT UniformSet : public model::UniformSet
			{
			public:
				//! can be called before the program is loaded, offsets are resolved by name in updateUniforms
				virtual DRReturn addLocationToUniform(const char* name, model::ShaderProgramPtr program);
				virtual DRReturn removeLocationFromUniform(const char* name, model::ShaderProgramPtr program);
				//! copy values into the uniform blocks of program
				virtual void updateUniforms(model::ShaderProgramPtr program);
			};
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_UNIFORM_SET_H
