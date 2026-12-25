#pragma once
#include <memory>
#include "EngineLayer.h"

namespace IcePickRenderer {
	class ShaderProgram;
}

namespace IcePick {
	class Skeleton;
	class SceneCamera;
	struct ShaderSource;
	struct MeshRendererComponent;
	struct ScriptComponent;
	enum AssetTypes;

	class EngineAPI {
	public:
		EngineAPI() = delete;
		EngineAPI(std::shared_ptr<EngineLayer> engine);
		EngineAPI(const EngineAPI& other) = default;
		~EngineAPI();

		// Textures
		UUID CreateTextureFromSourceFile(bool isManagedResource, bool isNonLinearSpace, std::filesystem::path sourceFilePath);
		unsigned int GetTextureRenderId(UUID textureId);
		UUID LoadTextureFromAsset(std::filesystem::path assetPath);
		const IcePickRenderer::Texture& GetTexture(UUID textureId);

		// Shaders
		UUID CreateShaderFromSource(IcePickRenderer::ShaderSource& source);
		IcePickRenderer::ShaderProgram& GetShaderProgram(UUID shaderId);
		void UpdateShaderWithSource(UUID shaderId, IcePickRenderer::ShaderSource& source);
		std::string LoadShaderSourceFile(std::filesystem::path filepath);

		// Materials
		MaterialBase& GetMaterialBase(UUID materialBaseId);
		MaterialInstance& GetMaterialInstance(UUID materialInstanceId);
		UUID LoadMaterialBaseFromAsset(std::filesystem::path assetPath);
		UUID LoadMaterialInstanceFromAsset(std::filesystem::path assetPath);
		void SerializeMaterialBase(std::filesystem::path assetPath, const MaterialBase& materialBase);
		void SerializeMaterialInstance(std::filesystem::path assetPath, const MaterialInstance& materialInstance);
		UUID RegisterMaterialBase(const MaterialBase& materialBase);
		UUID RegisterMaterialInstance(const MaterialInstance& materialInstance);
		void UpdateMaterialBase(UUID Id, const MaterialBase& materialBase);
		void UpdateMaterialInstance(UUID Id, const MaterialInstance& materialInstance);

		// Meshes
		MeshRendererComponent LoadMesh(std::filesystem::path assetPath, IcePick::ImportSettings importSettings);
		void RenderMesh(MeshRendererComponent& mesh, glm::mat4& modelMatrix, const entt::entity entityId);
		void RenderLine(glm::vec3 startPoint, glm::vec3 endPoint, glm::vec4 colour);

		Skeleton& GetSkeletonById(UUID skeletonId);
		IcePickRenderer::StaticMeshData& GetStaticMeshDataById(UUID meshDataId);
		IcePickRenderer::SkinnedMeshData& GetSkinnedMeshDataById(UUID meshDataId);

		// Terrain
		void CreateNewTerrain(unsigned int size, unsigned int unitsPerMetre);
		bool IsTerrainCreated();
		float& GetTerrainHeightScale();
		std::vector<UUID>& GetTerrainMaterialSlots();
		UUID GetTerrainHeightMapId();
		void SetTerrainHeightMapId(UUID heightMapId);
		void UpdatePhysicsSystemTerrainHeightField();
		void DestroyTerrain();

		// Scripts
		ScriptComponent CreateScriptComponent(entt::entity entityId);
		UUID LoadScript(const std::filesystem::path& scriptPath);
		void ReloadScripts();
		std::filesystem::path GetScriptPathById(UUID scriptId);
		
		// Engine functions
		//UUID CreateNewAsset(const std::filesystem::path& sourceFilePath, AssetTypes assetType, IcePick::ImportSettings importSettings);
		UUID IncludeAssetInProject(std::filesystem::path sourceFilePath);
		void SetRenderTargetDefault();
		void SetRenderTargetFrameBuffer();
		void CopyFrameBufferResultToDefaultBuffer();
		void ReloadShaders();
		SceneRenderDetails& GetSceneRenderDetails();
		SceneCamera& GetSceneCamera();
		Scene& GetScene();
		void UploadSceneRenderDetails();
		void BindSceneRenderDetails(unsigned int bindLocation);

		bool& QueryEngineRenderDebugPhysics();

		void SetEngineRuntimeState(RuntimeState newRuntimeState);
		RuntimeState QueryEngineRuntimeState();

		void GetRendererWindowSize(int& x, int& y);
		glm::vec2 GetMousePos();
		glm::vec2 GetMouseDelta();
		void GetEntityMatPixelData(int x, int y, void* pixelData);
	private:
		std::shared_ptr<EngineLayer> m_Engine;
	};
}