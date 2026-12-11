#include "../Render Systems/Renderer.h"
#include "../Render Systems/Vertex.h"
#include "../Render Systems/VertexBuffer.h"
#include "../Render Systems/IndexBuffer.h"
#include "../Render Systems/VertexLayout.h"

#include "MeshLoader.h"
#include "../File Systems/TextureLoader.h"
#include "../File Systems/MaterialLoader.h"
#include "../File Systems/ShaderLoader.h"
#include "../Scene Systems/Components.h"
#include "../Scene Systems/SceneRegistry.h"
#include "../Animation Systems/AnimationLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include "../LogSystem.h"

#include <glm/gtx/string_cast.hpp>

constexpr unsigned int MESH_ASSET_VERSION = 1;

static glm::mat4 AssimpMatrixToGlmMatrix(const aiMatrix4x4& matrix) {
	glm::mat4 glmMatrix = {
		matrix.a1, matrix.b1, matrix.c1, matrix.d1,
		matrix.a2, matrix.b2, matrix.c2, matrix.d2,
		matrix.a3, matrix.b3, matrix.c3, matrix.d3,
		matrix.a4, matrix.b4, matrix.c4, matrix.d4,
	};
	return glmMatrix;
}

namespace IcePick {
	MeshLoader::MeshLoader()
		: m_DefaultInvalidVertexArray(nullptr, 0, nullptr, 0, {}, IcePickRenderer::VertexType::STATIC_MESH_VERTEX)
	{

	}

	void MeshLoader::Init(ShaderLoader& shaderLoader) {

	}

	UUID MeshLoader::RegisterVertexArray(IcePickRenderer::VertexArray& vertexArray) {
		UUID newVertexArrayId;
		m_LoadedVertexArrays.insert({ newVertexArrayId, std::move(vertexArray) });
		return newVertexArrayId;
	}

	UUID MeshLoader::RegisterStaticMesh(const IcePickRenderer::StaticMeshData staticMesh) {
		UUID newStaticMeshId;
		m_LoadedStaticMeshes.insert({ newStaticMeshId, staticMesh });
		return newStaticMeshId;
	}

	UUID MeshLoader::RegisterSkinnedMesh(const IcePickRenderer::SkinnedMeshData skinnedMesh) {
		UUID newSkinnedMeshId;
		m_LoadedSkinnedMeshes.insert({ newSkinnedMeshId, skinnedMesh });
		return newSkinnedMeshId;
	}

	UUID MeshLoader::RegisterMeshSkeleton(const Skeleton& skeleton) {
		UUID newSkeletonId;
		m_LoadedSkeletons.insert({ newSkeletonId, skeleton });
		return newSkeletonId;
	}

	IcePickRenderer::StaticMeshData& MeshLoader::GetStaticMeshById(UUID staticMeshId) {
		auto iterator = m_LoadedStaticMeshes.find(staticMeshId);
		if (iterator != m_LoadedStaticMeshes.end()) {
			return iterator->second;
		}

		return m_DefaultEmptyStaticMesh;
	}

	IcePickRenderer::SkinnedMeshData& MeshLoader::GetSkinnedMeshById(UUID skinnedMeshId) {
		auto iterator = m_LoadedSkinnedMeshes.find(skinnedMeshId);
		if (iterator != m_LoadedSkinnedMeshes.end()) {
			return iterator->second;
		}

		return m_DefaultEmptySkinnedMesh;
	}

	IcePickRenderer::VertexArray& MeshLoader::GetMeshNodeVertexArray(UUID vertexArrayId) {
		auto iterator = m_LoadedVertexArrays.find(vertexArrayId);
		if (iterator != m_LoadedVertexArrays.end()) {
			return iterator->second;
		}

		return m_DefaultInvalidVertexArray;
	}

	Skeleton& MeshLoader::GetSkeletonById(UUID skeletonId) {
		auto iterator = m_LoadedSkeletons.find(skeletonId);

		if (iterator != m_LoadedSkeletons.end()) {
			return iterator->second;
		}

		return m_DefaultEmptySkeleton;
	}

	glm::vec3 MeshLoader::GetSkeletonNodeWorldPositionByName(entt::entity entityId, std::string nodeName) {
		if (!HasComponent<MeshRendererComponent>(entityId) || !HasComponent<TransformComponent>(entityId)) {
			IP_LOG("Entity needs a Mesh Renderer and Transform to get the skeleton node position.", IP_ERROR_LOG);
			return glm::vec3(0.0f);
		}

		TransformComponent& transformComponent = GetComponent<TransformComponent>(entityId);
		MeshRendererComponent& meshRendererComponent = GetComponent<MeshRendererComponent>(entityId);
		if (meshRendererComponent.MeshType != ImportSettings::MeshType::SKELETAL_MESH) {
			IP_LOG("Cannot get the skeleton node position of an entity without a skeletal mesh.", IP_ERROR_LOG);
			return glm::vec3(0.0f);
		}

		IcePickRenderer::SkinnedMeshData& skinnedMeshData = GetSkinnedMeshById(meshRendererComponent.meshDataId);
		Skeleton& entitySkeleton = GetSkeletonById(skinnedMeshData.SkeletonId);
		for (unsigned int i = 0; i < entitySkeleton.Nodes.size(); i++) {
			if (entitySkeleton.Nodes[i].NodeName == nodeName) {
				glm::mat4 entityTransformMatrix = glm::translate(glm::mat4(1.0f), transformComponent.Position);
				entityTransformMatrix *= glm::toMat4(transformComponent.Rotation);
				entityTransformMatrix = glm::scale(entityTransformMatrix, transformComponent.Scale);
				return entityTransformMatrix * entitySkeleton.NodeGlobalTransforms[i][3];
			}
		}

		return glm::vec3(0.0f);
	}

	void MeshLoader::SetTwoBoneIKSolveGroupTarget(entt::entity entityId, std::string groupName, glm::vec3 target, float weight) {
		if (!HasComponent<IKSolverComponent>(entityId)) {
			IP_LOG("Entity does not have an IK Solver Component.", IP_ERROR_LOG);
			return;
		}

		IKSolverComponent& ikSolverComponent = GetComponent<IKSolverComponent>(entityId);
		for (auto& twoBoneSolveGroup : ikSolverComponent.TwoBoneSolveGroups) {
			if (twoBoneSolveGroup.GroupName == groupName) {
				twoBoneSolveGroup.TargetWorldPosition = target;
				twoBoneSolveGroup.ApplySolve = true;
				twoBoneSolveGroup.Weight = weight;
			}
		}
	}

	MeshRendererComponent MeshLoader::ImportMesh(std::filesystem::path filePath, MaterialLoader& materialLoader, TextureLoader& textureLoader, AnimationLoader& animationLoader, const ImportSettings& importSettings) {
		MeshRendererComponent returnMeshRendererComponent;

		auto iterator = m_LoadedPathToMeshRenderer.find(filePath);
		if (iterator != m_LoadedPathToMeshRenderer.end()) {
			return iterator->second;
		}

		Assimp::Importer importer;
		const aiScene* scene = importer.ReadFile(filePath.string(), aiProcess_Triangulate |
			aiProcess_FixInfacingNormals |
			aiProcess_CalcTangentSpace |
			aiProcess_GenUVCoords |
			aiProcess_OptimizeMeshes |
			aiProcess_PopulateArmatureData
		);

		if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) {
			std::string errorString = "Assimp Error: " + std::string(importer.GetErrorString());
			IP_LOG(errorString.c_str(), IP_ERROR_LOG);
			return returnMeshRendererComponent;
		}

		textureLoader.SetLoaderBasePath(filePath.parent_path());

		std::vector<UUID> sceneVertexArrays;
		Skeleton sceneSkeleton;
		ParseImportMeshData(scene, sceneVertexArrays, sceneSkeleton, importSettings);
		IcePickRenderer::StaticMeshData staticMesh;
		IcePickRenderer::SkinnedMeshData skinnedMesh;

		switch (importSettings.LoadMeshAs) {
		case ImportSettings::MeshType::STATIC_MESH:
		{
			ParseImportNodeTree(scene->mRootNode, staticMesh.MeshNodes, -1, returnMeshRendererComponent.MaterialSlots, scene, sceneVertexArrays, materialLoader, textureLoader, importSettings);
			break;
		}
		case ImportSettings::MeshType::SKELETAL_MESH:
		{
			ParseImportNodeTree(scene->mRootNode, skinnedMesh.MeshNodes, -1, returnMeshRendererComponent.MaterialSlots, scene, sceneVertexArrays, materialLoader, textureLoader, importSettings);
			break;
		}
		}

		if (importSettings.LoadSkeleton) {
			sceneSkeleton.RootBone.NodeName = "Skeleton";
			sceneSkeleton.Nodes.push_back(SkeletonNode{ "Skeleton", glm::mat4(1.0f), -1, -1 });
			sceneSkeleton.NodeGlobalTransforms.emplace_back(1.0f);
			//sceneSkeleton.InverseGlobalRootTransform = glm::inverse(AssimpMatrixToGlmMatrix(scene->mRootNode->mTransformation));
			ParseImportSkeletonHierarchy(scene->mRootNode, sceneSkeleton.RootBone, sceneSkeleton);
		}

		switch (importSettings.LoadMeshAs) {
		case ImportSettings::MeshType::STATIC_MESH:
		{
			returnMeshRendererComponent.meshDataId = RegisterStaticMesh(staticMesh);
			break;
		}
		case ImportSettings::MeshType::SKELETAL_MESH:
		{
			sceneSkeleton.Bake();
			skinnedMesh.SkeletonId = RegisterMeshSkeleton(sceneSkeleton);
			returnMeshRendererComponent.meshDataId = RegisterSkinnedMesh(skinnedMesh);
			break;
		}
		}
		returnMeshRendererComponent.MeshType = importSettings.LoadMeshAs;
		returnMeshRendererComponent.MeshCount = scene->mNumMeshes;

		animationLoader.ImportAnimationsFromScene(scene, sceneSkeleton, importSettings);

		materialLoader.CleanUpAfterLoad();
		textureLoader.CleanUpAfterLoad();

		m_LoadedPathToMeshRenderer.insert({ filePath, returnMeshRendererComponent });
		return returnMeshRendererComponent;
	}

	void MeshLoader::ParseImportMeshData(const aiScene* scene, std::vector<UUID>& loadVertexArrays, Skeleton& loadSkeleton, const ImportSettings& importSettings) {
		aiMesh** meshList = scene->mMeshes;

		for (int m = 0; m < scene->mNumMeshes; m++) { // upload each mesh as a vertex array to the GPU

			aiMesh* mesh = meshList[m];
			std::vector<unsigned int> indices;
			std::vector<IcePickRenderer::StaticVertex3D> staticMeshVertices;
			std::vector<IcePickRenderer::SkinnedVertex3D> skinnedMeshVertices;

			for (unsigned int v = 0; v < mesh->mNumVertices; v++) {
				aiVector3D pos = mesh->mVertices[v];
				aiVector3D uv = aiVector3D(0.0f);
				aiVector3D norm = aiVector3D(0.0f);
				float skinnedMeshBoneIds[IcePickRenderer::SkinnedVertex3D::MaxEffectiveBoneCount]{ 0.0f, 0.0f, 0.0f, 0.0f};
				float skinnedMeshBoneWeights[IcePickRenderer::SkinnedVertex3D::MaxEffectiveBoneCount]{ 0.0f, 0.0f, 0.0f, 0.0f };

				if (mesh->HasTextureCoords(0)) {
					uv = mesh->mTextureCoords[0][v];
				}

				if (mesh->HasNormals()) {
					norm = mesh->mNormals[v];
				}

				glm::vec3 position = glm::vec3(pos.x, pos.y, pos.z);
				glm::vec3 normal = glm::vec3(norm.x, norm.y, norm.z);
				glm::vec2 textureCoords = glm::vec2(uv.x, uv.y);

				if (importSettings.LoadMeshAs == ImportSettings::MeshType::SKELETAL_MESH) {
					skinnedMeshVertices.emplace_back(position, normal, textureCoords);
				}
				else {
					staticMeshVertices.emplace_back(position, normal, textureCoords);
				}
			}

			for (unsigned int f = 0; f < mesh->mNumFaces; f++) {
				const aiFace& face = mesh->mFaces[f];
				for (unsigned int j = 0; j < face.mNumIndices; j++) {
					indices.push_back(face.mIndices[j]);
				}
			}

			if (importSettings.LoadSkeleton) {
				for (unsigned int b = 0; b < mesh->mNumBones; b++) {
					aiBone* bone = mesh->mBones[b];
					unsigned int boneId = loadSkeleton.AddOrGetBoneId(bone->mName.C_Str());
					Bone& skeletonBone = loadSkeleton.GetBone(boneId);

					skeletonBone.OffsetMatrix = AssimpMatrixToGlmMatrix(bone->mOffsetMatrix);

					if (importSettings.LoadMeshAs == ImportSettings::MeshType::SKELETAL_MESH) {
						for (unsigned int w = 0; w < bone->mNumWeights; w++) {
							aiVertexWeight weight =	bone->mWeights[w];
							skinnedMeshVertices[weight.mVertexId].AddBone(boneId, weight.mWeight);
						}
					}
				}				
			}

			void* vertexData = nullptr;
			unsigned int vertexDataSize = 0;
			IcePickRenderer::VertexLayout vertexLayout;
			IcePickRenderer::VertexType vertexType = IcePickRenderer::VertexType::STATIC_MESH_VERTEX;

			switch (importSettings.LoadMeshAs) {
			case ImportSettings::MeshType::STATIC_MESH:
				{
					vertexData = staticMeshVertices.data();
					vertexDataSize = sizeof(IcePickRenderer::StaticVertex3D) * staticMeshVertices.size();
					vertexLayout = IcePickRenderer::StaticVertex3D::GetVertexLayout();
					vertexType = IcePickRenderer::VertexType::STATIC_MESH_VERTEX;
					break;
				}
			case ImportSettings::MeshType::SKELETAL_MESH:
				{
					vertexData = skinnedMeshVertices.data();
					vertexDataSize = sizeof(IcePickRenderer::SkinnedVertex3D) * skinnedMeshVertices.size();
					vertexLayout = IcePickRenderer::SkinnedVertex3D::GetVertexLayout();
					vertexType = IcePickRenderer::VertexType::SKINNED_MESH_VERTEX;
					break;
				}
			}

			IcePickRenderer::VertexArray meshVertexArray { 
				vertexData,
				vertexDataSize,
				indices.data(),
				indices.size(),
				vertexLayout,
				vertexType
			};

			UUID vertexArrayId = RegisterVertexArray(meshVertexArray);
			loadVertexArrays.push_back(vertexArrayId);
		}
	}

	unsigned int MeshLoader::GetMeshMaterialSlot(std::vector<UUID>& materialSlots, UUID meshMaterial) {
		for (unsigned int i = 0; i < materialSlots.size(); i++) {
			if (materialSlots[i] == meshMaterial)
				return i;
		}

		materialSlots.push_back(meshMaterial);
		return (unsigned int)materialSlots.size() - 1;
	}

	void MeshLoader::ParseImportNodeTree(const aiNode* sceneNode, std::vector<IcePickRenderer::MeshNode>& sceneMeshNodes, int parentNodeIndex, std::vector<UUID>& materialSlots, const aiScene* scene, std::vector<UUID>& sceneVertexArrayIds, MaterialLoader& materialLoader, TextureLoader& textureLoader, const ImportSettings& importSettings) {
		IcePickRenderer::MeshNode currentNode;
		if (sceneNode->mNumMeshes > 0) {
			currentNode.VertexArrayIds.reserve(sceneNode->mNumMeshes);
			for (int i = 0; i < sceneNode->mNumMeshes; i++) {
				const unsigned int meshIndex = sceneNode->mMeshes[i];
				UUID nodeMaterialInsatnceId = materialLoader.NewMaterialInstanceFromScene(scene, scene->mMeshes[meshIndex]->mMaterialIndex, textureLoader, importSettings);
				unsigned int materialSlotIndex = GetMeshMaterialSlot(materialSlots, nodeMaterialInsatnceId);
				currentNode.VertexArrayIds.push_back(sceneVertexArrayIds[meshIndex]);
				currentNode.MaterialSlotIndices.push_back(materialSlotIndex);
			}
		}

		glm::mat4 nodeTransform = AssimpMatrixToGlmMatrix(sceneNode->mTransformation);

		if (importSettings.LoadMeshAs == ImportSettings::MeshType::SKELETAL_MESH)
			nodeTransform = glm::mat4(1.0f);

		int currentNodeIndex = sceneMeshNodes.size();
		currentNode.NodeLocalTransform = nodeTransform;
		currentNode.ParentNodeIndex = parentNodeIndex;
		sceneMeshNodes.push_back(currentNode);

		if (sceneNode->mNumChildren == 0)
			return;

		for (int i = 0; i < sceneNode->mNumChildren; i++) {
			ParseImportNodeTree(sceneNode->mChildren[i], sceneMeshNodes, currentNodeIndex, materialSlots, scene, sceneVertexArrayIds, materialLoader, textureLoader, importSettings);
		}
	}

	void MeshLoader::ParseImportSkeletonHierarchy(const aiNode* sceneNode, SkeletonNodeHierarchy& skeletonNodeHierarchy, Skeleton& skeleton) {
		SkeletonNodeHierarchy currentNode;
		SkeletonNode skeletonNode;

		bool nodeIsBone = skeleton.BoneExists(sceneNode->mName.C_Str());
		if (nodeIsBone) {
			currentNode.BoneIndex = skeleton.AddOrGetBoneId(sceneNode->mName.C_Str());
			currentNode.BoneLocalTransformIndex = skeleton.BoneLocalTransforms.size();
			skeleton.BoneLocalTransforms.push_back(AssimpMatrixToGlmMatrix(sceneNode->mTransformation));
		}
		else {
			// still store the transform so the chain is intact
			currentNode.BoneLocalTransformIndex = skeleton.BoneLocalTransforms.size();
			skeleton.BoneLocalTransforms.push_back(AssimpMatrixToGlmMatrix(sceneNode->mTransformation));
		}

		// Flat Array
		currentNode.NodeIndex = skeleton.Nodes.size();
		skeletonNode.NodeName = sceneNode->mName.C_Str();
		skeletonNode.LocalTransform = AssimpMatrixToGlmMatrix(sceneNode->mTransformation);
		skeletonNode.ParentNodeIndex = skeletonNodeHierarchy.NodeIndex;
		skeletonNode.BoneIndex = currentNode.BoneIndex;

		skeleton.Nodes.push_back(skeletonNode);
		skeleton.NodeGlobalTransforms.emplace_back(1.0f);

		// Editor Tree
		currentNode.NodeName = sceneNode->mName.C_Str();
		skeletonNodeHierarchy.Children.push_back(currentNode);
		skeleton.BoneParentTransforms.emplace_back(1.0f);

		for (unsigned int i = 0; i < sceneNode->mNumChildren; i++) {
			ParseImportSkeletonHierarchy(sceneNode->mChildren[i], skeletonNodeHierarchy.Children.back(), skeleton);
		}
	}

	MeshRendererComponent MeshLoader::LoadMeshAsset(std::filesystem::path assetPath) {
		return MeshRendererComponent{};
	}

	void MeshLoader::Destroy() {
		for (auto iterator = m_LoadedSkeletons.begin(); iterator != m_LoadedSkeletons.end(); ++iterator) {
			iterator->second.Destroy();
		}

		for (auto iterator = m_LoadedVertexArrays.begin(); iterator != m_LoadedVertexArrays.end(); ++iterator) {
			iterator->second.Destroy();
		}

		m_LoadedPathToMeshRenderer.clear();
		m_LoadedStaticMeshes.clear();
		m_LoadedSkinnedMeshes.clear();
		m_DefaultEmptySkeleton.Destroy();
	}

	void MeshLoader::SerializeMeshAsset(std::filesystem::path assetPath) {
		std::ofstream outFile(assetPath);
		if (!outFile.is_open()) {
			IP_LOG("Failed to save mesh asset. Could not open file: " + assetPath.string(), IP_ERROR_LOG);
			return;
		}

		nlohmann::json json;
		json["version"] = MESH_ASSET_VERSION;
	}

	MeshLoader::~MeshLoader() {

	}


}