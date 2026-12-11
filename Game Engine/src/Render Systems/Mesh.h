#pragma once
#include "../Scene Systems/UUID.h"
#include <vector>
#include <glm/glm.hpp>

namespace IcePickRenderer {
	//struct MeshNode {
	//	glm::mat4 NodeTransform{ 1.0f };
	//	std::vector<IcePick::UUID> VertexArrayIds;
	//	std::vector<unsigned int> MaterialSlotIndices;
	//	std::vector<MeshNode> ChildNodes;
	//};

	struct MeshNode {
		glm::mat4 NodeLocalTransform{ 1.0f };
		glm::mat4 NodeGlobalTransform{ 1.0f };
		std::vector<IcePick::UUID> VertexArrayIds;
		std::vector<unsigned int> MaterialSlotIndices;
		int ParentNodeIndex = -1;
	};
	
	struct StaticMeshData {
		std::vector<MeshNode> MeshNodes;
	};

	struct SkinnedMeshData {
		std::vector<MeshNode> MeshNodes;
		IcePick::UUID SkeletonId = IcePick::UUID::Unitialised();
	};
}