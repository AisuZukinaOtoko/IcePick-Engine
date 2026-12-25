#include "AssetTypes.h"
#include "../Utilities/Assert.h"

namespace IcePick {
	static const char* AssetTypeStrings[AssetTypes::ASSET_TYPE_COUNT];
	static const char* AssetTypeExtensions[AssetTypes::ASSET_TYPE_COUNT];

	static constexpr unsigned int NumMeshSourceFileExtensions = 5;
	static const char* MeshSourceFileExtensions[NumMeshSourceFileExtensions] = { ".obj", ".glb", ".gltf", ".fbx", ".pmx"};

	static constexpr unsigned int NumTextureSourceFileExtensions = 2;
	static const char* TextureSourceFileExtensions[NumTextureSourceFileExtensions] = { ".png", ".jpg" };

	void InitialiseAssetTypes() {
		AssetTypeStrings[AssetTypes::STATIC_MESH] = "STATIC MESH";
		AssetTypeExtensions[AssetTypes::STATIC_MESH] = ".ipstm";

		AssetTypeStrings[AssetTypes::SKELETAL_MESH] = "SKELETAL MESH";
		AssetTypeExtensions[AssetTypes::SKELETAL_MESH] = ".ipskm";

		AssetTypeStrings[AssetTypes::MESH_SOURCE] = "MESH SOURCE";
		AssetTypeExtensions[AssetTypes::MESH_SOURCE] = ".glb";

		AssetTypeStrings[AssetTypes::MATERIAL_BASE] = "MATERIAL BASE";
		AssetTypeExtensions[AssetTypes::MATERIAL_BASE] = ".ipmtb";

		AssetTypeStrings[AssetTypes::MATERIAL_INSTANCE] = "MATERIAL INSTANCE";
		AssetTypeExtensions[AssetTypes::MATERIAL_INSTANCE] = ".ipmti";

		AssetTypeStrings[AssetTypes::TEXTURE] = "TEXTURE";
		AssetTypeExtensions[AssetTypes::TEXTURE] = ".iptex";

		AssetTypeStrings[AssetTypes::TEXTURE_SOURCE] = "TEXTURE SOURCE";
		AssetTypeExtensions[AssetTypes::TEXTURE_SOURCE] = ".png";

		AssetTypeStrings[AssetTypes::SKELETON] = "SKELETON";
		AssetTypeExtensions[AssetTypes::SKELETON] = ".ips";

		AssetTypeStrings[AssetTypes::SCRIPT_ASSET] = "SCRIPT";
		AssetTypeExtensions[AssetTypes::SCRIPT_ASSET] = ".lua";

		AssetTypeStrings[AssetTypes::ANIMATION] = "ANIMATION";
		AssetTypeExtensions[AssetTypes::ANIMATION] = ".anim";

		AssetTypeStrings[AssetTypes::TIMELINE] = "TIMELINE";
		AssetTypeExtensions[AssetTypes::TIMELINE] = ".tmln";

		AssetTypeStrings[AssetTypes::SCENE] = "SCENE";
		AssetTypeExtensions[AssetTypes::SCENE] = ".ipscene";

		AssetTypeStrings[AssetTypes::INVALID_ASSET] = "INVALID ASSET";
		AssetTypeExtensions[AssetTypes::INVALID_ASSET] = ".asset";
	}

	const char* GetAssetTypeString(AssetTypes assetType) {
		IP_ASSERT((assetType >= 0) && (assetType < AssetTypes::ASSET_TYPE_COUNT), "Invalid asset type.");
		return AssetTypeStrings[assetType];
	}

	const char* GetAssetTypeExtension(AssetTypes assetType) {
		IP_ASSERT((assetType >= 0) && (assetType < AssetTypes::ASSET_TYPE_COUNT), "Invalid asset type.");
		return AssetTypeExtensions[assetType];
	}

	AssetTypes GetAssetTypeFromExtension(std::string extension) {
		for (unsigned int i = 0; i < AssetTypes::ASSET_TYPE_COUNT; i++) {
			if (extension == AssetTypeExtensions[i])
				return AssetTypeValuesArray[i];
		}

		for (unsigned int i = 0; i < NumMeshSourceFileExtensions; i++) {
			if (extension == MeshSourceFileExtensions[i])
				return AssetTypes::MESH_SOURCE;
		}

		for (unsigned int i = 0; i < NumTextureSourceFileExtensions; i++) {
			if (extension == TextureSourceFileExtensions[i])
				return AssetTypes::TEXTURE_SOURCE;
		}

		return AssetTypes::INVALID_ASSET;
	}
}