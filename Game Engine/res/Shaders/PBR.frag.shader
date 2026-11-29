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

#define PI 3.14159265359

float CalculateNormalDistributionGGX(in float roughness, in vec3 normal, in vec3 vposToCamera) {
    vec3 halfVector = normalize(normal + vposToCamera);
    float roughness4 = roughness * roughness * roughness * roughness;
    float nDotH2 = dot(normal, halfVector) * dot(normal, halfVector);
    float D = nDotH2 * (roughness4 - 1.0) + 1.0;

    return (roughness4) / (PI * D * D);
}


float CalculateGeometrySchlickGGX(in float roughness, in float nDotV) {
    float K = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    return nDotV / (nDotV * (1.0 - K) + K);
}

float CalculateGeometrySmith(in float roughness, in vec3 normal, in vec3 vposToCamera, in vec3 vposToLight) {
    float nDotV = max(dot(normal, vposToCamera), 0.0);
    float nDotL = max(dot(normal, vposToLight), 0.0);

    float GGX1 = CalculateGeometrySchlickGGX(roughness, nDotV);
    float GGX2 = CalculateGeometrySchlickGGX(roughness, nDotL);
    return GGX1 * GGX2;
}

vec3 CalculateFresnelSchlick(in vec3 normal, in vec3 vposToCamera) {
    vec3 halfVector = normalize(normal + vposToCamera);
    float vDotH = dot(vposToCamera, halfVector);

    vec3 baseReflectivity = vec3(0.04);

    // if (isMetal) {
    //   baseReflectivity = materialColour;
    //}
    return baseReflectivity + (1.0 - baseReflectivity) * pow(clamp(1.0 - vDotH, 0.0, 1.0), 5);
}

vec3 CalculatePointLightContribution(in PointLight pointLight, in vec3 normal, in vec3 albedo, in float roughness) {
    vec3 toLight = pointLight.Position - v_Pos;
    float attenuation = 1.0 / max(dot(toLight, toLight), 0.1);
    vec3 radiance = pointLight.Colour * attenuation;

    vec3 vposToLight = normalize(toLight);
    vec3 vposToCamera = normalize(CameraPosition - v_Pos);

    float D = CalculateNormalDistributionGGX(roughness, normal, vposToCamera);
    float G = CalculateGeometrySmith(roughness, normal, vposToCamera, vposToLight);
    vec3 F = CalculateFresnelSchlick(normal, vposToCamera);
    vec3 specular = (D * G * F) / (4.0 * dot(normal, vposToLight) * dot(normal, vposToCamera));

    float KD = 1.0;
    
    float nDotL = max(dot(normal, vposToLight), 0.0);
    return (KD * albedo / PI + specular) * radiance * nDotL;
}

void main() {
    vec3 normal = normalize(v_Normal);
    vec4 albedoColour = texture(u_AlbedoTexUnit, v_TexCoord);
    float roughness = u_RoughnessValue;
    
    vec3 accumulatedLightContribution = vec3(0.0);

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