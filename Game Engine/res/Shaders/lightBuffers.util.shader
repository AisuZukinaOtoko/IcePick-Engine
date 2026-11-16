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

vec3 CalculatePointLight(in PointLight pointLight, in vec3 normal, in vec4 diffuseColour) {
    vec3 L = normalize(pointLight.Position - v_Pos);
    vec3 R = normalize(reflect(-L, normalize(normal)));
    vec3 V = normalize(CameraPosition - v_Pos);

    const vec3 tempAmbientColour = vec3(0.525f, 0.565f, 0.565f) * 0.8f;
    vec4 OutputColour = vec4(0.0f);
    if (dot(normal, L)  < 0.0f){
        OutputColour = vec4(tempAmbientColour * diffuseColour.xyz, diffuseColour.a);
    }
    else {
        OutputColour += vec4(tempAmbientColour * diffuseColour.xyz, diffuseColour.a); // ambient
        OutputColour += vec4((diffuseColour.rgb * dot(normal, L)) * (pointLight.Colour * pointLight.Intensity), 0.0f); // diffuse
        OutputColour += vec4(diffuseColour.rgb * pointLight.Colour * pow(max(dot(V, R), 0.0), 32.0f), 0.0f);
    }
    return OutputColour.rgb;
} 