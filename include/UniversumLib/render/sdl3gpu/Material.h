#ifndef __UNIVERSUM_LIB_RENDER_SDL3GPU_MATERIAL_H
#define __UNIVERSUM_LIB_RENDER_SDL3GPU_MATERIAL_H

#include "UniversumLib/render/sdl3gpu/export.h"
#include "UniversumLib/view/Material.h"
#include "UniversumLib/view/MultiTextureMaterial.h"
#include "UniversumLib/view/TextureMaterial.h"

#include <SDL3/SDL_gpu.h>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			class ShaderProgram;

			// bind() only remembers the material, Geometrie::render() calls bindMaterial()
			class UNIVERSUMLIBSDL3GPU_EXPORT Material : public view::Material
			{
			public:
				virtual void bind();
			};

			class UNIVERSUMLIBSDL3GPU_EXPORT TextureMaterial : public view::TextureMaterial
			{
			public:
				virtual void bind();
			};

			class UNIVERSUMLIBSDL3GPU_EXPORT MultiTextureMaterial : public view::MultiTextureMaterial
			{
			public:
				MultiTextureMaterial(size_t textureCount) : view::MultiTextureMaterial(textureCount) {}
				virtual void bind();
				inline size_t getTextureCount() const { return mTextureCount; }
			};

			/*!
			 * \brief push uniforms and bind textures of material, texture i goes to sampler slot i
			 *        of the fragment shader and, if it has samplers, of the vertex shader
			 * \return false if a texture isn't uploaded yet
			 */
			bool bindMaterial(view::Material* material, ShaderProgram& program, SDL_GPUCommandBuffer* commandBuffer, SDL_GPURenderPass* pass);
		}
	}
}

#endif //__UNIVERSUM_LIB_RENDER_SDL3GPU_MATERIAL_H
