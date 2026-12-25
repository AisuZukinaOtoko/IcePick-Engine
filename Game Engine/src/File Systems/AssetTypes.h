#pragma once
#include <string>

namespace IcePick {
	enum AssetTypes {
		STATIC_MESH = 0,
		SKELETAL_MESH,
		MESH_SOURCE,
		MATERIAL_BASE,
		MATERIAL_INSTANCE,
		TEXTURE,
		TEXTURE_SOURCE,
		SKELETON,
		SCRIPT_ASSET,
		ANIMATION,
		TIMELINE,
		SCENE,
		INVALID_ASSET,
		ASSET_TYPE_COUNT
	};

	const AssetTypes AssetTypeValuesArray[ASSET_TYPE_COUNT] = {
		STATIC_MESH,
		SKELETAL_MESH,
		MESH_SOURCE,
		MATERIAL_BASE,
		MATERIAL_INSTANCE,
		TEXTURE,
		TEXTURE_SOURCE,
		SKELETON,
		SCRIPT_ASSET,
		ANIMATION,
		TIMELINE,
		SCENE,
		INVALID_ASSET,
	};

	void InitialiseAssetTypes();
	const char* GetAssetTypeString(AssetTypes assetType);
	const char* GetAssetTypeExtension(AssetTypes assetType);
	AssetTypes GetAssetTypeFromExtension(std::string extension);
}