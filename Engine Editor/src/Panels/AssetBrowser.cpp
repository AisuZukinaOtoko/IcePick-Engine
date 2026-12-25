#include "AssetBrowser.h"
#include "File Systems/AssetTypes.h"
#include <filesystem>
#include "../Utils/Serialize.h"
#include "Scene Systems/AssetRegistry.h"
#include "Utilities/DebugStatistics.h"
#include "Scene Systems/SceneSerializer.h"
#include "LogSystem.h"
#include <IconsFontAwesome7.h>

static constexpr unsigned int bufferSize = 255;
static char TextInputBuffer[bufferSize];

static void ClearTextInputBuffer() {
    for (int i = 0; i < bufferSize; i++) {
        TextInputBuffer[i] = '\0';
    }
}

AssetBrowser::AssetBrowser(IcePick::EngineAPI engineAPI) :
    m_EngineAPI(engineAPI)
{
    ClearTextInputBuffer();
}

void AssetBrowser::Init(IcePick::EngineAPI& engineAPI, Styles styles) {
    IcePick::AssetRegistry& assetRegistry = IcePick::GetAssetRegistry();
    m_ProjectDirectory = assetRegistry.GetProjectRootDirectory() / "res";
    m_CurrentBrowsingPath = m_ProjectDirectory;
    m_Styles = styles;
}

void AssetBrowser::SetEditMaterialCallback(std::function<void(std::filesystem::path)> callback) {
    EditMaterialCallback = callback;
}

void AssetBrowser::Render() {
    IP_CORE_PROFILE_BEGIN("Asset browser render");
	ImGui::Begin(m_Title);

    ImGui::Separator();

    ImVec2 panelSize= ImGui::GetContentRegionAvail();
    if (ImGui::BeginTable("##Asset Browser", 2, ImGuiTableFlags_BordersInner | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY, panelSize)) {
        ImGui::TableSetupColumn("##FolderStructure", ImGuiTableColumnFlags_WidthStretch, 0.3f);
        ImGui::TableSetupColumn("##FilesRegion", ImGuiTableColumnFlags_WidthStretch, 0.7f);

        DrawProjectFolders();
        DrawAssets();
        ImGui::EndTable();
    }

	ImGui::End();
    IP_CORE_PROFILE_POP();
}

void AssetBrowser::ChangeBrowsingDirectory(std::filesystem::path directory) {
    m_CurrentBrowsingPath = directory;
}

void AssetBrowser::DrawProjectFolderRecursive(const std::filesystem::path& currentFolder) {

    for (const auto& directoryEntry : std::filesystem::directory_iterator(currentFolder)) {
        if (!directoryEntry.is_directory())
            continue;
        ImGuiTreeNodeFlags isSelectedFlag = (directoryEntry == m_CurrentBrowsingPath) ? ImGuiTreeNodeFlags_Selected : 0;
        ImGuiTreeNodeFlags treeNodeFlags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | isSelectedFlag;
        bool nodeOpen = ImGui::TreeNodeEx(directoryEntry.path().string().c_str(), treeNodeFlags, "");

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(IcePick::GetAssetTypeString(m_DragAssetType))) {
                HandleMoveAssetToDirectory(directoryEntry.path());
            }
            ImGui::EndDragDropTarget();
        }

        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            m_CurrentBrowsingPath = directoryEntry.path();
        }

        ImGui::SameLine();
        ImTextureID icon = (void*)m_Styles.GetIconTexture(Styles::ICON_FOLDER);
        ImGui::Image(icon, ImVec2(18.0f, 18.0f), ImVec2(0, 1), ImVec2(1, 0));

        ImGui::SameLine();
        ImGui::Text(directoryEntry.path().stem().string().c_str());

        if (nodeOpen) {
            DrawProjectFolderRecursive(directoryEntry.path());
            ImGui::TreePop();
        }
    }
}

void AssetBrowser::DrawProjectFolders() {
    ImGui::TableNextColumn();
    if (ImGui::BeginChild("ProjectFolderScrollRegion")) {
        DrawProjectFolderRecursive(m_ProjectDirectory);
        ImGui::EndChild();
    }
}

void AssetBrowser::DrawAssetActions() {
    if (ImGui::Button(ICON_FA_CHEVRON_LEFT)) {
        m_CurrentBrowsingPath = m_CurrentBrowsingPath.parent_path();
    }
    ImGui::SameLine();

    if (ImGui::Button("New")) {
        ImGui::OpenPopup("NEW_ASSET");
    }
    NewAssetOptions();

    ImGui::SameLine();
    ImGui::TextUnformatted(ICON_FA_MAGNIFYING_GLASS);
    ImGui::SameLine();
    ImGui::TextUnformatted("Search");
    ImGui::SameLine();
    m_AssetNameFilter.Draw("##Search", 200.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::SameLine();
    if (ImGui::Button(ICON_FA_CIRCLE_XMARK)) {
        m_AssetNameFilter.Clear();
    }
    ImGui::PopStyleVar();

    std::error_code errorCode;
    const auto& relativeBrowsingPath = std::filesystem::relative(std::filesystem::canonical(m_CurrentBrowsingPath, errorCode), m_ProjectDirectory);
    std::filesystem::path breadCrumbPath;

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    for (const auto& pathSection : relativeBrowsingPath) {
        ImGui::PushID(pathSection.string().c_str());
        ImGui::SameLine();
        ImGui::Text("/");
        ImGui::SameLine();
        breadCrumbPath /= pathSection;
        if (ImGui::Button(pathSection.string().c_str())) {
            m_CurrentBrowsingPath = m_ProjectDirectory / breadCrumbPath;
        }
        ImGui::PopID();
    }
    ImGui::PopStyleColor();
    ImGui::Separator();
}

void AssetBrowser::DrawAssets() {
    ImGui::TableNextColumn();

    DrawAssetActions();
    
    if (ImGui::BeginChild("FileScrollRegion")) {
        IcePick::AssetRegistry& assetRegistry = IcePick::GetAssetRegistry();

        // Configuration
        const float thumbnailSize = 110.0f;
        const float thumbnailPadding = 1.0f;
        const float cellPadding = 15.0f;
        const float cellWidth = thumbnailSize + cellPadding + thumbnailPadding;

        float drawRegionWidth = ImGui::GetContentRegionAvail().x;
        int columnCount = (int)(drawRegionWidth / cellWidth);
        if (columnCount < 1)
            columnCount = 1;

        float textPadding = thumbnailPadding + 1.0f;

        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        ImVec2 drawRegionStart = ImGui::GetCursorScreenPos();
        float assertCardWidth = thumbnailSize + (2 *thumbnailPadding);
        float assetCardNameHeight = assertCardWidth / 2.0f;
        float assetCardRounding = 2.0f;
        ImVec2 assetCardSize{ assertCardWidth, assertCardWidth + assetCardNameHeight };

        unsigned int directoryEntryIndex = 0;

        // Folders
        for (const auto& directoryEntry : std::filesystem::directory_iterator(m_CurrentBrowsingPath)) {
            if (!directoryEntry.is_directory())
                continue;

            ImGui::PushID(directoryEntryIndex);

            int rowIndex = (int)(directoryEntryIndex / columnCount);
            int columnIndex = directoryEntryIndex % columnCount;
            ImVec2 assetCardTopLeft{ drawRegionStart.x + (columnIndex * cellWidth), drawRegionStart.y + (rowIndex * (assetCardSize.y + cellPadding)) };
            ImVec2 assetCardBottomRight{ assetCardTopLeft.x + assetCardSize.x, assetCardTopLeft.y + assetCardSize.y };

            ImVec2 thumbnailTopLeft{ assetCardTopLeft.x + thumbnailPadding, assetCardTopLeft.y + thumbnailPadding };
            ImVec2 thumbnailBottomRight{ thumbnailTopLeft.x + thumbnailSize, thumbnailTopLeft.y + thumbnailSize };

            std::filesystem::path directoryEntryAbsolutePath = assetRegistry.ResolveAbsolutePathFromAssetPath(directoryEntry.path());
            const std::string folderName = directoryEntryAbsolutePath.stem().string();

            if (m_AssetNameFilter.PassFilter(folderName.c_str())) {
                ImTextureID icon = (void*)m_Styles.GetIconTexture(Styles::ICON_FOLDER);
                draw_list->AddImage(icon, thumbnailTopLeft, thumbnailBottomRight, ImVec2(0, 1), ImVec2(1, 0));

                ImVec2 textSize = ImGui::CalcTextSize(folderName.c_str());

                float folderTextWidth = std::min(textSize.x, assertCardWidth);
                float textOffset = (assertCardWidth - folderTextWidth) / 2.0f;

                ImVec2 fileNameTextPosition{ assetCardTopLeft.x + textPadding + textOffset, thumbnailBottomRight.y + textPadding };

                ImGui::SetCursorScreenPos(fileNameTextPosition);
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + assertCardWidth - (2 * textPadding));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.8f, 0.8f, 1.0f));

                ImGui::TextUnformatted(folderName.c_str());

                ImGui::PopStyleColor();
                ImGui::PopTextWrapPos();

                ImGui::SetCursorScreenPos(assetCardTopLeft);
                ImGui::InvisibleButton("DirectoryCard", assetCardSize, ImGuiButtonFlags_MouseButtonLeft);

                if (ImGui::BeginDragDropTarget()) {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(IcePick::GetAssetTypeString(m_DragAssetType))) {
                        HandleMoveAssetToDirectory(directoryEntryAbsolutePath);
                    }
                    ImGui::EndDragDropTarget();
                }

                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    ChangeBrowsingDirectory(directoryEntryAbsolutePath);
                }
                directoryEntryIndex++;
            }

            ImGui::PopID();
        }

        // Regular files
        for (const auto& directoryEntry : std::filesystem::directory_iterator(m_CurrentBrowsingPath)) {
            if (!directoryEntry.is_regular_file())
                continue;

            ImGui::PushID(directoryEntryIndex);

            int rowIndex = (int)(directoryEntryIndex / columnCount);
            int columnIndex = directoryEntryIndex % columnCount;
            ImVec2 assetCardTopLeft{ drawRegionStart.x + (columnIndex * cellWidth), drawRegionStart.y + (rowIndex * (assetCardSize.y + cellPadding)) };
            ImVec2 assetCardBottomRight{ assetCardTopLeft.x + assetCardSize.x, assetCardTopLeft.y + assetCardSize.y };

            ImVec2 thumbnailTopLeft{ assetCardTopLeft.x + thumbnailPadding, assetCardTopLeft.y + thumbnailPadding };
            ImVec2 thumbnailBottomRight{ thumbnailTopLeft.x + thumbnailSize, thumbnailTopLeft.y + thumbnailSize };


            std::filesystem::path directoryEntryAbsolutePath = assetRegistry.ResolveAbsolutePathFromAssetPath(directoryEntry.path());
            const std::filesystem::path& fileExtension = directoryEntryAbsolutePath.extension();
            std::string fileName = directoryEntryAbsolutePath.stem().string();

            if (m_AssetNameFilter.PassFilter(fileName.c_str())) {
                ImTextureID thumbnail = GetFileIcon(fileExtension);

                if (fileExtension == ".iptex") {
                    IcePick::UUID textureId = m_EngineAPI.LoadTextureFromAsset(directoryEntryAbsolutePath);
                    thumbnail = (void*)m_EngineAPI.GetTextureRenderId(textureId);
                }
                else if (fileExtension == ".ipmtb") {
                    m_EngineAPI.LoadMaterialBaseFromAsset(directoryEntryAbsolutePath);
                }

                draw_list->AddRectFilled(assetCardTopLeft, assetCardBottomRight, IM_COL32(80, 80, 80, 255), assetCardRounding, ImDrawFlags_RoundCornersAll);
                draw_list->AddRectFilled(thumbnailTopLeft, thumbnailBottomRight, IM_COL32(10, 10, 10, 255), assetCardRounding, ImDrawFlags_RoundCornersNone);
                draw_list->AddImage(thumbnail, thumbnailTopLeft, thumbnailBottomRight, ImVec2(0, 1), ImVec2(1, 0));

                ImVec2 fileNameTextPosition{ assetCardTopLeft.x + textPadding, thumbnailBottomRight.y + textPadding };

                ImGui::SetCursorScreenPos(fileNameTextPosition);
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + assertCardWidth - (2 * textPadding));
                ImGui::TextUnformatted(fileName.c_str());
                ImGui::PopTextWrapPos();

                ImGui::PushFont(m_Styles.GetSmallFont());
                IcePick::AssetTypes assetType = IcePick::GetAssetTypeFromExtension(fileExtension.string());
                std::string fileType = IcePick::GetAssetTypeString(assetType);
                ImVec2 fileTypeTextSize = ImGui::CalcTextSize(fileType.c_str());
                ImVec2 fileTypeTextPosition{ assetCardBottomRight.x - textPadding - fileTypeTextSize.x, assetCardBottomRight.y - textPadding - fileTypeTextSize.y };
                ImGui::SetCursorScreenPos(fileTypeTextPosition);

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.8f, 0.8f, 1.0f));
                ImGui::Text(fileType.c_str());
                ImGui::PopStyleColor();
                ImGui::PopFont();

                ImGui::SetCursorScreenPos(assetCardTopLeft);
                ImGui::InvisibleButton("AssetCard", assetCardSize, ImGuiButtonFlags_MouseButtonLeft);

                if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                    m_DragFilePath = directoryEntryAbsolutePath;
                    m_DragAssetType = assetType;
                    //ImGui::SetDragDropPayload(IcePick::GetAssetTypeString(m_DragAssetType), nullptr, 0, ImGuiCond_Once);
                    std::string filepath = directoryEntryAbsolutePath.string();
                    ImGui::SetDragDropPayload(IcePick::GetAssetTypeString(m_DragAssetType), filepath.c_str(), filepath.length() + 1, ImGuiCond_Once);

                    // Dragging asset preview
                    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
                    ImGui::ImageButton("##Hello", thumbnail, ImVec2(40, 40), ImVec2(0, 1), ImVec2(1, 0), ImVec4(0, 0, 0, 1));
                    ImGui::PopStyleVar();

                    ImGui::SameLine();
                    ImGui::Text(fileName.c_str());
                    ImGui::EndDragDropSource();
                }

                if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    HandleAssetDoubleClick(directoryEntryAbsolutePath, assetType);
                }

                if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                    ImGui::OpenPopup("GENERIC_FILE_POPUP");
                }

                if (ImGui::BeginPopup("GENERIC_FILE_POPUP")) {
                    if (assetType == IcePick::AssetTypes::MATERIAL_BASE) {
                        MaterialBasePopupOptions(directoryEntryAbsolutePath);
                    }

                    if (assetType == IcePick::AssetTypes::TEXTURE_SOURCE) {
                        TextureSourcePopupOptions(directoryEntryAbsolutePath);
                    }

                    ImVec2 popupSize = ImGui::GetContentRegionAvail();
                    if (ImGui::Button("Delete", ImVec2(popupSize.x, 0.0f))) {
                        HandleDeleteAsset(directoryEntryAbsolutePath);
                        ImGui::CloseCurrentPopup();
                    }

                    ImGui::EndPopup();
                }
                directoryEntryIndex++;
            }

            ImGui::PopID();
        }

        ImGui::EndChild();
    }
}

void AssetBrowser::HandleDeleteAsset(std::filesystem::path assetPath) {
    std::error_code error;
    std::filesystem::remove(assetPath, error);
    if (error) {
        IP_LOG(error.message(), IP_ERROR_LOG);
    }
}

void AssetBrowser::HandleMoveAssetToDirectory(std::filesystem::path destinationDirectory) {
    std::filesystem::path fileName = m_DragFilePath.filename();
    std::filesystem::path destinationFilePath = destinationDirectory / fileName;
    std::filesystem::rename(m_DragFilePath, destinationFilePath);
}

void AssetBrowser::HandleAssetDoubleClick(std::filesystem::path assetPath, IcePick::AssetTypes assetType) {
    switch (assetType) {
    case IcePick::AssetTypes::STATIC_MESH:
    case IcePick::AssetTypes::SKELETAL_MESH:
        break;
    case IcePick::AssetTypes::MATERIAL_BASE:
        EditMaterialCallback(assetPath);
        break;
    case IcePick::AssetTypes::SCRIPT_ASSET:
        OpenScriptEditor(assetPath);
        break;
    case IcePick::AssetTypes::SCENE:
    {
        IcePick::AssetRegistry& assetRegistry = IcePick::GetAssetRegistry();
        IcePick::DeserializeScene(assetRegistry.ResolveAbsolutePathFromAssetPath("res/Scenes/TestScene.ipscene"));
        break;
    }
    default:
        break;
    }
}

void AssetBrowser::MaterialBasePopupOptions(const std::filesystem::path& absolutePath) {
    ImVec2 popupSize = ImGui::GetContentRegionAvail();
    if (ImGui::Button("Edit material base", ImVec2(popupSize.x, 0.0f))) {
        EditMaterialCallback(absolutePath);
    }

    if (ImGui::Button("Create material instance", ImVec2(popupSize.x, 0.0f))) {
        ImGui::OpenPopup("Create Material Instance");
        ClearTextInputBuffer();
    }

    if (ImGui::BeginPopupModal("Create Material Instance")) {
        ImGui::InputText("File name (.ipmti)", TextInputBuffer, sizeof(TextInputBuffer));

        if (ImGui::Button("Save", ImVec2(120, 0))) {
            std::string fileName = std::string(TextInputBuffer) + ".ipmti";

            IcePick::UUID materialBaseId = m_EngineAPI.LoadMaterialBaseFromAsset(absolutePath);
            const IcePick::MaterialBase& materialBase = m_EngineAPI.GetMaterialBase(materialBaseId);
            std::filesystem::path materialInstancePath = m_CurrentBrowsingPath / fileName;
            IcePick::MaterialInstance newMaterialInstance = materialBase.CreateEmptyInstanceFromBase();

            m_EngineAPI.SerializeMaterialInstance(materialInstancePath, newMaterialInstance);
            ClearTextInputBuffer();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) {
            ClearTextInputBuffer();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void AssetBrowser::TextureSourcePopupOptions(const std::filesystem::path& absolutePath) {
    ImVec2 popupSize = ImGui::GetContentRegionAvail();

    if (ImGui::Button("New Texture Asset", ImVec2(popupSize.x, 0.0f))) {
        m_EngineAPI.CreateTextureFromSourceFile(true, false, absolutePath);
    }

    if (ImGui::Button("New sRGB Texture Asset", ImVec2(popupSize.x, 0.0f))) {
        m_EngineAPI.CreateTextureFromSourceFile(true, true, absolutePath);
    }
}

void AssetBrowser::NewAssetOptions() {
    if (ImGui::BeginPopup("NEW_ASSET")) {
        bool closeMainPopUp = false;
        ImGui::Text("Select an Asset Type.");
        ImVec2 popupSize = ImGui::GetContentRegionAvail();

        if (ImGui::Button("Material Base", ImVec2(popupSize.x, 0.0f))) {
            ImGui::OpenPopup("Create Base Material");
        }

        if (ImGui::Button("Script", ImVec2(popupSize.x, 0.0f))) {
            ImGui::OpenPopup("Create New Script");
        }

        if (ImGui::Button("Scene", ImVec2(popupSize.x, 0.0f))) {
            ImGui::OpenPopup("Create New Scene");
        }

        if (ImGui::BeginPopupModal("Create Base Material")) {
            ImGui::InputText("File name (.ipmtb)", TextInputBuffer, sizeof(TextInputBuffer));

            if (ImGui::Button("Save", ImVec2(120, 0))) {
                IcePick::MaterialBase newMaterialBase;
                newMaterialBase.ShaderId = IcePick::UUID{};
                IcePickRenderer::ShaderSource newMaterialShaderSource;
                newMaterialShaderSource.VertexShaderSource = m_EngineAPI.LoadShaderSourceFile("Game Engine/res/shaders/default.vert.shader");
                newMaterialShaderSource.FragmentShaderSource = m_EngineAPI.LoadShaderSourceFile("Game Engine/res/shaders/default.frag.shader");
                Graph newMaterialShaderGraph;

                std::string fileName = std::string(TextInputBuffer) + ".ipmtb";
                std::filesystem::path newMaterialBasePath = m_CurrentBrowsingPath / fileName;
                SerializeMaterialBase(newMaterialBasePath, newMaterialBase, newMaterialShaderGraph, newMaterialShaderSource);

                ClearTextInputBuffer();
                ImGui::CloseCurrentPopup();
                closeMainPopUp = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                ClearTextInputBuffer();
                ImGui::CloseCurrentPopup();
                closeMainPopUp = true;
            }
            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Create New Script")) {
            ImGui::InputText("File name (.lua)", TextInputBuffer, sizeof(TextInputBuffer));

            if (ImGui::Button("Save", ImVec2(120, 0))) {

                std::string fileName = std::string(TextInputBuffer) + ".lua";
                std::filesystem::path newScriptPath = m_CurrentBrowsingPath / fileName;
                CreateNewScriptTemplate(newScriptPath);

                ClearTextInputBuffer();
                ImGui::CloseCurrentPopup();
                closeMainPopUp = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                ClearTextInputBuffer();
                ImGui::CloseCurrentPopup();
                closeMainPopUp = true;
            }
            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Create New Scene")) {
            ImGui::InputText("File name (.lua)", TextInputBuffer, sizeof(TextInputBuffer));

            if (ImGui::Button("Save", ImVec2(120, 0))) {

                std::string fileName = std::string(TextInputBuffer) + IcePick::GetAssetTypeExtension(IcePick::AssetTypes::SCENE);
                std::filesystem::path newScriptPath = m_CurrentBrowsingPath / fileName;
                CreateNewScriptTemplate(newScriptPath);

                ClearTextInputBuffer();
                ImGui::CloseCurrentPopup();
                closeMainPopUp = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                ClearTextInputBuffer();
                ImGui::CloseCurrentPopup();
                closeMainPopUp = true;
            }
            ImGui::EndPopup();
        }

        if (closeMainPopUp) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

std::string AssetBrowser::GetDragFilePath() {
    return m_DragFilePath.string();
}

void* AssetBrowser::GetFileIcon(const std::filesystem::path& extension) {
    void* icon;
    if (extension == ".fbx") {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_FBX_FILE);
    }
    else if (extension == ".glb") {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_GLB_FILE);
    }
    else if (extension == ".obj") {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_OBJ_FILE);
    }
    else if (extension == ".ipmtb" || extension == ".ipmti") {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_MATERIAL_ASSET);
    }
    else if (extension == ".lua") {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_SCRIPT_ASSET);
    }
    else if (extension == IcePick::GetAssetTypeExtension(IcePick::AssetTypes::SCENE)) {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_SCENE_ASSET);
    }
    else {
        icon = (void*)m_Styles.GetIconTexture(Styles::ICON_GENERIC_FILE);
    }
    return icon;
}
