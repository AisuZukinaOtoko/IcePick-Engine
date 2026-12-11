#define PI 3.14159265359

float CalculateNormalDistributionGGX(in float roughness, in vec3 normal, in vec3 halfVector) {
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

vec3 CalculateFresnelSchlick(in vec3 vposToCamera, in vec3 halfVector) {
    float vDotH = dot(vposToCamera, halfVector);

    vec3 baseReflectivity = vec3(0.04);

    // if (isMetal) {
    //   baseReflectivity = materialColour;
    //}
    return baseReflectivity + (1.0 - baseReflectivity) * pow(clamp(1.0 - vDotH, 0.0, 1.0), 5.0);
}

vec3 CalculatePointLightContribution(in PointLight pointLight, in vec3 normal, in vec3 albedo, in float roughness) {
    vec3 toLight = pointLight.Position - v_Pos;
    float attenuation = 1.0 / max(dot(toLight, toLight), 0.1);
    vec3 radiance = pointLight.Colour * attenuation * pointLight.Intensity;

    vec3 vposToLight = normalize(toLight);
    vec3 vposToCamera = normalize(CameraPosition - v_Pos);
    vec3 halfVector = normalize(vposToCamera + vposToLight);

    roughness = clamp(roughness, 0.05, 1.0);
    float D = CalculateNormalDistributionGGX(roughness, normal, halfVector);
    float G = CalculateGeometrySmith(roughness, normal, vposToCamera, vposToLight);
    vec3 F = CalculateFresnelSchlick(vposToCamera, halfVector);

    float denominator = 4.0 * max(dot(normal, vposToLight), 0.0) * max(dot(normal, vposToCamera), 0.0) + 0.0001;
    vec3 specular = (D * G * F) / denominator;

    vec3 KD = vec3(1.0) - F;
    
    float nDotL = max(dot(normal, vposToLight), 0.0);
    return (KD * albedo / PI + specular) * radiance * nDotL;
}

vec3 CalculateDirectionalLightContribution(in vec3 lightDirection, in vec3 lightColour, in float lightIntensity, in vec3 normal, in vec3 albedo, in float roughness) {
    vec3 toLight = -lightDirection;
    vec3 radiance = lightColour * lightIntensity;

    vec3 vposToLight = normalize(toLight);
    vec3 vposToCamera = normalize(CameraPosition - v_Pos);
    vec3 halfVector = normalize(vposToCamera + vposToLight);

    roughness = clamp(roughness, 0.05, 1.0);
    float D = CalculateNormalDistributionGGX(roughness, normal, halfVector);
    float G = CalculateGeometrySmith(roughness, normal, vposToCamera, vposToLight);
    vec3 F = CalculateFresnelSchlick(vposToCamera, halfVector);

    float denominator = 4.0 * max(dot(normal, vposToLight), 0.0) * max(dot(normal, vposToCamera), 0.0) + 0.0001;
    vec3 specular = (D * G * F) / denominator;

    vec3 KD = vec3(1.0) - F;
    
    float nDotL = max(dot(normal, vposToLight), 0.0);
    return (KD * albedo / PI + specular) * radiance * nDotL;
}