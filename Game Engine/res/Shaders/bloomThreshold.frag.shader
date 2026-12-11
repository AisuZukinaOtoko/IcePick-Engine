#version 450 core
layout(location = 0) out vec4 OutColour;

in vec2 v_TexCoord;

uniform sampler2D  u_SceneTextureSlot;

#include "sceneDetails.util.shader"

void main(){
    vec4 sceneColour = texture(u_SceneTextureSlot, v_TexCoord);
    vec3 weights = vec3(0.2126, 0.7152, 0.0722);
    float luminance = dot(sceneColour.rgb, weights);
    OutColour = (luminance > BloomThreshold) ? vec4((sceneColour.rgb * (max(luminance - BloomThreshold, 0.0) / max(luminance, 0.0001))), 1.0) : vec4(0.0, 0.0, 0.0, 0.0);
}