#include <iostream>
#include <STB/stb_image.h>
#include <fstream>
#include "Texture.h"
#include "../LogSystem.h"
#include "../Utilities/Assert.h"

#define TEXTURE_ASSET_VERSION 1

namespace IcePickRenderer {

	struct TextureAssetHeader {
		uint64_t TextureDataSize;
		uint32_t TextureWidth;
		uint32_t TextureHeight;
		uint8_t NumChannels;
		uint8_t IsSRGB;
		uint8_t VersionNumber;
	};

	//static int FormatTypeToSize(TextureSettings::TextureFormat format) {
	//	switch (format) {
	//	default:
	//		return 0;
	//	}
	//}

	static int FormatToLocalFormatEnum(TextureSettings::TextureFormat format) {
		switch (format) {
		case TextureSettings::TextureFormat::R32F:
			return GL_RED;
		default:
			return GL_RED;
		}
	}

	void Texture::CreateTextureContext() {
		glGenTextures(1, &m_ID);
		glBindTexture(GL_TEXTURE_2D, m_ID);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); // image minimize resize setting
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); // image enlarge resize setting
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}

	void Texture::SetTextureFormats() {
		m_LocalDataType = GL_UNSIGNED_BYTE;
		switch (m_NumChannels) {
		case 1:
			m_LocalFormat = GL_RED;
			m_InternalFormat = GL_R8;
			break;
		case 2:
			m_LocalFormat = GL_RG;
			m_InternalFormat = GL_RG8;
			break;
		case 3:
			m_LocalFormat = GL_RGB;
			m_InternalFormat = (m_IsNonLinearSpace) ? GL_SRGB8 : GL_RGB;
			break;
		case 4:
			m_LocalFormat = GL_RGBA;
			m_InternalFormat = (m_IsNonLinearSpace) ? GL_SRGB8_ALPHA8 : GL_RGBA8;
			break;
		default:
			IP_LOG("Invalid number of texture channels.", IP_WARN_LOG);
			break;
		}
	}

	void Texture::UploadTextureData() {
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, m_InternalFormat, m_Width, m_Height, 0, m_LocalFormat, m_LocalDataType, m_LocalBuffer);
		m_TextureValid = true;
	}

	Texture::Texture(unsigned char* data, int width, int height, int numChannels, bool isNonLinearSpace) {
		if (!data) {
			IP_LOG("Texture received null data.", IP_ERROR_LOG);
			return;
		}

		m_LocalBuffer = data;
		m_Width = width;
		m_Height = height;
		m_NumChannels = numChannels;
		m_IsNonLinearSpace = isNonLinearSpace;

		CreateTextureContext();
		SetTextureFormats();

		UploadTextureData();
		Unbind();
	}

	Texture::Texture(const std::string& path, bool isNonLinearSpace) {
		m_ID = 0;
		m_LocalBuffer = nullptr;
		m_Width = m_Height = m_NumChannels = 0;
		m_IsNonLinearSpace = isNonLinearSpace;

		stbi_set_flip_vertically_on_load(1);
		m_LocalBuffer = stbi_load(path.c_str(), &m_Width, &m_Height, &m_NumChannels, 0);

		if (!m_LocalBuffer) {
			std::string errorMsg = "Error loading texture with path: " + path;
			IP_LOG(errorMsg.c_str(), IP_ERROR_LOG);
			return;
		}

		CreateTextureContext();
		SetTextureFormats();

		UploadTextureData();
		Unbind();

		IP_LOG("Local texture memory needs to be explicitly freed.", IP_WARN_LOG);
		//stbi_image_free(m_LocalBuffer);
		//m_LocalBuffer = nullptr;
	}

	Texture::Texture(const std::filesystem::path& path) {
		std::ifstream inFile(path, std::ios::binary);

		uint8_t versionNumber = 0;
		uint8_t isSRGB = 0;
		uint8_t numChannels = 0;

		uint32_t textureWidth = 0;
		uint32_t textureHeight = 0;
		uint64_t dataSize = 0;

		inFile.read(reinterpret_cast<char*>(&versionNumber), sizeof(versionNumber));

		if (versionNumber != TEXTURE_ASSET_VERSION) {
			IP_LOG("Incorrect texture asset version: " + path.string(), IP_ERROR_LOG);
			inFile.close();
			return;
		}

		inFile.read(reinterpret_cast<char*>(&isSRGB), sizeof(isSRGB));
		inFile.read(reinterpret_cast<char*>(&numChannels), sizeof(numChannels));
		inFile.read(reinterpret_cast<char*>(&textureWidth), sizeof(textureWidth));
		inFile.read(reinterpret_cast<char*>(&textureHeight), sizeof(textureHeight));
		inFile.read(reinterpret_cast<char*>(&dataSize), sizeof(dataSize));

		if (!dataSize) {
			IP_LOG("Corrupted texture asset: " + path.string(), IP_ERROR_LOG);
			inFile.close();
			return;
		}
		std::vector<std::byte> pixelData(dataSize);

		m_IsNonLinearSpace = static_cast<bool>(isSRGB);
		m_Width = static_cast<int>(textureWidth);
		m_Height = static_cast<int>(textureHeight);
		m_NumChannels = static_cast<int>(numChannels);

		m_LocalBuffer = pixelData.data();
		inFile.read(reinterpret_cast<char*>(m_LocalBuffer), dataSize);


		CreateTextureContext();
		SetTextureFormats();
		UploadTextureData();
		Unbind();

		m_LocalBuffer = nullptr;

		inFile.close();
	}

	Texture::Texture(unsigned char* data, int width, bool isNonLinearSpace) {
		if (!data) {
			IP_LOG("Texture received null data.", IP_ERROR_LOG);
			return;
		}

		m_LocalBuffer = stbi_load_from_memory(data, width, &m_Width, &m_Height, &m_NumChannels, 0);

		if (!m_LocalBuffer) {
			IP_LOG("Error uncompressing texture data.", IP_ERROR_LOG);
			return;
		}

		m_IsNonLinearSpace = isNonLinearSpace;
		CreateTextureContext();
		SetTextureFormats();

		UploadTextureData();
		Unbind();

		IP_LOG("Local texture memory needs to be explicitly freed.", IP_WARN_LOG);
		//stbi_image_free(m_LocalBuffer);
		//m_LocalBuffer = nullptr;
	}

	void Texture::SetTextureSettings(const TextureSettings& settings) {
		m_Width = settings.Width;
		m_Height = settings.Height;

		switch (settings.Format) {
		case TextureSettings::TextureFormat::RGBA8:
			m_InternalFormat = GL_RGBA8;
			m_LocalFormat = GL_RGBA;
			m_LocalDataType = GL_UNSIGNED_BYTE;
			break;
		case TextureSettings::TextureFormat::SRGBA:
			m_InternalFormat = GL_SRGB8_ALPHA8;
			m_LocalFormat = GL_RGBA;
			m_LocalDataType = GL_UNSIGNED_BYTE;
			break;
		case TextureSettings::TextureFormat::RGBA16:
			m_InternalFormat = GL_RGBA16;
			m_LocalFormat = GL_RGBA;
			m_LocalDataType = GL_UNSIGNED_SHORT;
			break;
		case TextureSettings::TextureFormat::RGBA16F:
			m_InternalFormat = GL_RGBA16F;	
			m_LocalFormat = GL_RGBA;
			m_LocalDataType = GL_HALF_FLOAT;
			break;
		case TextureSettings::TextureFormat::R32F:
			m_InternalFormat = GL_R32F;
			m_LocalFormat = GL_RED;
			m_LocalDataType = GL_FLOAT;
			break;
		case TextureSettings::TextureFormat::RG32UI:
			m_InternalFormat = GL_RG32UI;
			m_LocalFormat = GL_RG_INTEGER;
			m_LocalDataType = GL_UNSIGNED_INT;
			break;
		case TextureSettings::TextureFormat::DEPTH_TEXTURE:
			m_InternalFormat = GL_DEPTH_COMPONENT24;
			m_LocalFormat = GL_DEPTH_COMPONENT;
			m_LocalDataType = GL_FLOAT;
			break;
		case TextureSettings::TextureFormat::DEPTH_STENCIL_TEXTURE:
			m_InternalFormat = GL_DEPTH24_STENCIL8;
			m_LocalFormat = GL_DEPTH_STENCIL;
			m_LocalDataType = GL_UNSIGNED_INT_24_8;
			break;
		default:
			IP_ASSERT(false, "Texture format not implemented.");
		}
	}

	Texture::Texture(const TextureSettings& settings) { // Create empty texture. Allocate VRAM
		SetTextureSettings(settings);
		m_LocalBuffer = NULL;

		CreateTextureContext();
		UploadTextureData();
	}

	Texture::Texture(void* data, const TextureSettings& settings) {
		m_LocalBuffer = data;
		SetTextureSettings(settings);

		CreateTextureContext();
		UploadTextureData();
	}

	void Texture::Bind(unsigned int slot = 0) const {
		glActiveTexture(GL_TEXTURE0 + slot);
		glBindTexture(GL_TEXTURE_2D, m_ID);
	}

	void Texture::Bind(unsigned int textureId, unsigned int textureSlot) {
		glActiveTexture(GL_TEXTURE0 + textureSlot);
		glBindTexture(GL_TEXTURE_2D, textureId);
	}

	void Texture::Unbind() {
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	bool Texture::IsValid() const {
		return m_TextureValid;
	}

	unsigned int Texture::GetID() const {
		return m_ID;
	}

	void Texture::GetTextureSize(unsigned int* width, unsigned int* height) {
		if (width)
			*width = m_Width;

		if (height)
			*height = m_Height;
	}

	void Texture::GetTextureDataAsFloat(float* buffer, int bufferSize, TextureSettings::TextureFormat format) {
		if (!buffer) {
			IP_LOG("Cannot write texture data to invalid address.", IP_ERROR_LOG);
			return;
		}

		glGetTextureImage(m_ID, 0, FormatToLocalFormatEnum(format), GL_FLOAT, static_cast<GLsizei>(bufferSize), buffer);
	}

	void Texture::Destroy() {
		if (!m_TextureValid)
			return;

		IP_LOG("Deleting texture.", IP_WARN_LOG);
		glDeleteTextures(1, &m_ID);
		m_TextureValid = false;
	}

	void Texture::SerializeAsset(const std::filesystem::path& assetPath) {
		if (!m_LocalBuffer) {
			IP_LOG("Cannot serialize invalid texture data.", IP_ERROR_LOG);
			return;
		}

		std::error_code errorCode;
		std::filesystem::path folderPath = assetPath.parent_path();
		std::filesystem::create_directories(folderPath, errorCode);

		if (errorCode) {
			IP_LOG("Could not serialize texture asset: " + errorCode.message(), IP_ERROR_LOG);
			return;
		}

		std::ofstream outFile(assetPath, std::ios::binary | std::ios::out | std::ios::trunc);

		if (!outFile.is_open()) {
			IP_LOG("Failed to serialize texture asset. Could not open file: " + assetPath.string(), IP_ERROR_LOG);
			return;
		}

		uint8_t versionNumber = static_cast<uint8_t>(TEXTURE_ASSET_VERSION);
		uint8_t isSRGB = static_cast<uint8_t>(m_IsNonLinearSpace);
		uint8_t numChannels = static_cast<uint8_t>(m_NumChannels);

		uint32_t textureWidth = static_cast<uint32_t>(m_Width);
		uint32_t textureHeight = static_cast<uint32_t>(m_Height);
		uint64_t dataSize = m_NumChannels * m_Width * m_Height;

		outFile.write(reinterpret_cast<const char*>(&versionNumber), sizeof(versionNumber));
		outFile.write(reinterpret_cast<const char*>(&isSRGB), sizeof(isSRGB));
		outFile.write(reinterpret_cast<const char*>(&numChannels), sizeof(numChannels));
		outFile.write(reinterpret_cast<const char*>(&textureWidth), sizeof(textureWidth));
		outFile.write(reinterpret_cast<const char*>(&textureHeight), sizeof(textureHeight));
		outFile.write(reinterpret_cast<const char*>(&dataSize), sizeof(dataSize));

		outFile.write(reinterpret_cast<const char*>(m_LocalBuffer), dataSize);
		outFile.close();
	}

	void Texture::FreeLocalBuffer() {
		if (!m_LocalBuffer)
			return;

		stbi_image_free(m_LocalBuffer);
		m_LocalBuffer = nullptr;
	}

	Texture::~Texture() {
		
	}
}
