#pragma once
#include "Public/EngineAPI.h"
#include "../EditorRenderer.h"
#include "File Systems/MaterialBase.h"
#include "Nodes/NodeBase.h"
#include <memory>
#include <unordered_map>
#include <sstream>
#include <filesystem>
#include "Scene Systems/Components.h"

class MaterialEditor {
public:
	MaterialEditor() = delete;
	MaterialEditor(IcePick::EngineAPI engineAPI);
	void SetEditMaterial(std::filesystem::path materialPath);
	void OnUpdate(DeltaTime dt);
	void Render();
	~MaterialEditor();
private:
	void PreviewMaterial();
	void DrawCanvas();
	void DrawNodes();
	void DrawDragPin();
	void DrawLine(ImVec2 lineStart, ImVec2 lineEnd, bool startIsInputPin, bool connectionIsDisabled);
	void DrawNodeConnections();
	void ShowEditMaterialBaseParameters();
	void ShowEditMaterialBaseSettings();
	void ShowAddNodeOptions(ImVec2 mousePosInCanvas);
	void ShowNodeEditOptions(std::shared_ptr<Node> node);
	bool NodeExists(IcePick::UUID nodeId);
	ImVec2 CalculateNodeSize(std::shared_ptr<Node> node);
	ImVec2 CalculateNodePosition(std::shared_ptr<Node> node);
	ImVec2 CalculatePinPosition(std::shared_ptr<Node> node, unsigned int pinIndex, bool isInputPin);
	std::shared_ptr<Node> FindNodeById(IcePick::UUID nodeId);
	void ConnectActivePin(std::shared_ptr<Node> destinationNode, unsigned int destinationPinIndex, bool destinationIsInputPin);

	// Disconnecting an input pin will disconnect the output pin linked to it
	// Disconnecting an output pin will disconnect all input pins linked to it
	void DisconnectPins(std::shared_ptr<Node> node, unsigned int pinIndex, bool isInputPin);
	void DeleteNode(IcePick::UUID nodeId);

	// Material creation
	bool m_GraphStateChanged = false;
	bool m_AutoCompileGraph = true;
	void CompileMaterial();
	std::string CreateShaderFromGraph(std::stringstream& ss, std::shared_ptr<Node> node, unsigned int outputPinIndex, int recursiveDepth);
	IcePickRenderer::ShaderSource GetShaderSourceFromGraph();

	bool m_Open = false;
	IcePick::EngineAPI m_EngineAPI;
	const char* m_ID = "Material Editor";

	std::filesystem::path m_EditMaterialBasePath;
	IcePick::UUID m_EditMaterialShaderId = IcePick::UUID::Unitialised();
	IcePick::UUID m_EditMaterialBaseId = IcePick::UUID::Unitialised();
	IcePick::UUID m_MaterialEditorMaterialBaseId = IcePick::UUID::Unitialised();
	IcePick::UUID m_MaterialEditorMaterialInstanceId = IcePick::UUID::Unitialised();

	IcePick::UUID m_MaterialEditorShaderId = IcePick::UUID::Unitialised();
	IcePick::MaterialBase m_MaterialEditorMaterialBase;
	IcePick::MaterialInstance m_MaterialEditorMaterialInstance;
	std::string m_MaterialEditorFragmentShaderSourceTemplate;
	std::vector<std::string> m_MaterialSurfaceVertexShaderSources;

	bool m_PinActive = false; //dragging a node pin
	bool m_IsInputPin = false;
	unsigned int m_SourcePinIndex = 0;
	IcePick::UUID m_SourcePinNodeId = IcePick::UUID::Unitialised();
	IcePick::UUID m_RenameNodeId = IcePick::UUID::Unitialised();
	Graph m_EditMaterialNodeGraph;

	ImVec2 m_CanvasScreenPos;
	ImVec2 m_CanvasScrolling;
	ImVec2 m_CanvasSize;

	// Preview render variables
	const int previewImageSize = 300;
	float viewRadius = 3.0f;
	float viewAzimuth = 0.0f;
	float viewElevation = 0.0f;
	bool previewWindowRightClicked = false;
	bool lockCursorFirstFrame = false;
	EditorRenderer m_Renderer;
	std::vector<IcePick::MeshRendererComponent> m_PreviewMeshes;
	IcePickRenderer::VertexArray* m_TerrainPreviewVertexArray = nullptr;

	// Node render variables
	NodeRenderInfo m_RenderInfo;
};