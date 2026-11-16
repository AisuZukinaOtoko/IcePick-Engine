#pragma once
#include <glm/glm.hpp>

namespace IcePick {
	struct PointLight {
		alignas(16) glm::vec3 Position;
		alignas(16) glm::vec3 Colour;
		alignas(4) float Intensity;
	};

	struct SpotLight {
		alignas(16) glm::vec3 Position;
		alignas(16) glm::vec3 Direction;
		alignas(16) glm::vec3 Colour;
	};
}