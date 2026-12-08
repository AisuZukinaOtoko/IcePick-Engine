#version 450 core
layout(location = 0) out vec4 OutColour;

in vec2 v_TexCoord;

uniform sampler2D  u_SceneTextureSlot;

#include "sceneDetails.util.shader"

void main(){
    vec2 texelSize = 1.0 / vec2(textureSize(u_SceneTextureSlot, 0));

    vec3 result = vec3(0.0);

    // Outer corners: weight 1
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2(-1.0, -1.0)).rgb;
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2( 1.0, -1.0)).rgb;
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2(-1.0,  1.0)).rgb;
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2( 1.0,  1.0)).rgb;

    // Edge samples: weight 2
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2( 0.0, -1.0)).rgb * 2.0;
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2( 0.0,  1.0)).rgb * 2.0;
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2(-1.0,  0.0)).rgb * 2.0;
    result += texture(u_SceneTextureSlot, v_TexCoord + texelSize * vec2( 1.0,  0.0)).rgb * 2.0;

    // Centre: weight 4
    result += texture(u_SceneTextureSlot, v_TexCoord).rgb * 4.0;

    // Total weight = 16
    result /= 16.0;
    //result *= BloomIntensity;

    OutColour = vec4(result, 0.0);
    //OutColour = texture(u_SceneTextureSlot, v_TexCoord);
}