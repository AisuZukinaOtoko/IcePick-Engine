#pragma once
#include "Renderer.h"
#include "ManagedResource.h"
#include <string>
#include <filesystem>

namespace IcePickRenderer {
	struct TextureSettings {
		unsigned int Width = 0;
		unsigned int Height = 0;
		enum class TextureFormat {
			RGBA8 = 0, SRGBA, RGBA16, R32F, RGBA16F, RG32UI, 
			DEPTH_TEXTURE, DEPTH_STENCIL_TEXTURE
		} Format = TextureFormat::RGBA8;
	};

	class Texture : public IcePick::ManagedResource {
	public:
		Texture() : m_TextureValid(false) { }
		// Raw texture data
		Texture(unsigned char* data, int m_width, int m_height, int m_BPP, bool isNonLinearSpace = false);

		// External texture
		Texture(const std::string& path, bool isNonLinearSpace = false);

		// Asset path
		Texture(const std::filesystem::path& path);

		// Compressed texture data
		Texture(unsigned char* data, int width, bool isNonLinearSpace = false);

		// Empty textures. Mainly as render targets
		Texture(const TextureSettings& settings);

		// Raw texture data
		Texture(void* data, const TextureSettings& settings);

		Texture(const Texture& other) = default;
		~Texture();

		void Bind(unsigned int slot /*= 0*/) const;
		static void Bind(unsigned int textureId, unsigned int textureSlot);
		void Unbind();
		bool IsValid() const;
		void Destroy();

		void SerializeAsset(const std::filesystem::path& absolutePath);
		void FreeLocalBuffer();

		// ID of the opengl texture
		unsigned int GetID() const;

		void GetTextureSize(unsigned int* width, unsigned int* height);
		void GetTextureDataAsFloat(float* buffer, int bufferSize, TextureSettings::TextureFormat format);

	private:
		void SetTextureSettings(const TextureSettings& settings);
		void CreateTextureContext();
		void SetTextureFormats();
		void UploadTextureData();

		void* m_LocalBuffer = nullptr;
		int m_Width = 0;
		int m_Height = 0;
		int m_NumChannels = 0; // bytes per pixel

		unsigned int m_ID = 0;
		bool m_IsNonLinearSpace = false;
		bool m_IsManagedResource = true; // True if lifetime is managed by loader class
		GLuint m_InternalFormat = GL_RGBA8;
		GLenum m_LocalFormat = GL_RGBA;
		GLenum m_LocalDataType = GL_UNSIGNED_BYTE;

		bool m_TextureValid = false;
	};
}
