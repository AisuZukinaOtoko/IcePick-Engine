#pragma once
#include "Texture.h"
#include "ShaderProgram.h"
#include "FrameBuffer.h"
#include <vector>

namespace IcePickRenderer {
	class ShaderProgram;

	class MipChain {
	public:
		void Init(unsigned int nativeWidth, unsigned int nativeHeight);
		void BeginDownSample(Texture& sourceTexture, ShaderProgram& shaderProgram);
		void DownSample(ShaderProgram& shaderProgram);
		void UpSample(ShaderProgram& shaderProgram);
		void EndUpSample(Texture& targetTexture, ShaderProgram& shaderProgram);
		void Destroy();
	private:
		bool m_Initialised = false;
		std::vector<Texture> m_MipLevels;
		FrameBuffer m_FrameBuffer;
	};
}