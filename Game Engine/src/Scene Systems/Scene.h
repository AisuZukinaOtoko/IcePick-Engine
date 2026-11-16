#pragma once
#include "../Utilities/Clock.h"
#include "../Render Systems/SSBO.h"


namespace IcePick {
	constexpr unsigned int MaxPointLightCount = 200;
	constexpr unsigned int MaxSpotLightCount = 50;

	struct PointLightBufferHeader {
		unsigned int LightCount = 0;
		float _headerPadding[3];
	};

	struct SpotLightBufferHeader {
		unsigned int LightCount = 0;
		float _headerPadding[3];
	};

	class Scene {
	public:
		void Init();
		void OnBegin();
		void OnUpdate(DeltaTime dt);
		void OnPreRender();
		void OnUIRender();
		void OnEnd();
	private:
		IcePickRenderer::SSBO m_PointLightsBuffer;
		IcePickRenderer::SSBO m_SpotLightsBuffer;
	};
}