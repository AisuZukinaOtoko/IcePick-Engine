#version 450 core
layout(location = 0) out vec4 OutColour;
layout(location = 1) out uvec4 OutEntityMat;


in vec3 v_Pos;
in vec2 v_TexCoord;
in vec3 v_Normal;

uniform sampler2D  u_AlbedoTexUnit;
uniform float u_RoughnessValue;

#include "sceneDetails.util.shader"
#include "lightBuffers.util.shader"

#include "picking.util.shader"

#include "PBR.util.shader"

void main() {
    vec3 normal = normalize(v_Normal);
    vec4 albedoColour = texture(u_AlbedoTexUnit, v_TexCoord);
    float roughness = u_RoughnessValue;
    
    vec3 accumulatedLightContribution = vec3(0.0);

    accumulatedLightContribution += CalculateDirectionalLightContribution(SunDirection, SunColour, 3.0, normal, albedoColour.rgb, roughness);

    for (int i = 0; i < PointLightCount; i++) {
        accumulatedLightContribution += CalculatePointLightContribution(pointLights[i], normal, albedoColour.rgb, roughness);
    }
    
    float AO = 1.0;
    vec3 ambient = AmbientLightColour * albedoColour.rgb * AO;
    vec3 outputColour = ambient + accumulatedLightContribution;

    OutColour = vec4(outputColour, 1.0);
#ifdef VIEW_PICKING
    OutEntityMat = GetEntityMatSlot();
#endif
};