#pragma once
#include "../Render Systems/ShaderProgram.h"
#include "../Scene Systems/UUID.h"
#include <unordered_map>
#include <filesystem>
#include <string>

namespace IcePick {
	class ShaderLoader {
	public:
		ShaderLoader();
		void Init();
		void ShutDown();
		~ShaderLoader();

		enum DefaultShader {
			LINE_SHADER = 0,
			STATIC_MESH,
			DEFAULT_SHADER_COUNT
		};

		// Returns the shader source file with preprocessing
		std::string LoadFile(std::filesystem::path filePath, unsigned int includeDepth);
		UUID CreateShaderProgram(IcePickRenderer::ShaderSource& shaderSource);
		void CreateShaderProgramWithId(IcePickRenderer::ShaderSource& shaderSource, UUID Id);

		void ReloadShaderProgram(UUID shaderId, IcePickRenderer::ShaderSource& shaderSource);
		IcePickRenderer::ShaderProgram& GetShaderProgram(UUID shaderId);
		IcePickRenderer::ShaderProgram& GetDefaultShaderProgram(DefaultShader shaderType);

	private:
		IcePickRenderer::ShaderProgram* m_CachedShaderProgram = nullptr;
		UUID m_CachedShaderProgramId = UUID::Unitialised();
		UUID RegisterShaderProgram(IcePickRenderer::ShaderProgram shaderProgram);

		std::unordered_map<UUID, IcePickRenderer::ShaderProgram, UUIDHasher> m_LoadedShaders;
		std::unordered_map<std::filesystem::path, UUID> m_LoadedShaderPaths;

		UUID DefaultSahderIds[DEFAULT_SHADER_COUNT];
	};
}