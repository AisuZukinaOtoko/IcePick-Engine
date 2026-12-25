#include "AssetLoader.h"
#include "AssetTypes.h"
#include "../LogSystem.h"
#include "../Scene Systems/Components.h"
#include "../Render Systems/Vertex.h"
#include "../Render Systems/VertexBuffer.h"
#include "../Render Systems/VertexArray.h"
#include "../Render Systems/VertexLayout.h"
#include "../Render Systems/IndexBuffer.h"
#include "assimp/Importer.hpp"
#include "assimp/scene.h"
#include "assimp/postprocess.h"
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <string>

IcePick::AssetLoader::AssetLoader() {

}

void IcePick::AssetLoader::Init() {
	m_ShaderLoader.Init();
	m_MaterialLoader.Init(m_ShaderLoader);
	m_MeshLoader.Init(m_ShaderLoader);

}

IcePick::UUID IcePick::AssetLoader::CreateShaderFromSource(IcePickRenderer::ShaderSource& source) {
	return m_ShaderLoader.CreateShaderProgram(source);
}

IcePick::MaterialBase& IcePick::AssetLoader::GetMaterialBase(IcePick::UUID Id) {
	return m_MaterialLoader.GetMaterialBase(Id);
}

IcePick::MaterialInstance& IcePick::AssetLoader::GetMaterialInstance(IcePick::UUID Id) {
	return m_MaterialLoader.GetMaterialInstance(Id);
}

std::string IcePick::AssetLoader::LoadShaderSourceFromFile(std::filesystem::path filepath) {
	return m_ShaderLoader.LoadFile(filepath, 0);
}

IcePickRenderer::ShaderProgram& IcePick::AssetLoader::GetShaderProgram(UUID Id) {
	return m_ShaderLoader.GetShaderProgram(Id);;
}

IcePickRenderer::ShaderProgram& IcePick::AssetLoader::GetDefaultShaderProgram(ShaderLoader::DefaultShader shaderType) {
	return m_ShaderLoader.GetDefaultShaderProgram(shaderType);
}

void IcePick::AssetLoader::ReloadShaderPrograms() {
	IP_LOG("Reloading shaders has been disabled.", IP_WARN_LOG);
}

IcePick::MeshRendererComponent IcePick::AssetLoader::LoadMesh(std::filesystem::path filePath, IcePick::ImportSettings importSettings) {
	return m_MeshLoader.ImportMesh(filePath, m_MaterialLoader, m_TextureLoader, m_AnimationLoader, importSettings);
}

std::vector<IcePickRenderer::MeshNode>& IcePick::AssetLoader::GetMeshNodes(const MeshRendererComponent& meshRendererComponent) {
	if (meshRendererComponent.MeshType == IcePick::ImportSettings::MeshType::SKELETAL_MESH) {
		IcePickRenderer::SkinnedMeshData& skinnedMeshData = m_MeshLoader.GetSkinnedMeshById(meshRendererComponent.meshDataId);
		return skinnedMeshData.MeshNodes;
	}
	else {
		IcePickRenderer::StaticMeshData& staticMeshData = m_MeshLoader.GetStaticMeshById(meshRendererComponent.meshDataId);
		return staticMeshData.MeshNodes;
	}
}

IcePickRenderer::VertexArray& IcePick::AssetLoader::GetMeshVertexArray(IcePick::UUID vertexArrayId) {
	return m_MeshLoader.GetMeshNodeVertexArray(vertexArrayId);
}

IcePickRenderer::StaticMeshData& IcePick::AssetLoader::GetStaticMeshData(const MeshRendererComponent& meshRendererComponent) {
	return m_MeshLoader.GetStaticMeshById(meshRendererComponent.meshDataId);
}

IcePickRenderer::SkinnedMeshData& IcePick::AssetLoader::GetSkinnedMeshData(const MeshRendererComponent& meshRendererComponent) {
	return m_MeshLoader.GetSkinnedMeshById(meshRendererComponent.meshDataId);
}

IcePick::Skeleton& IcePick::AssetLoader::GetSkeletonById(IcePick::UUID skeletonId) {
	return m_MeshLoader.GetSkeletonById(skeletonId);
}

void IcePick::AssetLoader::CleanUpAfterLoad() {
	m_MaterialLoader.CleanUpAfterLoad();
	m_TextureLoader.CleanUpAfterLoad();
}

void IcePick::AssetLoader::ShutDown() {
	m_MaterialLoader.ShutDown(m_TextureLoader);
	m_TextureLoader.ShutDown();
	m_ShaderLoader.ShutDown();
	m_MeshLoader.Destroy();
	
}
