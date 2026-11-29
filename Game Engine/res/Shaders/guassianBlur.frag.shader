#version 450 core
layout(location = 0) out vec4 OutColour;

in vec2 v_TexCoord;

uniform vec2 u_BlurDirection;
uniform sampler2D  u_SceneTextureSlot;

const float blurWeightNum = 5;
float blurWeights[blurWeightNum] = float[](0.2270270270, 0.1945945946, 0.1216216216, 0.0540540541, 0.0162162162);

void main(){
	vec2 texelSize = 1.0 / vec2(textureSize(u_SceneTextureSlot, 0));
	//vec4 outputColour = texture(u_SceneTextureSlot, v_TexCoord);
	vec4 outputColour = vec4(0.0);

	for (int i = 0; i < blurWeightNum; i++) {
		outputColour += texture(u_SceneTextureSlot, v_TexCoord + (texelSize * u_BlurDirection * i)) * blurWeights[i];
		outputColour += texture(u_SceneTextureSlot, v_TexCoord - (texelSize * u_BlurDirection * i)) * blurWeights[i];
	}

	OutColour = vec4(colour, 1.0);
}