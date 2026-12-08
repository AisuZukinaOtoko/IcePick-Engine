#version 450 core
layout(location = 0) out vec4 OutColour;

in vec2 v_TexCoord;

uniform sampler2D  u_SceneTextureSlot;

#include "sceneDetails.util.shader"

void main(){
    vec4 bloomTexture = texture(u_SceneTextureSlot, v_TexCoord);
    OutColour = vec4(bloomTexture.rgb * BloomIntensity, 0.0);
}