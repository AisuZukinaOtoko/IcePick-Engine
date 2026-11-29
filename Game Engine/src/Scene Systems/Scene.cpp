#include "Scene.h"
#include "../Render Systems/SSBOBindingLocations.h"
#include "SceneRegistry.h"
#include "Components.h"

namespace IcePick {

	void Scene::Init() {
		static_assert(offsetof(PointLightComponent, Position) == 0);
		static_assert(offsetof(PointLightComponent, Colour) == 16);
		static_assert(offsetof(PointLightComponent, Intensity) == 28);
		static_assert(sizeof(PointLightBufferHeader) == 16);
		static_assert(sizeof(PointLightComponent) == 32);

		m_PointLightsBuffer.Init(sizeof(PointLightBufferHeader) + (MaxPointLightCount * sizeof(PointLightComponent)));
		m_SpotLightsBuffer.Init(sizeof(SpotLightBufferHeader) + (MaxSpotLightCount * sizeof(SpotLightComponent)));
	}

	void Scene::OnBegin() {

	}

	void Scene::OnUpdate(DeltaTime dt) {
		auto& activeSceneRegistry = GetActiveSceneRegistry();
		auto& pointLightStorage = activeSceneRegistry.storage<PointLightComponent>();
		auto& spotLightStorage = activeSceneRegistry.storage<SpotLightComponent>();

		PointLightBufferHeader pointLightBufferHeader;
		pointLightBufferHeader.LightCount = pointLightStorage.size();
		m_PointLightsBuffer.Bind(static_cast<unsigned int>(SSBOBindingLocations::PointLightsBuffer));
		m_PointLightsBuffer.UploadRawData(&pointLightBufferHeader, sizeof(PointLightBufferHeader), 0);
		if (pointLightBufferHeader.LightCount > 0) {
			m_PointLightsBuffer.UploadRawData(*pointLightStorage.raw(), sizeof(PointLightComponent) * pointLightStorage.size(), sizeof(PointLightBufferHeader));
		}

		//SpotLightBufferHeader spotLightBufferHeader;
		//spotLightBufferHeader.LightCount = spotLightStorage.size();
		//m_SpotLightsBuffer.Bind(static_cast<unsigned int>(SSBOBindingLocations::SpotLightsBuffer));
		//m_PointLightsBuffer.UploadRawData(&spotLightBufferHeader, sizeof(SpotLightBufferHeader), 0);
		//m_PointLightsBuffer.UploadRawData(spotLightStorage.raw(), sizeof(SpotLightComponent) * spotLightStorage.size(), sizeof(SpotLightBufferHeader));
	}

	void Scene::OnPreRender() {

	}

	void Scene::OnUIRender() {

	}

	void Scene::OnEnd() {

	}
}