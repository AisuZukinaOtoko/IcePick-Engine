#pragma once
#include <glm/glm.hpp>

namespace IcePick {
	struct SceneRenderDetails {
		glm::mat4 ViewProjectionMatrix;
		alignas(16) glm::vec3 CameraPosition = glm::vec3(0.0f, 0.0f, 0.0f);
		alignas(16) glm::vec3 SunDirection = glm::vec3(0.0f, 0.0f, 0.0f);
		alignas(16) glm::vec3 SunColour = glm::vec3(1.0f, 1.0f, 1.0f);
		alignas(16) glm::vec3 AmbientLightColour = glm::vec3(0.3f, 0.3f, 0.3f);
		float BloomIntensity = 1.0f;
		float BloomThreshold = 1.0f;
		float AccumulatedTime = 0.0f;
	};
}