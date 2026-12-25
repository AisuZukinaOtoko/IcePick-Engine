#pragma once
#include "TextureLoader.h"
#include "MaterialLoader.h"
#include "ShaderLoader.h"
#include "MeshLoader.h"
#include "../Animation Systems/AnimationLoader.h"
#include <filesystem>
#include <unordered_map>
#include <unordered_set>
#include <assimp/scene.h>

namespace IcePick {
	struct MeshRendererComponent;
	struct MeshNode;

	class AssetLoader {
	public:
		AssetLoader();
		void Init();

		MeshRendererComponent LoadMesh(std::filesystem::path filePath, IcePick::ImportSettings importSettings);
		std::vector<IcePickRenderer::MeshNode>& GetMeshNodes(const MeshRendererComponent& meshRenderer);
		IcePickRenderer::VertexArray& GetMeshVertexArray(UUID vertexArrayId);
		IcePickRenderer::StaticMeshData& GetStaticMeshData(const MeshRendererComponent& meshRenderer);
		IcePickRenderer::SkinnedMeshData& GetSkinnedMeshData(const MeshRendererComponent& meshRenderer);
		Skeleton& GetSkeletonById(UUID skeletonId);

		MaterialBase& GetMaterialBase(UUID Id);
		MaterialInstance& GetMaterialInstance(UUID Id);

		TextureLoader& GetTextureLoader() { return m_TextureLoader;  }
		MaterialLoader& GetMaterialLoader() { return m_MaterialLoader;  }
		ShaderLoader& GetShaderLoader() { return m_ShaderLoader; }
		MeshLoader& GetMeshLoader() { return m_MeshLoader; }
		AnimationLoader& GetAnimationLoader() { return m_AnimationLoader; }


		UUID CreateShaderFromSource(IcePickRenderer::ShaderSource& source);
		std::string LoadShaderSourceFromFile(std::filesystem::path filepath);
		IcePickRenderer::ShaderProgram& GetShaderProgram(UUID Id);
		IcePickRenderer::ShaderProgram& GetDefaultShaderProgram(ShaderLoader::DefaultShader shaderType);
		void ReloadShaderPrograms();

		void ShutDown();
	private:
		friend class EngineAPI;

		void CleanUpAfterLoad();
		std::unordered_map<std::filesystem::path, MeshRendererComponent> m_loadedAssetPathToMeshRenderer;

		TextureLoader m_TextureLoader;
		MaterialLoader m_MaterialLoader;
		ShaderLoader m_ShaderLoader;
		MeshLoader m_MeshLoader;
		AnimationLoader m_AnimationLoader;
	};
}