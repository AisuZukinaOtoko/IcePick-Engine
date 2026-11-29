#include "MipChain.h"
#include "ShaderProgram.h"
#include "../File Systems/MaterialBase.h"
#include "../Utilities/Assert.h"
#include "../LogSystem.h"

namespace IcePickRenderer {
	void MipChain::Init(unsigned int nativeWidth, unsigned int nativeHeight) {
		if (m_Initialised)
			return;

		IP_ASSERT(nativeWidth > 0, "Invalid native width.");
		IP_ASSERT(nativeHeight > 0, "Invalid native height.");

		constexpr unsigned int MIN_MIP_DIMENSIONS = 4;
		unsigned int currentWidth = nativeWidth / 2;
		unsigned int currentHeight = nativeHeight / 2;

		while ((currentWidth >= MIN_MIP_DIMENSIONS) && (currentHeight >= MIN_MIP_DIMENSIONS)) {
			TextureSettings mipTextureSettings{ currentWidth, currentHeight, TextureSettings::TextureFormat::RGBA16F };
			m_MipLevels.emplace_back(mipTextureSettings);
			m_MipLevels.emplace_back(mipTextureSettings);
			currentWidth /= 2;
			currentHeight /= 2;
		}

		IP_ASSERT(m_MipLevels.size(), "No mip levels created.");
		bool success = m_FrameBuffer.InitWithTargets(&m_MipLevels[0], 1, false);
		if (!success) {
			IP_LOG("Failed to initialise mip chain.", IP_ERROR_LOG);
			return;
		}
		m_Initialised = true;
	}

	void MipChain::BeginDownSample(Texture& sourceTexture, ShaderProgram& shaderProgram) {
		if (!m_Initialised)
			return;

		IcePickRenderer::DisableDepthTesting();
		IcePickRenderer::DisableDepthWrites();
		m_FrameBuffer.Bind();

		unsigned int tempTextureBindingSlot = 0;
		sourceTexture.Bind(tempTextureBindingSlot);
		shaderProgram.SetUniformInt32("u_SceneTextureSlot", tempTextureBindingSlot);
		m_FrameBuffer.SetRenderColourTarget(m_MipLevels[0]);

		unsigned int textureWidth, textureHeight;
		m_MipLevels[0].GetTextureSize(&textureWidth, &textureHeight);
		IcePickRenderer::SetViewportRegion({0, 0}, { textureWidth , textureHeight });

		shaderProgram.Use();
		IcePickRenderer::FullScreenPass();
	}

	void MipChain::DownSample(ShaderProgram& shaderProgram) {
		if (!m_Initialised)
			return;

		for (unsigned int i = 2; i < m_MipLevels.size(); i += 2) {
			unsigned int tempTextureBindingSlot = 0;

			shaderProgram.Use();
			shaderProgram.SetUniformInt32("u_SceneTextureSlot", tempTextureBindingSlot);

			Texture& horizontalSampleTexture = m_MipLevels[i - 2];
			Texture& verticalSampleTexture = m_MipLevels[i - 1];
			Texture& targetDownSampleTexture = m_MipLevels[i];
			unsigned int textureWidth, textureHeight;			

			// Horizontal blur pass
			verticalSampleTexture.GetTextureSize(&textureWidth, &textureHeight);
			horizontalSampleTexture.Bind(tempTextureBindingSlot);
			glm::vec2 horizontalBlurDirection{ 1.0f, 0.0f };
			shaderProgram.SetUniformVec2("u_BlurDirection", horizontalBlurDirection);
			m_FrameBuffer.SetRenderColourTarget(verticalSampleTexture);
			IcePickRenderer::SetViewportRegion({ 0, 0 }, { textureWidth , textureHeight });
			IcePickRenderer::FullScreenPass();

			// Vertical blur pass
			targetDownSampleTexture.GetTextureSize(&textureWidth, &textureHeight);
			verticalSampleTexture.Bind(tempTextureBindingSlot);
			glm::vec2 verticalBlurDirection{ 0.0f, 1.0f };
			shaderProgram.SetUniformVec2("u_BlurDirection", verticalBlurDirection);
			m_FrameBuffer.SetRenderColourTarget(targetDownSampleTexture);
			IcePickRenderer::SetViewportRegion({ 0, 0 }, { textureWidth , textureHeight });
			IcePickRenderer::FullScreenPass();

		}
	}

	void MipChain::UpSample(ShaderProgram& shaderProgram) {
		if (!m_Initialised)
			return;

		for (int i = m_MipLevels.size() - 4; i >= 0; i -= 2) {
			unsigned int tempTextureBindingSlot = 0;
			Texture& previousMipTexture = m_MipLevels[i + 2];
			previousMipTexture.Bind(tempTextureBindingSlot);
			shaderProgram.SetUniformInt32("u_SceneTextureSlot", tempTextureBindingSlot);
			m_FrameBuffer.SetRenderColourTarget(m_MipLevels[i]);

			unsigned int textureWidth, textureHeight;
			m_MipLevels[i].GetTextureSize(&textureWidth, &textureHeight);
			IcePickRenderer::SetViewportRegion({ 0, 0 }, { textureWidth , textureHeight });

			shaderProgram.Use();
			IcePickRenderer::FullScreenPass();
		}
	}

	void MipChain::EndUpSample(Texture& targetTexture, ShaderProgram& shaderProgram) {
		if (!m_Initialised)
			return;

		unsigned int tempTextureBindingSlot = 0;
		Texture& mipLevelZero = m_MipLevels[0];
		mipLevelZero.Bind(tempTextureBindingSlot);
		shaderProgram.SetUniformInt32("u_SceneTextureSlot", tempTextureBindingSlot);
		m_FrameBuffer.SetRenderColourTarget(targetTexture);

		unsigned int textureWidth, textureHeight;
		targetTexture.GetTextureSize(&textureWidth, &textureHeight);
		IcePickRenderer::SetViewportRegion({ 0, 0 }, { textureWidth , textureHeight });

		shaderProgram.Use();
		IcePickRenderer::FullScreenPass();
	}

	void MipChain::Destroy() {

	}
}