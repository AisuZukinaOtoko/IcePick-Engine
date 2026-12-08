#include "Render Systems/Renderer.h"
#include "Render Systems/Vertex.h"
#include "Render Systems/VertexLayout.h"
#include "Scene Systems/SceneUtils.h"
#include "MaterialEditor.h"
#include "Nodes/Nodes.h"
#include "imgui-docking/imgui.h"
#include "LogSystem.h"
#include "Utilities/Assert.h"
#include "../Utils/Serialize.h"

static bool RenameNodeTextNeedsFocus = false;

static const char* MaterialSurfaceTypeToString(IcePick::MaterialBase::MaterialSurfaceType MaterialSurfaceType) {
    switch (MaterialSurfaceType) {
        case IcePick::MaterialBase::MaterialSurfaceType::STATIC_MESH:
        return "Static Mesh";
        case IcePick::MaterialBase::MaterialSurfaceType::SKELETAL_MESH:
        return "Skeletal Mesh";
        case IcePick::MaterialBase::MaterialSurfaceType::TERRAIN_MESH:
            return "Terrain Mesh";
    default:
        return "Error";
    }
}

static const char* MaterialShadingModelToString(IcePick::MaterialBase::MaterialShadingModel materialShadingModel) {
    switch (materialShadingModel) {
    case IcePick::MaterialBase::MaterialShadingModel::UNLIT:
        return "Unlit";
    case IcePick::MaterialBase::MaterialShadingModel::PHONG_SHADING:
        return "Phong Shading";
    case IcePick::MaterialBase::MaterialShadingModel::PBR:
        return "Physically Based";
    default:
        return "Error";
    }
}

static void CopyAvailableMaterialInstanceData(IcePick::MaterialInstance& sourceMaterialInstance, IcePick::MaterialInstance& targetMaterialInstance) {
    for (auto& textureParameter : targetMaterialInstance.InstanceTextureData) {
        textureParameter.Data = sourceMaterialInstance.GetMaterialInstanceTextureId(textureParameter.MaterialBaseDataId);
    }
    
    for (auto& floatParameter : targetMaterialInstance.InstanceFloatData) {
        floatParameter.Data = sourceMaterialInstance.GetMaterialInstanceFloatParameter(floatParameter.MaterialBaseDataId);
    }

    for (auto& vec2Parameter : targetMaterialInstance.InstanceVec2Data) {
        vec2Parameter.Data = sourceMaterialInstance.GetMaterialInstanceVec2Parameter(vec2Parameter.MaterialBaseDataId);
    }

    for (auto& vec3Parameter : targetMaterialInstance.InstanceVec3Data) {
        vec3Parameter.Data = sourceMaterialInstance.GetMaterialInstanceVec3Parameter(vec3Parameter.MaterialBaseDataId);
    }

    for (auto& vec4Parameter : targetMaterialInstance.InstanceVec4Data) {
        vec4Parameter.Data = sourceMaterialInstance.GetMaterialInstanceVec4Parameter(vec4Parameter.MaterialBaseDataId);
    }

    for (auto& colourVec4Parameter : targetMaterialInstance.InstanceColourVec4Data) {
        colourVec4Parameter.Data = sourceMaterialInstance.GetMaterialInstanceColourVec4Parameter(colourVec4Parameter.MaterialBaseDataId);
    }
}

MaterialEditor::MaterialEditor(IcePick::EngineAPI engineAPI) :
	m_EngineAPI(engineAPI),
	m_Renderer(engineAPI)
{
    Pin::InitPins();
    m_CanvasScrolling = ImVec2(0.0f, 0.0f);
    m_Renderer.editorCamera.aspectRatio = 1.0f;
    m_Renderer.Init(previewImageSize, previewImageSize);

    m_PreviewMeshes.reserve(IcePick::MaterialBase::MaterialSurfaceType::MATERIAL_MESH_TYPE_COUNT);
    
    IcePick::ImportSettings importSettings;
    importSettings.LoadSkeleton = true;
    importSettings.LoadMeshAs = IcePick::ImportSettings::MeshType::SKELETAL_MESH;
    m_PreviewMeshes.push_back(m_EngineAPI.LoadMesh("Game Engine/res/Assets/smoothSphere.glb", IcePick::ImportSettings{}));
    m_PreviewMeshes.push_back(m_EngineAPI.LoadMesh("Game Engine/res/Assets/smoothSkinnedSphere.glb", importSettings));

    m_EditMaterialNodeGraph.push_back(std::make_shared<BSDFNode>());

    m_MaterialEditorMaterialBaseId = m_EngineAPI.RegisterMaterialBase(m_MaterialEditorMaterialBase);
    m_MaterialEditorMaterialInstance.MaterialBaseId = m_MaterialEditorMaterialBaseId;
    m_MaterialEditorMaterialInstanceId = m_EngineAPI.RegisterMaterialInstance(m_MaterialEditorMaterialInstance);

    m_MaterialEditorFragmentShaderSourceTemplate = m_EngineAPI.LoadShaderSourceFile("Game Engine/res/shaders/materialTemplate.frag.shader");
    m_MaterialSurfaceVertexShaderSources.reserve(IcePick::MaterialBase::MaterialSurfaceType::MATERIAL_MESH_TYPE_COUNT);
    m_MaterialSurfaceVertexShaderSources.push_back(m_EngineAPI.LoadShaderSourceFile("Game Engine/res/shaders/default.vert.shader"));
    m_MaterialSurfaceVertexShaderSources.push_back(m_EngineAPI.LoadShaderSourceFile("Game Engine/res/shaders/skinning.vert.shader"));
    m_MaterialSurfaceVertexShaderSources.push_back(m_EngineAPI.LoadShaderSourceFile("Game Engine/res/shaders/terrain.vert.shader"));

    unsigned int previewTerrainSize = 4;
    unsigned int previewTerrainUnitsPerMetre = 20;
    unsigned int resolution = previewTerrainSize * previewTerrainUnitsPerMetre;
    std::vector<IcePickRenderer::TerrainVertex3D> vertexBuffer(resolution * resolution);
    std::vector<unsigned int> indexBuffer;
    IcePick::GenerateTerrainVertexData(vertexBuffer, indexBuffer, previewTerrainSize, previewTerrainUnitsPerMetre);
    m_TerrainPreviewVertexArray = new IcePickRenderer::VertexArray(
        vertexBuffer.data(),
        vertexBuffer.size() * sizeof(IcePickRenderer::TerrainVertex3D),
        indexBuffer.data(),
        indexBuffer.size(),
        IcePickRenderer::TerrainVertex3D::GetVertexLayout(),
        IcePickRenderer::VertexType::TERRAIN_VERTEX
    );

    IcePickRenderer::ShaderSource newShaderSource = GetShaderSourceFromGraph();
    m_MaterialEditorShaderId = m_EngineAPI.CreateShaderFromSource(newShaderSource);
    m_MaterialEditorMaterialBase.ShaderId = m_MaterialEditorShaderId;
}

void MaterialEditor::SetEditMaterial(std::filesystem::path materialBasePath) {
	m_Open = true;

    m_EditMaterialBasePath = materialBasePath;
    m_EditMaterialBaseId = m_EngineAPI.LoadMaterialBaseFromAsset(m_EditMaterialBasePath);
    const IcePick::MaterialBase& editMaterialBase = m_EngineAPI.GetMaterialBase(m_EditMaterialBaseId);
    m_EditMaterialShaderId = editMaterialBase.ShaderId;

    m_MaterialEditorMaterialBase.SurfaceType = editMaterialBase.SurfaceType;
    m_MaterialEditorMaterialBase.ShadingModel = editMaterialBase.ShadingModel;

    m_EditMaterialNodeGraph.clear();
    m_EditMaterialNodeGraph = LoadMaterialBaseEditorData(materialBasePath, nullptr);

    // material graph should never have 0 nodes
    if (!m_EditMaterialNodeGraph.size()) {
        m_EditMaterialNodeGraph.push_back(std::make_shared<BSDFNode>());
    }

    // Centre the graph around the bsdf node
    m_CanvasScrolling.x = (m_CanvasSize.x / 2.0f) - m_EditMaterialNodeGraph[0]->CanvasPosition.x;
    m_CanvasScrolling.y = (m_CanvasSize.y / 2.0f) - m_EditMaterialNodeGraph[0]->CanvasPosition.y;

    m_MaterialEditorMaterialBase.ClearMaterialBaseData();
    m_MaterialEditorMaterialInstance.ClearMaterialInstanceData();
    CompileMaterial();
}

void MaterialEditor::OnUpdate(DeltaTime dt) {
    glm::vec2 mouseDelta = (previewWindowRightClicked) ? m_EngineAPI.GetMouseDelta() : glm::vec2(0.0f, 0.0f);
    if (lockCursorFirstFrame) {
        mouseDelta = glm::vec2(0.0f, 0.0f);
        lockCursorFirstFrame = false;
    }
    float mouseSensitivity = 0.01f;

    viewAzimuth -= mouseDelta.x * mouseSensitivity;
    viewElevation += mouseDelta.y * mouseSensitivity;
    viewElevation = glm::clamp(viewElevation, -1.5f, 1.5f);

    glm::vec3& position = m_Renderer.editorCamera.cameraPosition;
    position.x = viewRadius * cos(viewElevation) * sin(viewAzimuth);
    position.y = viewRadius * sin(viewElevation);
    position.z = viewRadius * cos(viewElevation) * cos(viewAzimuth);

    glm::vec3 cameraFront = glm::vec3(0.0f) - position;
    m_Renderer.editorCamera.cameraFront = glm::normalize(cameraFront);
}

void MaterialEditor::Render() {
	if (!m_Open) {
		return;
	}

	ImGui::Begin(m_ID, &m_Open, ImGuiWindowFlags_NoCollapse);

	if (ImGui::BeginTable("Material", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable)) {
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

		ImGui::TableNextRow(ImGuiTableRowFlags_None);
		ImGui::TableNextColumn();

        PreviewMaterial();
		ImGui::Image((void*)m_Renderer.GetRenderTexture(), ImVec2(previewImageSize, previewImageSize), ImVec2(0, 1), ImVec2(1, 0));
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && ImGui::IsItemHovered()) {
            IcePickRenderer::RequestCursorLock();
            previewWindowRightClicked = true;
            lockCursorFirstFrame = true;
        }
        else if (ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
            IcePickRenderer::RequestCursorUnlock();
            previewWindowRightClicked = false;
        }

        ImGui::Checkbox("Auto compile graph", &m_AutoCompileGraph);
        ImGui::SameLine();
        if (ImGui::Button("Compile graph")) {
            CompileMaterial();
        }

        if (ImGui::Button("Save Material")) {
            IP_LOG("Saved material base.");
            IcePickRenderer::ShaderSource newShaderSource = GetShaderSourceFromGraph();
            IcePick::MaterialBase saveMaterialBase = m_MaterialEditorMaterialBase;
            saveMaterialBase.Id = m_EditMaterialBaseId;
            saveMaterialBase.ShaderId = m_EditMaterialShaderId;

            m_EngineAPI.UpdateShaderWithSource(m_EditMaterialShaderId, newShaderSource);
            m_EngineAPI.UpdateMaterialBase(m_EditMaterialBaseId, saveMaterialBase);
            SerializeMaterialBase(m_EditMaterialBasePath, saveMaterialBase, m_EditMaterialNodeGraph, newShaderSource);
        }

        ImGui::Separator();

        if (ImGui::BeginTabBar("MaterialTabBar", ImGuiTabBarFlags_None)) {
            if (ImGui::BeginTabItem("Parameters")) {
                ShowEditMaterialBaseParameters();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Settings")) {
                ShowEditMaterialBaseSettings();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        

		ImGui::TableNextColumn();
		DrawCanvas();
		ImGui::EndTable();
	}
	ImGui::End();
}

void MaterialEditor::PreviewMaterial() {
    bool nodeChangesMade = false;
    for (auto& node : m_EditMaterialNodeGraph) {
        if (node->MaterialBaseStateChanged || node->MaterialInstanceStateChanged) {
            nodeChangesMade = true;
            node->MaterialBaseStateChanged = false;
            node->MaterialInstanceStateChanged = false;
        }
    }

    if (m_AutoCompileGraph && (m_GraphStateChanged || nodeChangesMade)) {
        CompileMaterial();
        m_GraphStateChanged = false;
    }

    m_Renderer.Clear();

    viewRadius = (m_MaterialEditorMaterialBase.SurfaceType == IcePick::MaterialBase::MaterialSurfaceType::TERRAIN_MESH) ? 4.0f : 3.0f;

    m_Renderer.BeginRenderPass();
    if (m_TerrainPreviewVertexArray && (m_MaterialEditorMaterialBase.SurfaceType == IcePick::MaterialBase::MaterialSurfaceType::TERRAIN_MESH)) {
        IcePickRenderer::ShaderProgram& terrainMaterialShaderProgram = m_EngineAPI.GetShaderProgram(m_MaterialEditorMaterialBase.ShaderId);
        terrainMaterialShaderProgram.SetUniformFloat("u_HeightScale", 0.5f);
        terrainMaterialShaderProgram.SetUniformFloat("u_TexelSize", 1.0f / (4 * 20));

        const IcePickRenderer::Texture& heightMapTexture = m_EngineAPI.GetTexture(IcePick::UUID::Unitialised()); // Use default texture as height map for material previews
        heightMapTexture.Bind(m_MaterialEditorMaterialBase.MaterialTextures.size());
        terrainMaterialShaderProgram.SetUniformInt32("u_HeightFieldTextureUnit", m_MaterialEditorMaterialBase.MaterialTextures.size());

        m_MaterialEditorMaterialBase.BindMaterialInstanceParameters(m_EngineAPI, m_MaterialEditorMaterialInstance);

        IcePickRenderer::DrawMesh(*m_TerrainPreviewVertexArray, terrainMaterialShaderProgram);
    }
    else {
        IcePick::MeshRendererComponent& previewMesh = m_PreviewMeshes[m_MaterialEditorMaterialBase.SurfaceType];
        previewMesh.MaterialSlots[0] = m_MaterialEditorMaterialInstanceId;
        glm::mat4 modelMatrix = glm::mat4(1.0f);

        m_Renderer.RenderMesh(previewMesh, modelMatrix);
    }

    m_Renderer.EndRenderPass();
}

void MaterialEditor::DrawCanvas() {
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));      // Disable padding
	ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(50, 50, 50, 255));  // Set a background color
	ImGui::BeginChild("canvas", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    ImVec2 canvas_p0 = ImGui::GetCursorScreenPos();      // ImDrawList API uses screen coordinates!
    m_CanvasScreenPos = canvas_p0;
    ImVec2 canvas_sz = ImGui::GetContentRegionAvail();   // Resize canvas to what's available
    m_CanvasSize = canvas_sz;
    if (canvas_sz.x < 50.0f)
        canvas_sz.x = 50.0f;
    if (canvas_sz.y < 50.0f)
        canvas_sz.y = 50.0f;
    ImVec2 canvas_p1 = ImVec2(canvas_p0.x + canvas_sz.x, canvas_p0.y + canvas_sz.y);

    // Draw background color
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(canvas_p0, canvas_p1, IM_COL32(50, 50, 50, 255));

    // This will catch our interactions
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("canvas", canvas_sz, ImGuiButtonFlags_MouseButtonRight);
    const bool is_hovered = ImGui::IsItemHovered(); // Hovered
    const bool is_active = ImGui::IsItemActive();   // Held
    const ImVec2 origin(canvas_p0.x + m_CanvasScrolling.x, canvas_p0.y + m_CanvasScrolling.y); // Lock scrolled origin
    const ImVec2 mouse_pos_in_canvas(io.MousePos.x - origin.x, io.MousePos.y - origin.y);

    // Pan (we use a zero mouse threshold when there's no context menu)
    // You may decide to make that threshold dynamic based on whether the mouse is hovering something etc.
    if (is_active && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        m_CanvasScrolling.x += io.MouseDelta.x;
        m_CanvasScrolling.y += io.MouseDelta.y;
    }

    // Context menu (under default mouse threshold)
    ImVec2 drag_delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Right);
    if (drag_delta.x == 0.0f && drag_delta.y == 0.0f)
        ImGui::OpenPopupOnItemClick("context", ImGuiPopupFlags_MouseButtonRight);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(5, 5));
    if (ImGui::BeginPopup("context")) {
        ShowAddNodeOptions(mouse_pos_in_canvas);
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();

    // Draw grid + all lines in the canvas
    draw_list->PushClipRect(canvas_p0, canvas_p1, true);
    const float GRID_STEP = 64.0f;
    for (float x = fmodf(m_CanvasScrolling.x, GRID_STEP); x < canvas_sz.x; x += GRID_STEP)
        draw_list->AddLine(ImVec2(canvas_p0.x + x, canvas_p0.y), ImVec2(canvas_p0.x + x, canvas_p1.y), IM_COL32(200, 200, 200, 40));
    for (float y = fmodf(m_CanvasScrolling.y, GRID_STEP); y < canvas_sz.y; y += GRID_STEP)
        draw_list->AddLine(ImVec2(canvas_p0.x, canvas_p0.y + y), ImVec2(canvas_p1.x, canvas_p0.y + y), IM_COL32(200, 200, 200, 40));

    DrawNodeConnections();
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(5, 5));
    DrawNodes();
    ImGui::PopStyleVar();
    

    draw_list->PopClipRect();

	ImGui::PopStyleColor();
	ImGui::PopStyleVar();
	ImGui::EndChild();
}

void MaterialEditor::DrawNodes() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 offset = m_CanvasScreenPos;
    ImVec2 mousePos = ImGui::GetMousePos();
    bool mousePressed = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    bool mouseReleased = ImGui::IsMouseReleased(ImGuiMouseButton_Left);

    for (int i = 0; i < m_EditMaterialNodeGraph.size(); i++) {
        ImGui::PushID(i);
        std::shared_ptr<Node> node = m_EditMaterialNodeGraph[i];

        ImVec2 nodePosition = CalculateNodePosition(node);
        ImVec2 nodeSize = CalculateNodeSize(node);

        bool nodeStateIsValid = node->NodeStateValid();
        bool nodeIsVisited = node->IsNodeVisited();
        ImU32 borderColour = (nodeStateIsValid) ? IM_COL32(150, 150, 150, 255) : IM_COL32(200, 0, 0, 255);
        ImU32 backgroundColour = (nodeIsVisited) ? m_RenderInfo.NodeBgColour : m_RenderInfo.DisabledNodeBgColour;
        ImU32 headerColour = (nodeIsVisited) ? node->NodeHeaderColour : IM_COL32(60, 60, 60, 255);
        ImU32 labelColour = (nodeIsVisited) ? m_RenderInfo.LabelColour : m_RenderInfo.DisabledLabelColour;
        ImU32 pinColourHovered = (nodeIsVisited) ? m_RenderInfo.NodePinColourHovered : m_RenderInfo.DisabledNodePinColourHovered;
        float nodeBorderWidth = 2.0f;

        draw_list->AddRectFilled(ImVec2(nodePosition.x - nodeBorderWidth, nodePosition.y - nodeBorderWidth), ImVec2(nodePosition.x + nodeSize.x + nodeBorderWidth, nodePosition.y + nodeSize.y + nodeBorderWidth), borderColour, m_RenderInfo.NodeCornerRounding, ImDrawFlags_RoundCornersAll);
        draw_list->AddRectFilled(nodePosition, ImVec2(nodePosition.x + nodeSize.x, nodePosition.y + nodeSize.y), backgroundColour, m_RenderInfo.NodeCornerRounding, ImDrawFlags_RoundCornersAll);
        draw_list->AddRectFilled(nodePosition, ImVec2(nodePosition.x + nodeSize.x, nodePosition.y + m_RenderInfo.NodeHeaderHeight), headerColour, m_RenderInfo.NodeCornerRounding, ImDrawFlags_RoundCornersTop);

        ImVec2 nodeTitleTextSize = ImGui::CalcTextSize(node->NodeName.c_str());
        ImVec2 nodeTitleTextPosition = ImVec2(nodePosition.x + m_RenderInfo.LabelPadding, nodePosition.y + ((m_RenderInfo.NodeHeaderHeight - nodeTitleTextSize.y) / 2.0f));
        if (node->Id != m_RenameNodeId)
            draw_list->AddText(NULL, 20.0f, nodeTitleTextPosition, labelColour, node->NodeName.c_str());

        ImGui::SetCursorScreenPos(nodePosition);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("nodeHeader", ImVec2(nodeSize.x, m_RenderInfo.NodeHeaderHeight), ImGuiButtonFlags_MouseButtonLeft);
        const bool nodeHeaderHovered = ImGui::IsItemHovered();
        const bool nodeHeaderHeld = ImGui::IsItemActive();
        const bool nodeHeaderRightClicked = nodeHeaderHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);

        char inputTextBuffer[30] = {};
        if (node->Id == m_RenameNodeId) {
            ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(25, 25, 25, 120));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 12.0f);

            ImGui::SetCursorScreenPos(ImVec2(nodeTitleTextPosition.x, nodeTitleTextPosition.y - (m_RenderInfo.LabelPadding / 2.0f)));
            ImGui::SetNextItemWidth(node->NodeWidth - (m_RenderInfo.LabelPadding * 2));
            if (RenameNodeTextNeedsFocus) {
                ImGui::SetKeyboardFocusHere();
                RenameNodeTextNeedsFocus = false;
            }
            ImGui::InputText("##RenameNodeTextInput", inputTextBuffer, sizeof(inputTextBuffer));
            if (ImGui::IsItemDeactivated()) {
                node->NodeName = inputTextBuffer;
                m_RenameNodeId = IcePick::UUID::Unitialised();
                m_GraphStateChanged = true; //to update the labels on the parameter edit widgets
            }

            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
        }

        if (nodeHeaderRightClicked) {
            ImGui::OpenPopup("NODE_OPTIONS");
        }

        if (ImGui::BeginPopup("NODE_OPTIONS")) {
            ShowNodeEditOptions(node);
            ImGui::EndPopup();
        }

        bool showInputPins = (!node->nodeIsParameter) || (node->nodeIsParameter && (node->GetNodeType() == "texture"));

        for (int j = 0; (j < node->InputPins.size()) && showInputPins; j++) {
            ImGui::PushID(j);
            ImVec2 pinPosition = CalculatePinPosition(node, j, true);

            bool pinUsedInNode = node->InputPins[j].PinIsUsedByNode;
            ImU32 pinColour = (nodeIsVisited && pinUsedInNode) ? m_RenderInfo.NodePinColour : m_RenderInfo.DisabledNodePinColour;
            ImU32 textColour = (pinUsedInNode) ? labelColour : m_RenderInfo.DisabledNodePinColour;

            std::string& label = node->InputPins[j].Label;
            ImVec2 labelSize = ImGui::CalcTextSize(label.c_str());
            ImVec2 labelPosition = ImVec2(pinPosition.x + m_RenderInfo.PinRadius + m_RenderInfo.LabelPadding, pinPosition.y - (labelSize.y / 2.0f));
            draw_list->AddText(labelPosition, textColour, label.c_str());

            bool mouseInRectX = (mousePos.x > pinPosition.x - m_RenderInfo.PinRadius) && (mousePos.x < labelPosition.x + labelSize.x);
            bool mouseInRectY = (mousePos.y > labelPosition.y) && (mousePos.y < labelPosition.y + labelSize.y);
            bool currentPinHovered = mouseInRectX && mouseInRectY;

            ImU32 colour = (currentPinHovered) ? pinColourHovered : pinColour;
            draw_list->AddCircleFilled(pinPosition, m_RenderInfo.PinRadius, colour, m_RenderInfo.PinSegments);
            bool pinShouldBeFilled = (node->InputPins[j].ConnectedNodeId == IcePick::UUID::Unitialised()) && !(m_SourcePinIndex == j && m_SourcePinNodeId == node->Id && m_IsInputPin && m_PinActive);
            if (pinShouldBeFilled)
                draw_list->AddCircleFilled(pinPosition, m_RenderInfo.PinRadius - 2.0f, m_RenderInfo.NodeBgColour, m_RenderInfo.PinSegments);

            ImVec2 cursorPos = ImVec2(pinPosition.x - m_RenderInfo.PinRadius, pinPosition.y - m_RenderInfo.PinRadius);
            ImGui::SetCursorScreenPos(cursorPos);
            ImGui::InvisibleButton("inputNodePin", ImVec2(labelPosition.x + labelSize.x - cursorPos.x, labelSize.y), ImGuiButtonFlags_MouseButtonLeft);
            bool currentPinActive = ImGui::IsItemActive();


            if (currentPinActive) {
                m_PinActive = true;
                m_SourcePinIndex = j;
                m_IsInputPin = true;
                m_SourcePinNodeId = node->Id;
                DrawDragPin();
            }

            if (currentPinHovered && mouseReleased && m_PinActive) {
                ConnectActivePin(node, j, true);
            }

            if (ImGui::IsKeyDown(ImGuiKey_LeftShift) && currentPinHovered && mousePressed) {
                DisconnectPins(node, j, true);
            }

            ImGui::PopID();
        }

        for (int j = 0; j < node->OutputPins.size(); j++) {
            ImGui::PushID(j);
            ImVec2 pinPosition = CalculatePinPosition(node, j, false);

            ImU32 pinColour = (nodeIsVisited) ? m_RenderInfo.NodePinColour : m_RenderInfo.DisabledNodePinColour;

            std::string& label = node->OutputPins[j].Label;
            ImVec2 labelSize = ImGui::CalcTextSize(label.c_str());
            ImVec2 labelPosition = ImVec2(pinPosition.x - m_RenderInfo.PinRadius - m_RenderInfo.LabelPadding - labelSize.x, pinPosition.y - (labelSize.y / 2.0f));
            draw_list->AddText(labelPosition, labelColour, label.c_str());

            bool mouseInRectX = (mousePos.x < (pinPosition.x + m_RenderInfo.PinRadius)) && (mousePos.x > labelPosition.x);
            bool mouseInRectY = (mousePos.y > labelPosition.y) && (mousePos.y < labelPosition.y + labelSize.y);
            bool currentPinHovered = mouseInRectX && mouseInRectY;

            ImU32 colour = (currentPinHovered) ? pinColourHovered : pinColour;
            draw_list->AddCircleFilled(pinPosition, m_RenderInfo.PinRadius, colour, m_RenderInfo.PinSegments);
            bool pinShouldBeFilled = (node->OutputPins[j].ConnectedNodeIds.size() == 0) && !(m_SourcePinIndex == j && m_SourcePinNodeId == node->Id && !m_IsInputPin && m_PinActive);
            if (pinShouldBeFilled)
                draw_list->AddCircleFilled(pinPosition, m_RenderInfo.PinRadius - 2.0f, m_RenderInfo.NodeBgColour, m_RenderInfo.PinSegments);

            ImGui::SetCursorScreenPos(labelPosition);
            ImGui::InvisibleButton("outputNodePin", ImVec2(pinPosition.x + m_RenderInfo.PinRadius - labelPosition.x, labelSize.y), ImGuiButtonFlags_MouseButtonLeft);
            bool currentPinActive = ImGui::IsItemActive();


            if (currentPinActive) {
                m_PinActive = true;
                m_SourcePinIndex = j;
                m_IsInputPin = false;
                m_SourcePinNodeId = node->Id;
                DrawDragPin();
            }

            if (currentPinHovered && mouseReleased && m_PinActive) {
                ConnectActivePin(node, j, false);
            }

            if (ImGui::IsKeyDown(ImGuiKey_LeftShift) && currentPinHovered && mousePressed) {
                DisconnectPins(node, j, false);
            }

            ImGui::PopID();
        }

        node->CustomRendering(m_EngineAPI, m_RenderInfo, m_CanvasScreenPos, m_CanvasScrolling);

        // Only update node position at the end to avoid inconsistencies with pins
        if (nodeHeaderHeld && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            node->CanvasPosition.x += io.MouseDelta.x;
            node->CanvasPosition.y += io.MouseDelta.y;
        }

        ImGui::PopID();
    }

    if (mouseReleased)
        m_PinActive = false;
}

void MaterialEditor::DrawDragPin() {
    if (!m_PinActive)
        return;

    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    std::shared_ptr<Node> node = FindNodeById(m_SourcePinNodeId);
    ImVec2 lineP1 = CalculatePinPosition(node, m_SourcePinIndex, m_IsInputPin);
    ImVec2 lineP4 = ImGui::GetMousePos();

    DrawLine(lineP1, lineP4, m_IsInputPin, !node->IsNodeVisited());
}

void MaterialEditor::DrawLine(ImVec2 lineStart, ImVec2 lineEnd, bool startIsInputPin, bool connectionIsDisabled) {
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    int sign = (startIsInputPin) ? -1 : 1;
    float innerPointXOffset = std::abs(lineEnd.x - lineStart.x) / 3.0f + 10.0f;
    float innerPointYOffset = (lineEnd.y - lineStart.y) / 8.0f;
    innerPointYOffset = 0;
    
    ImVec2 lineP2 = ImVec2(lineStart.x + innerPointXOffset * sign, lineStart.y + innerPointYOffset);
    ImVec2 lineP3 = ImVec2(lineEnd.x - innerPointXOffset * sign, lineEnd.y - innerPointYOffset);
    ImU32 lineColour = (connectionIsDisabled) ? m_RenderInfo.DisabledNodePinColour : m_RenderInfo.NodePinColour;

    draw_list->AddBezierCubic(lineStart, lineP2, lineP3, lineEnd, lineColour, m_RenderInfo.LineThickness, m_RenderInfo.LineSegments);
}

void MaterialEditor::DrawNodeConnections() {
    for (std::shared_ptr<Node> node : m_EditMaterialNodeGraph) {
        for (int i = 0; i < node->InputPins.size(); i++) {
            InputPin& nodeInputPin = node->InputPins[i];
            if (nodeInputPin.ConnectedNodeId == IcePick::UUID::Unitialised()) // not connected to any node
                continue;

            std::shared_ptr<Node> connectedOutputNode = FindNodeById(nodeInputPin.ConnectedNodeId);
            unsigned int connectedOutputPinIndex = nodeInputPin.ConnectedPinIndex;

            ImVec2 inputPinLocation = CalculatePinPosition(node, i, true);
            ImVec2 outputPinLocation = CalculatePinPosition(connectedOutputNode, connectedOutputPinIndex, false);
            bool connectionIsActive = node->IsNodeVisited() && connectedOutputNode->IsNodeVisited();

            DrawLine(inputPinLocation, outputPinLocation, true, !connectionIsActive);
        }
    }
}

void MaterialEditor::ShowEditMaterialBaseParameters() {
    ImGui::BeginChild("EditMaterialBaseParameters");
    if (ImGui::BeginTable("Material Base Barameters", 1)) {
        ImGui::TableNextRow(ImGuiTableRowFlags_None);
        ImGui::TableSetColumnIndex(0);

        ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;
        // Float Parameters
        for (int i = 0; i < m_MaterialEditorMaterialInstance.InstanceFloatData.size(); i++) {
            ImGui::PushID(i);
            auto& instanceFloatData = m_MaterialEditorMaterialInstance.InstanceFloatData[i];

            if (ImGui::BeginTable("Instance Float Parameter", 2, tableFlags)) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None);
                ImGui::TableNextColumn();

                std::string parameterName = "Float parameter.";
                for (const auto& baseFloatData : m_MaterialEditorMaterialBase.MaterialFloatParameters) {
                    if (baseFloatData.Id == instanceFloatData.MaterialBaseDataId) {
                        parameterName = baseFloatData.DisplayName;
                    }
                }
                ImGui::Text(parameterName.c_str());
                ImGui::TableNextColumn();

                ImGui::SetNextItemWidth(-FLT_MIN); // Use all available horizontal space
                if (ImGui::DragFloat("##Material Instance Float", &instanceFloatData.Data, 0.005)) {
                    m_EngineAPI.UpdateMaterialInstance(m_MaterialEditorMaterialInstanceId, m_MaterialEditorMaterialInstance); // update material editor instance for updated previews
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }

        // Vec2 Parameters
        for (int i = 0; i < m_MaterialEditorMaterialInstance.InstanceVec2Data.size(); i++) {
            ImGui::PushID(i);
            auto& instanceVec2Data = m_MaterialEditorMaterialInstance.InstanceVec2Data[i];

            if (ImGui::BeginTable("Instance Vec2 Parameter", 2, tableFlags)) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None);
                ImGui::TableNextColumn();

                std::string parameterName = "Vec2 parameter.";
                for (const auto& baseVec2Data : m_MaterialEditorMaterialBase.MaterialVec2Parameters) {
                    if (baseVec2Data.Id == instanceVec2Data.MaterialBaseDataId) {
                        parameterName = baseVec2Data.DisplayName;
                    }
                }
                ImGui::Text(parameterName.c_str());
                ImGui::TableNextColumn();

                ImGui::SetNextItemWidth(-FLT_MIN); // Use all available horizontal space
                if (ImGui::DragFloat2("##Material Instance Vec2", &instanceVec2Data.Data[0], 0.005)) {
                    m_EngineAPI.UpdateMaterialInstance(m_MaterialEditorMaterialInstanceId, m_MaterialEditorMaterialInstance); // update material editor instance for updated previews
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }

        // Vec3 Parameters
        for (int i = 0; i < m_MaterialEditorMaterialInstance.InstanceVec3Data.size(); i++) {
            ImGui::PushID(i);
            auto& instanceVec3Data = m_MaterialEditorMaterialInstance.InstanceVec3Data[i];

            if (ImGui::BeginTable("Instance Vec3 Parameter", 2, tableFlags)) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None);
                ImGui::TableNextColumn();

                std::string parameterName = "Vec3 parameter.";
                for (const auto& baseVec3Data : m_MaterialEditorMaterialBase.MaterialVec3Parameters) {
                    if (baseVec3Data.Id == instanceVec3Data.MaterialBaseDataId) {
                        parameterName = baseVec3Data.DisplayName;
                    }
                }
                ImGui::Text(parameterName.c_str());
                ImGui::TableNextColumn();

                ImGui::SetNextItemWidth(-FLT_MIN); // Use all available horizontal space
                if (ImGui::DragFloat3("##Material Instance Vec3", &instanceVec3Data.Data[0], 0.005)) {
                    m_EngineAPI.UpdateMaterialInstance(m_MaterialEditorMaterialInstanceId, m_MaterialEditorMaterialInstance); // update material editor instance for updated previews
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }

        // Vec4 Parameters
        for (int i = 0; i < m_MaterialEditorMaterialInstance.InstanceVec4Data.size(); i++) {
            ImGui::PushID(i);
            auto& instanceVec4Data = m_MaterialEditorMaterialInstance.InstanceVec4Data[i];

            if (ImGui::BeginTable("Instance Vec4 Parameter", 2, tableFlags)) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None);
                ImGui::TableNextColumn();

                std::string parameterName = "Vec4 parameter.";
                for (const auto& baseVec4Data : m_MaterialEditorMaterialBase.MaterialVec4Parameters) {
                    if (baseVec4Data.Id == instanceVec4Data.MaterialBaseDataId) {
                        parameterName = baseVec4Data.DisplayName;
                    }
                }
                ImGui::Text(parameterName.c_str());
                ImGui::TableNextColumn();

                ImGui::SetNextItemWidth(-FLT_MIN); // Use all available horizontal space
                if (ImGui::DragFloat4("##Material Instance Vec4", &instanceVec4Data.Data[0], 0.005)) {
                    m_EngineAPI.UpdateMaterialInstance(m_MaterialEditorMaterialInstanceId, m_MaterialEditorMaterialInstance); // update material editor instance for updated previews
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }

        // ColourVec4 Parameters
        for (int i = 0; i < m_MaterialEditorMaterialInstance.InstanceColourVec4Data.size(); i++) {
            ImGui::PushID(i);
            auto& instanceColourVec4Data = m_MaterialEditorMaterialInstance.InstanceColourVec4Data[i];

            if (ImGui::BeginTable("Instance ColourVec4 Parameter", 2, tableFlags)) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None);
                ImGui::TableNextColumn();

                std::string parameterName = "Colour parameter.";
                for (const auto& baseColourVec4Data : m_MaterialEditorMaterialBase.MaterialColourVec4Parameters) {
                    if (baseColourVec4Data.Id == instanceColourVec4Data.MaterialBaseDataId) {
                        parameterName = baseColourVec4Data.DisplayName;
                    }
                }
                ImGui::Text(parameterName.c_str());
                ImGui::TableNextColumn();

                ImVec4 colourParameter{ instanceColourVec4Data.Data.r, instanceColourVec4Data.Data.g, instanceColourVec4Data.Data.b, instanceColourVec4Data.Data.a };
                bool openColourEditPopup = ImGui::ColorButton("##Colour Button", colourParameter, 0, ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetFrameHeight()));

                if (openColourEditPopup) {
                    ImGui::OpenPopup("ColourNodeEditPopup");
                }

                if (ImGui::BeginPopup("ColourNodeEditPopup")) {
                    if (ImGui::ColorPicker4("##ColourEdit", (float*)&colourParameter, ImGuiColorEditFlags_AlphaBar)) {
                        instanceColourVec4Data.Data = glm::vec4(colourParameter.x, colourParameter.y, colourParameter.z, colourParameter.w);
                        m_EngineAPI.UpdateMaterialInstance(m_MaterialEditorMaterialInstanceId, m_MaterialEditorMaterialInstance); // update material editor instance for updated previews
                    }
                    ImGui::EndPopup();
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }

        ImGui::EndTable();
    }
    ImGui::EndChild();
}

void MaterialEditor::ShowEditMaterialBaseSettings() {
    ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;
    if (ImGui::BeginTable("Material Base Settings", 2, tableFlags)) {
        ImGui::TableNextRow(ImGuiTableRowFlags_None);

        ImGui::TableNextColumn();
        ImGui::Text("Surface Type");
        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-FLT_MIN); // Use all available horizontal space
        if (ImGui::BeginCombo("##MaterialSurfaceType", MaterialSurfaceTypeToString(m_MaterialEditorMaterialBase.SurfaceType))) {
            for (int i = 0; i < (int)IcePick::MaterialBase::MaterialSurfaceType::MATERIAL_MESH_TYPE_COUNT; ++i) {
                IcePick::MaterialBase::MaterialSurfaceType value = static_cast<IcePick::MaterialBase::MaterialSurfaceType>(i);
                bool selected = (m_MaterialEditorMaterialBase.SurfaceType == value);

                if (ImGui::Selectable(MaterialSurfaceTypeToString(value), selected)) {
                    m_MaterialEditorMaterialBase.SurfaceType = value;
                    CompileMaterial();
                }

                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        ImGui::TableNextRow();

        ImGui::TableNextColumn();
        ImGui::Text("Shading Model");
        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-FLT_MIN); // Use all available horizontal space
        if (ImGui::BeginCombo("##MaterialShadingModel", MaterialShadingModelToString(m_MaterialEditorMaterialBase.ShadingModel))) {
            for (int i = 0; i < (int)IcePick::MaterialBase::MaterialShadingModel::MATERIAL_SHADING_MODEL_COUNT; ++i) {
                IcePick::MaterialBase::MaterialShadingModel value = static_cast<IcePick::MaterialBase::MaterialShadingModel>(i);
                bool selected = (m_MaterialEditorMaterialBase.ShadingModel == value);

                if (ImGui::Selectable(MaterialShadingModelToString(value), selected)) {
                    m_MaterialEditorMaterialBase.ShadingModel = value;
                    CompileMaterial();
                }

                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        
        ImGui::EndTable();
    }
}

void MaterialEditor::ShowAddNodeOptions(ImVec2 mousePosInCanvas) {

    if (ImGui::BeginMenu("Render Nodes")) {
        if (ImGui::MenuItem("Texture Node", NULL, false)) {
            std::shared_ptr<TextureNode> newNode = std::make_shared<TextureNode>(IcePick::UUID::Unitialised());
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Voronoi Noise Node", NULL, false)) {
            std::shared_ptr<VoronoiNoiseNode> newNode = std::make_shared<VoronoiNoiseNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Colour Node", NULL, false)) {
            std::shared_ptr<ColourNode> newNode = std::make_shared<ColourNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Function Nodes")) {

        if (ImGui::MenuItem("Cosine Node", NULL, false)) {
            std::shared_ptr<CosineNode> newNode = std::make_shared<CosineNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Cross Product Node", NULL, false)) {
            std::shared_ptr<CrossProductNode> newNode = std::make_shared<CrossProductNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Dot Product Node", NULL, false)) {
            std::shared_ptr<DotProductNode> newNode = std::make_shared<DotProductNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Fresnel Node", NULL, false)) {
            std::shared_ptr<FresnelNode> newNode = std::make_shared<FresnelNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Length Node", NULL, false)) {
            std::shared_ptr<LengthNode> newNode = std::make_shared<LengthNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Linear Interpolate Node", NULL, false)) {
            std::shared_ptr<LerpNode> newNode = std::make_shared<LerpNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Normalize Node", NULL, false)) {
            std::shared_ptr<NormalizeNode> newNode = std::make_shared<NormalizeNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Power Node", NULL, false)) {
            std::shared_ptr<PowerNode> newNode = std::make_shared<PowerNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Sine Node", NULL, false)) {
            std::shared_ptr<SineNode> newNode = std::make_shared<SineNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Smoothstep Node", NULL, false)) {
            std::shared_ptr<SmoothstepNode> newNode = std::make_shared<SmoothstepNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Step Node", NULL, false)) {
            std::shared_ptr<StepNode> newNode = std::make_shared<StepNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Tangent Node", NULL, false)) {
            std::shared_ptr<TangentNode> newNode = std::make_shared<TangentNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Math Nodes")) {
        if (ImGui::MenuItem("Add Node", NULL, false)) {
            std::shared_ptr<AddNode> newNode = std::make_shared<AddNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Decimal Node", NULL, false)) {
            std::shared_ptr<DecimalNode> newNode = std::make_shared<DecimalNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Divide Node", NULL, false)) {
            std::shared_ptr<DivideNode> newNode = std::make_shared<DivideNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Float Node", NULL, false)) {
            std::shared_ptr<FloatNode> newNode = std::make_shared<FloatNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Multiply Node", NULL, false)) {
            std::shared_ptr<MultiplyNode> newNode = std::make_shared<MultiplyNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("One Minus Node", NULL, false)) {
            std::shared_ptr<OneMinusNode> newNode = std::make_shared<OneMinusNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Split Vector Node", NULL, false)) {
            std::shared_ptr<SplitVectorNode> newNode = std::make_shared<SplitVectorNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Subtract Node", NULL, false)) {
            std::shared_ptr<SubtractNode> newNode = std::make_shared<SubtractNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Vector2 Node", NULL, false)) {
            std::shared_ptr<Vector2Node> newNode = std::make_shared<Vector2Node>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Vector3 Node", NULL, false)) {
            std::shared_ptr<Vector3Node> newNode = std::make_shared<Vector3Node>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Vector4 Node", NULL, false)) {
            std::shared_ptr<Vector4Node> newNode = std::make_shared<Vector4Node>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Input Nodes")) {
        if (ImGui::MenuItem("Camera View Node", NULL, false)) {
            std::shared_ptr<CameraViewNode> newNode = std::make_shared<CameraViewNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Fragment Coordinate Node", NULL, false)) {
            std::shared_ptr<FragmentCoordinateNode> newNode = std::make_shared<FragmentCoordinateNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("Time Node", NULL, false)) {
            std::shared_ptr<TimeNode> newNode = std::make_shared<TimeNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("UV Node", NULL, false)) {
            std::shared_ptr<UVNode> newNode = std::make_shared<UVNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("World Normal Node", NULL, false)) {
            std::shared_ptr<WorldNormalNode> newNode = std::make_shared<WorldNormalNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }

        if (ImGui::MenuItem("World Position Node", NULL, false)) {
            std::shared_ptr<WorldPositionNode> newNode = std::make_shared<WorldPositionNode>();
            newNode->CanvasPosition = mousePosInCanvas;
            m_EditMaterialNodeGraph.push_back(newNode);
        }        

        ImGui::EndMenu();
    }
}

void MaterialEditor::ShowNodeEditOptions(std::shared_ptr<Node> node) {
    std::string nodeParameterToggleText = (node->nodeIsParameter) ? "Demote from parameter" : "Convert to parameter";
    if (ImGui::MenuItem(nodeParameterToggleText.c_str(), NULL, false, node->nodeCanBeParamterized)) {
        node->nodeIsParameter = !node->nodeIsParameter;

        if (node->nodeIsParameter) { // Disconnect all input pins if node is a parameter.
            for (unsigned int pinIndex = 0; pinIndex < node->InputPins.size(); pinIndex++) {
                DisconnectPins(node, pinIndex, true);
            }
        }

        m_GraphStateChanged = true;
    }

    if (ImGui::MenuItem("Rename node", NULL, false)) {
        m_RenameNodeId = node->Id;
        RenameNodeTextNeedsFocus = true;
    }

    if (ImGui::MenuItem("Delete node", NULL, false)) {
        m_GraphStateChanged = true;
        DeleteNode(node->Id);
    }
}

bool MaterialEditor::NodeExists(IcePick::UUID nodeId) {
    for (const std::shared_ptr<Node> node : m_EditMaterialNodeGraph) {
        if (node->Id == nodeId)
            return true;
    }
    return false;
}

ImVec2 MaterialEditor::CalculateNodeSize(std::shared_ptr<Node> node) {
    int maxPins = std::max(node->InputPins.size(), node->OutputPins.size());
    return ImVec2(node->NodeWidth, m_RenderInfo.NodeHeaderHeight + (2 * m_RenderInfo.NodePadding) + (maxPins - 1) * m_RenderInfo.PinYSpacing);
}

ImVec2 MaterialEditor::CalculateNodePosition(std::shared_ptr<Node> node) {
    return ImVec2(node->CanvasPosition.x + m_CanvasScreenPos.x + m_CanvasScrolling.x, node->CanvasPosition.y + m_CanvasScreenPos.y + m_CanvasScrolling.y);
}

ImVec2 MaterialEditor::CalculatePinPosition(std::shared_ptr<Node> node, unsigned int pinIndex, bool isInputPin) {
    ImVec2 nodePosition = CalculateNodePosition(node);
    ImVec2 nodeSize = CalculateNodeSize(node);
    ImVec2 pinPosition =
        (isInputPin) ?
        ImVec2(nodePosition.x, nodePosition.y + m_RenderInfo.NodeHeaderHeight + m_RenderInfo.NodePadding + m_RenderInfo.PinYSpacing * pinIndex) :
        ImVec2(nodePosition.x + nodeSize.x, nodePosition.y + m_RenderInfo.NodeHeaderHeight + m_RenderInfo.NodePadding + m_RenderInfo.PinYSpacing * pinIndex);
    return pinPosition;
}

std::shared_ptr<Node> MaterialEditor::FindNodeById(IcePick::UUID nodeId) {
    for (std::shared_ptr<Node> node : m_EditMaterialNodeGraph) {
        if (node->Id == nodeId)
            return node;
    }

    IP_ASSERT(false, "Invalid Node Id");
    return nullptr;
}

void MaterialEditor::ConnectActivePin(std::shared_ptr<Node> destinationNode, unsigned int destinationPinIndex, bool destinationIsInputPin) {
    m_PinActive = false;
    // trying to connect pins of the same type (input-input, output-output)
    if (destinationIsInputPin == m_IsInputPin)
        return;

    if (destinationNode->Id == m_SourcePinNodeId)
        return;

    if (destinationIsInputPin) {
        std::shared_ptr<Node> sourceNode = FindNodeById(m_SourcePinNodeId);
        if (sourceNode == nullptr) { // how did you achieve this?
            return;
        }

        DisconnectPins(destinationNode, destinationPinIndex, true);

        OutputPin& sourcePin = sourceNode->OutputPins[m_SourcePinIndex];
        sourcePin.ConnectedNodeIds.push_back(destinationNode->Id);
        sourcePin.ConnectedPinIndices.push_back(destinationPinIndex);

        InputPin& destPin = destinationNode->InputPins[destinationPinIndex];
        destPin.ConnectedNodeId = m_SourcePinNodeId;
        destPin.ConnectedPinIndex = m_SourcePinIndex;     
        destPin.ConnectedPinType = sourcePin.Type;
    }
    else {
        std::shared_ptr<Node> sourceNode = FindNodeById(m_SourcePinNodeId);
        if (sourceNode == nullptr) { // how did you achieve this?
            return;
        }

        DisconnectPins(sourceNode, m_SourcePinIndex, true);

        OutputPin& destPin = destinationNode->OutputPins[destinationPinIndex];
        destPin.ConnectedNodeIds.push_back(m_SourcePinNodeId);
        destPin.ConnectedPinIndices.push_back(m_SourcePinIndex);

        InputPin& sourcePin = sourceNode->InputPins[m_SourcePinIndex];
        sourcePin.ConnectedNodeId = destinationNode->Id;
        sourcePin.ConnectedPinIndex = destinationPinIndex;
        sourcePin.ConnectedPinType = destPin.Type;
    }
}

void MaterialEditor::DisconnectPins(std::shared_ptr<Node> node, unsigned int pinIndex, bool isInputPin) {
    m_GraphStateChanged = true;

    if (isInputPin) { // disconnect one connection
        InputPin& pin = node->InputPins[pinIndex];
        IcePick::UUID connectedNodeId = pin.ConnectedNodeId;
        unsigned int connectedPinIndex = pin.ConnectedPinIndex;

        if (!NodeExists(connectedNodeId)) {
            // something weird happened
            return;
        }

        std::shared_ptr<Node> connectedNode = FindNodeById(connectedNodeId);
        OutputPin& connectedPin = connectedNode->OutputPins[connectedPinIndex];
        
        pin.DeleteConnection();
        connectedPin.DeleteConnection(node->Id, pinIndex);
    }
    else { // disconnect every connection
        OutputPin& pin = node->OutputPins[pinIndex];
        for (int connectionIndex = 0; connectionIndex < pin.ConnectedNodeIds.size(); connectionIndex++) {
            IcePick::UUID connectedNodeId = pin.ConnectedNodeIds[connectionIndex];
            unsigned int connectedPinIndex = pin.ConnectedPinIndices[connectionIndex];

            if (!NodeExists(connectedNodeId)) {
                // something weird happened
                continue;
            }

            std::shared_ptr<Node> connectedNode = FindNodeById(connectedNodeId);
            InputPin& connectedInputPin = connectedNode->InputPins[connectedPinIndex];
            connectedInputPin.DeleteConnection();
        }
        pin.ConnectedNodeIds.clear();
        pin.ConnectedPinIndices.clear();
    }
}

void MaterialEditor::DeleteNode(IcePick::UUID nodeId) {
    for (unsigned int i = 1; i < m_EditMaterialNodeGraph.size(); i++) { // Start at index 1 since node at index 0 should never be deleted
        std::shared_ptr<Node>& node = m_EditMaterialNodeGraph[i];
        if (node->Id == nodeId) {
            for (unsigned int pinIndex = 0; pinIndex < node->InputPins.size(); pinIndex++) {
                DisconnectPins(node, pinIndex, true);
            }
            for (unsigned int pinIndex = 0; pinIndex < node->OutputPins.size(); pinIndex++) {
                DisconnectPins(node, pinIndex, false);
            }

            std::shared_ptr<Node> lastNode = m_EditMaterialNodeGraph.back();
            node = lastNode;
            m_EditMaterialNodeGraph.pop_back();
            return;
        }
    }
}

void MaterialEditor::CompileMaterial() {
    IcePickRenderer::ShaderSource newShaderSource = GetShaderSourceFromGraph();

    // Copy existing instance data to new instance to make the artist experience smoother
    IcePick::MaterialInstance newMaterialInstance = m_MaterialEditorMaterialBase.CreateEmptyInstanceFromBase();
    CopyAvailableMaterialInstanceData(m_MaterialEditorMaterialInstance, newMaterialInstance);
    m_MaterialEditorMaterialInstance = newMaterialInstance;


    m_EngineAPI.UpdateShaderWithSource(m_MaterialEditorShaderId, newShaderSource);
    m_EngineAPI.UpdateMaterialBase(m_MaterialEditorMaterialBaseId, m_MaterialEditorMaterialBase);
    m_EngineAPI.UpdateMaterialInstance(m_MaterialEditorMaterialInstanceId, m_MaterialEditorMaterialInstance);
}

std::string MaterialEditor::CreateShaderFromGraph(std::stringstream& ss, std::shared_ptr<Node> node, unsigned int outputPinIndex, int recursiveDepth) {
    if (recursiveDepth > 100) {
        IP_LOG("Error compiling graph. Max node recursion exceeded.", IP_ERROR_LOG);
        return "";
    }

    node->InitialiseNodeState(m_MaterialEditorMaterialBase);

    // Get current node input values
    for (InputPin& pin : node->InputPins) {
        if (!pin.PinIsUsedByNode)
            continue;

        if (pin.ConnectedNodeId == IcePick::UUID::Unitialised()) {
            pin.ShaderIdentifier = Pin::GetPinDefault(pin.Type);
            continue;
        }

        if (!NodeExists(pin.ConnectedNodeId)) {
            IP_LOG("Error compiling graph. Node not found.", IP_ERROR_LOG);
            return "";
        }

        std::shared_ptr<Node> connectedNode = FindNodeById(pin.ConnectedNodeId);
        pin.ShaderIdentifier = CreateShaderFromGraph(ss, connectedNode, pin.ConnectedPinIndex, recursiveDepth + 1);
        pin.ConnectedPinType = connectedNode->OutputPins[pin.ConnectedPinIndex].Type;
    }

    node->ParseLogic(ss, m_MaterialEditorMaterialBase, m_MaterialEditorMaterialInstance);
    return node->GetPinOutput(outputPinIndex);
}

IcePickRenderer::ShaderSource MaterialEditor::GetShaderSourceFromGraph() {
    for (auto& node : m_EditMaterialNodeGraph) {
        node->Unitialise();
    }

    m_MaterialEditorMaterialBase.ClearMaterialBaseData();
    m_MaterialEditorMaterialInstance.ClearMaterialInstanceData();

    std::stringstream uniformSS;
    std::stringstream shaderSS;

    CreateShaderFromGraph(shaderSS, m_EditMaterialNodeGraph[0], 0, 0);
    for (const auto& materialTexture : m_MaterialEditorMaterialBase.MaterialTextures) {
        uniformSS << "uniform sampler2D " << materialTexture.SamplerIdentifier << ";\n";
    }

    for (const auto& materialFloatParameter : m_MaterialEditorMaterialBase.MaterialFloatParameters) {
        uniformSS << "uniform float " << materialFloatParameter.ShaderIdentifier << ";\n";
    }

    for (const auto& materialVec2Parameter : m_MaterialEditorMaterialBase.MaterialVec2Parameters) {
        uniformSS << "uniform vec2 " << materialVec2Parameter.ShaderIdentifier << ";\n";
    }

    for (const auto& materialVec3Parameter : m_MaterialEditorMaterialBase.MaterialVec3Parameters) {
        uniformSS << "uniform vec3 " << materialVec3Parameter.ShaderIdentifier << ";\n";
    }

    for (const auto& materialVec4Parameter : m_MaterialEditorMaterialBase.MaterialVec4Parameters) {
        uniformSS << "uniform vec4 " << materialVec4Parameter.ShaderIdentifier << ";\n";
    }

    for (const auto& materialColourVec4Parameter : m_MaterialEditorMaterialBase.MaterialColourVec4Parameters) {
        uniformSS << "uniform vec4 " << materialColourVec4Parameter.ShaderIdentifier << ";\n";
    }

    std::string fragShader = m_MaterialEditorFragmentShaderSourceTemplate;

    std::string replaceTarget = "#uniforms";
    size_t pos = fragShader.find(replaceTarget);
    if (pos != std::string::npos) {
        fragShader.replace(pos, replaceTarget.length(), uniformSS.str());
    }

    replaceTarget = "#shader";
    pos = fragShader.find(replaceTarget);
    if (pos != std::string::npos) {
        fragShader.replace(pos, replaceTarget.length(), shaderSS.str());
    }

    IcePickRenderer::ShaderSource newShaderSource;
    newShaderSource.VertexShaderSource = m_MaterialSurfaceVertexShaderSources[m_MaterialEditorMaterialBase.SurfaceType];
    newShaderSource.FragmentShaderSource = fragShader;

    return newShaderSource;
}

MaterialEditor::~MaterialEditor() {
    if (m_TerrainPreviewVertexArray) {
        m_TerrainPreviewVertexArray->Destroy();
        delete m_TerrainPreviewVertexArray;
        m_TerrainPreviewVertexArray = nullptr;
    }
}


