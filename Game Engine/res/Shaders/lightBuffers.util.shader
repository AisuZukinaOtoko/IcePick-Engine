struct PointLight {
    vec3 Position;
    vec3 Colour;
    float Intensity;
};

struct SpotLight {
    vec3 Position;
    vec3 Direction;
    vec3 Colour;
};

layout(std430, binding = 1) readonly buffer PointLightsBuffer {
    uint PointLightCount;
    PointLight pointLights[];
};

layout(std430, binding = 2) readonly buffer SpotLightsBuffer {
    SpotLight spotLights[];
};

vec3 CalculateEnvironmentLight(in vec3 albedoColour, in vec3 normal, float shininess) {
    vec3 R = normalize(reflect(SunDirection, normalize(normal)));
    vec3 V = normalize(CameraPosition - v_Pos);

    vec3 outputColour = AmbientLightColour * albedoColour;
    float normalLightFactor = dot(normal, -SunDirection);
    if (normalLightFactor >= 0.0) {
        outputColour += (albedoColour * normalLightFactor) * SunColour;
        outputColour += vec3(1.0, 1.0, 1.0) * pow(max(dot(V, R), 0.0), 32.0 * shininess) * shininess * 0.2;
    }
    
    return outputColour;
}

vec3 CalculatePointLight(in PointLight pointLight, in vec3 normal, in vec4 albedoColour) {
    vec3 toLight = pointLight.Position - v_Pos;
    vec3 L = normalize(toLight);
    vec3 R = normalize(reflect(-L, normalize(normal)));
    vec3 V = normalize(CameraPosition - v_Pos);

    float attenuation = 1.0 / max(dot(toLight, toLight), 0.1);

    vec4 OutputColour = vec4(0.0);
    if (dot(normal, L) >= 0.0) {
        OutputColour += vec4((albedoColour.rgb * dot(normal, L)) * (pointLight.Colour * pointLight.Intensity), 0.0) * attenuation; // diffuse
        OutputColour += vec4(pointLight.Colour * pow(max(dot(V, R), 0.0), 32.0), 0.0) * attenuation * 0.2;
    }

    return OutputColour.rgb;
}