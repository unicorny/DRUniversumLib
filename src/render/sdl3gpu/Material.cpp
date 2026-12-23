#include "UniversumLib/render/sdl3gpu/Material.h"
#include "UniversumLib/render/sdl3gpu/Renderer.h"
#include "UniversumLib/render/sdl3gpu/ShaderProgram.h"
#include "UniversumLib/render/sdl3gpu/Texture.h"
#include "UniversumLib/render/sdl3gpu/UniformSet.h"

#include <algorithm>
#include <vector>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			void Material::bind() { Renderer::getInstance()->setCurrentMaterial(this); }
			void TextureMaterial::bind() { Renderer::getInstance()->setCurrentMaterial(this); }
			void MultiTextureMaterial::bind() { Renderer::getInstance()->setCurrentMaterial(this); }

			bool bindMaterial(view::Material* material, ShaderProgram& program, SDL_GPUCommandBuffer* commandBuffer, SDL_GPURenderPass* pass)
			{
				std::vector<view::TexturePtr> textures;
				if (auto textureMaterial = dynamic_cast<view::TextureMaterial*>(material)) {
					textures.push_back(textureMaterial->getTexture());
				}
				else if (auto multiTextureMaterial = dynamic_cast<MultiTextureMaterial*>(material)) {
					for (size_t i = 0; i < multiTextureMaterial->getTextureCount(); i++) {
						textures.push_back(multiTextureMaterial->getTexture(i));
					}
				}
				std::vector<SDL_GPUTextureSamplerBinding> bindings(textures.size());
				for (size_t i = 0; i < textures.size(); i++) {
					auto texture = dynamic_cast<Texture*>(textures[i].get());
					if (!texture || !texture->getGPUTexture()) return false;
					bindings[i].texture = texture->getGPUTexture();
					bindings[i].sampler = Renderer::getInstance()->getDefaultSampler();
				}

				auto uniforms = dynamic_cast<UniformSet*>(material->getUniformSet());
				if (uniforms) uniforms->updateUniforms(material->getShaderProgram());
				program.pushUniforms(commandBuffer);

				Uint32 count = static_cast<Uint32>(bindings.size());
				Uint32 fragmentCount = std::min(count, program.getFragmentSamplerCount());
				Uint32 vertexCount = std::min(count, program.getVertexSamplerCount());
				if (fragmentCount) SDL_BindGPUFragmentSamplers(pass, 0, bindings.data(), fragmentCount);
				if (vertexCount) SDL_BindGPUVertexSamplers(pass, 0, bindings.data(), vertexCount);
				return true;
			}
		}
	}
}
