#version 450 core
layout(location = 0) out vec4 OutColour;

in vec3 v_Pos;
in vec2 v_TexCoord;
in vec3 v_Normal;

uniform sampler2D  u_AlbedoTexUnit;

const vec3 tempLightPosition = vec3(2.0f, 3.0f, 4.0f);
const vec3 tempLightColour = vec3(1.0f, 1.0f, 1.0f);
const float tempLightIntensity = 0.68f;
const vec3 tempAmbientColour = vec3(0.525f, 0.565f, 0.565f) * 0.8f;

#include "sceneDetails.util.shader"
#include "lightBuffers.util.shader"

#include "PBR.util.shader"

void main() {
    vec4 OutputColour = vec4(0.0f);

    vec3 normal = normalize(v_Normal);
    vec3 L = normalize(tempLightPosition - vec3(0.0f));
    vec3 R = normalize(reflect(-L, normalize(normal)));
    vec3 V = normalize(CameraPosition - v_Pos);

    vec4 albedoColour = texture(u_AlbedoTexUnit, v_TexCoord);
    float roughness = 1.0;

    vec3 accumulatedLightContribution = vec3(0.0);

    for (int i = 0; i < PointLightCount; i++) {
        accumulatedLightContribution += CalculatePointLightContribution(pointLights[i], normal, albedoColour.rgb, roughness);
    }
    
    float AO = 1.0;
    vec3 ambient = AmbientLightColour * albedoColour.rgb * AO;
    vec3 outputColour = ambient + accumulatedLightContribution;

    OutColour = vec4(outputColour, 1.0);
}