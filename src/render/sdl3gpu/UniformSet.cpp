#include "UniversumLib/render/sdl3gpu/UniformSet.h"
#include "UniversumLib/render/sdl3gpu/ShaderProgram.h"

#include "DRCore2/DRCore2Main.h"

namespace UniLib {
	namespace render {
		namespace sdl3gpu {

			DRReturn UniformSet::addLocationToUniform(const char* name, model::ShaderProgramPtr program)
			{
				auto sdlProgram = std::dynamic_pointer_cast<ShaderProgram>(program);
				if (!sdlProgram) LOG_ERROR("not a sdl3gpu shader program", DR_ERROR);
				// the location only marks the mapping, offsets are looked up by name
				return addUniformMapping(name, sdlProgram.get(), sdlProgram->getID());
			}

			DRReturn UniformSet::removeLocationFromUniform(const char* name, model::ShaderProgramPtr program)
			{
				if (!program) return DR_ZERO_POINTER;
				return removeUniformMapping(name, program->getID());
			}

			void UniformSet::updateUniforms(model::ShaderProgramPtr program)
			{
				auto sdlProgram = std::dynamic_pointer_cast<ShaderProgram>(program);
				if (!sdlProgram) return;
				UNIQUE_LOCK;
				for (auto& it : mUniformEntrys) {
					UniformEntry* entry = it.second;
					auto location = entry->locations.find(sdlProgram->getID());
					if (location == entry->locations.end()) continue;
					// write always, materials sharing one program may have different values
					sdlProgram->writeUniform(entry->name, entry->intArray, entry->getArraySize() * sizeof(float));
					location->second.dirty = false;
				}
			}
		}
	}
}
