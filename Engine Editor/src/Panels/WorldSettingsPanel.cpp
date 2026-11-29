#include "WorldSettingsPanel.h"
#include "Public/EngineAPI.h"
#include <imgui-docking/imgui.h>


void WorldSettingsPanel::Render(IcePick::EngineAPI& engineAPI) {
	if (!m_Open)
		return;

	ImGui::Begin("World Settings");

	IcePick::SceneRenderDetails& sceneRenderDetails = engineAPI.GetSceneRenderDetails();
	ImGui::DragFloat("Bloom Threshold", &sceneRenderDetails.BloomThreshold, 0.01f);
	ImGui::DragFloat("Bloom Intensity", &sceneRenderDetails.BloomIntensity, 0.01f);

	ImGui::Separator();


	ImGui::End();
}