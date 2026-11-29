layout(std140, binding = 0) uniform SceneDetails {
    mat4 ViewProjectionMatrix;
    vec3 CameraPosition;
    vec3 SunDirection;
    vec3 SunColour;
    vec3 AmbientLightColour;
    float BloomIntensity;
    float BloomThreshold;
    float AccumulatedTime;
};