#version 450 core
layout(location = 0) out vec4 OutColour;

in vec2 v_TexCoord;

uniform sampler2D  u_SceneTextureSlot;

#include "sceneDetails.util.shader"

void main(){
    vec4 sceneColour = texture(u_SceneTextureSlot, v_TexCoord);
    float threshold = 1.0f;
    vec3 weights = vec3(0.25f, 0.6f, 0.15f);
    float luminance = dot(sceneColour.rgb, weights);
    OutColour = (luminance > BloomThreshold) ? vec4((sceneColour.rgb * (luminance - BloomThreshold)), 1.0) : vec4(0.0f, 0.0f, 0.0f, 0.0f);
}