#include "UniversumLib/render/sdl3gpu/SpirvReflection.h"

#include <cstring>
#include <unordered_map>
#include <vector>

namespace UniLib {
	namespace render {
		namespace sdl3gpu {
			namespace {
				enum : uint32_t {
					OpMemberName = 6, OpTypeInt = 21, OpTypeFloat = 22, OpTypeVector = 23, OpTypeMatrix = 24,
					OpTypeImage = 25, OpTypeSampler = 26, OpTypeSampledImage = 27, OpTypeArray = 28, OpTypeRuntimeArray = 29,
					OpTypeStruct = 30, OpTypePointer = 32, OpConstant = 43, OpVariable = 59, OpDecorate = 71, OpMemberDecorate = 72
				};
				enum : uint32_t { DecorationArrayStride = 6, DecorationBinding = 33, DecorationDescriptorSet = 34, DecorationOffset = 35 };

				inline uint64_t memberKey(uint32_t structId, uint32_t member) { return (uint64_t(structId) << 32) | member; }

				struct Variable { uint32_t pointerType, id; };

				struct Module
				{
					// result id -> opcode and the operands after the result id
					std::unordered_map<uint32_t, std::pair<uint32_t, std::vector<uint32_t>>> types;
					std::unordered_map<uint32_t, uint32_t> constants, descriptorSets, bindings, arrayStrides;
					std::unordered_map<uint64_t, uint32_t> memberOffsets;
					std::unordered_map<uint64_t, std::string> memberNames;
					std::vector<Variable> variables;

					uint32_t typeSize(uint32_t id, int depth = 0) const
					{
						auto it = types.find(id);
						if (it == types.end() || depth > 16) return 0;
						const std::vector<uint32_t>& w = it->second.second;
						switch (it->second.first) {
						case OpTypeInt:
						case OpTypeFloat: return w.size() > 0 ? w[0] / 8 : 0;
						case OpTypeVector: return w.size() > 1 ? typeSize(w[0], depth + 1) * w[1] : 0;
						// shortcut: assumes std140 matrix stride of 16 bytes (float matrices), read MatrixStride if double matrices are needed
						case OpTypeMatrix: return w.size() > 1 ? 16 * w[1] : 0;
						case OpTypeArray: {
							auto stride = arrayStrides.find(id);
							auto length = w.size() > 1 ? constants.find(w[1]) : constants.end();
							if (stride == arrayStrides.end() || length == constants.end()) return 0;
							return stride->second * length->second;
						}
						case OpTypeStruct: {
							uint32_t size = 0;
							for (uint32_t member = 0; member < w.size(); member++) {
								auto offset = memberOffsets.find(memberKey(id, member));
								uint32_t end = (offset != memberOffsets.end() ? offset->second : 0) + typeSize(w[member], depth + 1);
								if (end > size) size = end;
							}
							return size;
						}
						}
						return 0;
					}
				};

				std::string readString(const uint32_t* words, size_t wordCount)
				{
					const char* chars = reinterpret_cast<const char*>(words);
					size_t length = 0;
					while (length < wordCount * 4 && chars[length]) length++;
					return std::string(chars, length);
				}
			}

			bool reflectSpirv(const void* code, size_t size, SpirvResources& out)
			{
				out = SpirvResources();
				if (!code || size < 20 || size % 4) return false;
				// copy, because the source (e.g. std::string) might not be 4 byte aligned
				std::vector<uint32_t> words(size / 4);
				memcpy(words.data(), code, size);
				if (words[0] != 0x07230203) return false;

				Module module;
				for (size_t i = 5; i < words.size();) {
					uint32_t wordCount = words[i] >> 16;
					uint32_t op = words[i] & 0xffff;
					if (!wordCount || i + wordCount > words.size()) return false;
					const uint32_t* w = &words[i + 1];
					size_t n = wordCount - 1;
					switch (op) {
					case OpMemberName:
						if (n >= 3) module.memberNames[memberKey(w[0], w[1])] = readString(w + 2, n - 2);
						break;
					case OpTypeInt: case OpTypeFloat: case OpTypeVector: case OpTypeMatrix: case OpTypeImage: case OpTypeSampler:
					case OpTypeSampledImage: case OpTypeArray: case OpTypeRuntimeArray: case OpTypeStruct: case OpTypePointer:
						if (n >= 1) module.types[w[0]] = { op, std::vector<uint32_t>(w + 1, w + n) };
						break;
					case OpConstant:
						if (n >= 3) module.constants[w[1]] = w[2];
						break;
					case OpVariable:
						if (n >= 3) module.variables.push_back({ w[0], w[1] });
						break;
					case OpDecorate:
						if (n >= 3) {
							if (w[1] == DecorationDescriptorSet) module.descriptorSets[w[0]] = w[2];
							else if (w[1] == DecorationBinding) module.bindings[w[0]] = w[2];
							else if (w[1] == DecorationArrayStride) module.arrayStrides[w[0]] = w[2];
						}
						break;
					case OpMemberDecorate:
						if (n >= 4 && w[2] == DecorationOffset) module.memberOffsets[memberKey(w[0], w[1])] = w[3];
						break;
					}
					i += wordCount;
				}

				for (const Variable& variable : module.variables) {
					auto set = module.descriptorSets.find(variable.id);
					if (set == module.descriptorSets.end()) continue; // shader input/output
					auto pointer = module.types.find(variable.pointerType);
					if (pointer == module.types.end() || pointer->second.first != OpTypePointer || pointer->second.second.size() < 2) continue;
					uint32_t typeId = pointer->second.second[1];
					// shortcut: an array of resources counts as one, SDL GPU binds single resources per slot
					for (int guard = 0; guard < 8; guard++) {
						auto type = module.types.find(typeId);
						if (type == module.types.end() || type->second.second.empty()) break;
						if (type->second.first != OpTypeArray && type->second.first != OpTypeRuntimeArray) break;
						typeId = type->second.second[0];
					}
					auto type = module.types.find(typeId);
					if (type == module.types.end()) continue;
					uint32_t op = type->second.first;
					const std::vector<uint32_t>& operands = type->second.second;

					if (set->second == 0 || set->second == 2) {
						if (op == OpTypeSampledImage) out.samplerCount++;
						// operand 5 is "Sampled": 2 = storage image, else a texture used with a separate sampler (HLSL)
						else if (op == OpTypeImage) (operands.size() > 5 && operands[5] == 2) ? out.storageTextureCount++ : out.samplerCount++;
						else if (op == OpTypeStruct) out.storageBufferCount++;
						// OpTypeSampler belongs to its separate texture, already counted there
					}
					else if (set->second == 1 || set->second == 3) {
						out.uniformBufferCount++;
						auto binding = module.bindings.find(variable.id);
						if (op != OpTypeStruct || (binding != module.bindings.end() && binding->second != 0)) continue;
						for (uint32_t member = 0; member < operands.size(); member++) {
							auto name = module.memberNames.find(memberKey(typeId, member));
							auto offset = module.memberOffsets.find(memberKey(typeId, member));
							if (name != module.memberNames.end() && offset != module.memberOffsets.end()) {
								out.uniformOffsets[name->second] = offset->second;
							}
						}
						out.uniformBlockSize = module.typeSize(typeId);
					}
				}
				return true;
			}
		}
	}
}
