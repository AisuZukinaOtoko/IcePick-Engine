#version 450 core
layout(location = 0) out vec4 OutColour;

in vec2 v_TexCoord;

uniform vec2 u_BlurDirection;
uniform sampler2D  u_SceneTextureSlot;

const int blurWeightNum = 5;
float blurWeights[blurWeightNum] = float[](0.2270270270, 0.1945945946, 0.1216216216, 0.0540540541, 0.0162162162);

void main(){
	vec2 texelSize = 1.0 / vec2(textureSize(u_SceneTextureSlot, 0));
	//vec4 outputColour = texture(u_SceneTextureSlot, v_TexCoord);
	vec2 offset = texelSize * u_BlurDirection;

    vec4 outputColour = texture(u_SceneTextureSlot, v_TexCoord) * blurWeights[0];

    for (int i = 1; i < blurWeightNum; i++) {
        outputColour += texture(u_SceneTextureSlot, v_TexCoord + offset * float(i)) * blurWeights[i];
        outputColour += texture(u_SceneTextureSlot, v_TexCoord - offset * float(i)) * blurWeights[i];
    }

	OutColour = vec4(outputColour.rgb * 0.8, 1.0);
}