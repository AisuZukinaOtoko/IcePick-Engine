#version 450 core
layout(location = 0) out vec4 OutColour;
layout(location = 1) out uvec4 OutEntityMat;


in vec3 v_Pos;
in vec2 v_TexCoord;
in vec3 v_Normal;

uniform sampler2D  u_AlbedoTexUnit;

#include "sceneDetails.util.shader"
#include "lightBuffers.util.shader"

#include "picking.util.shader"

void main() {
    vec3 normal = normalize(v_Normal);

    vec4 diffuseColour = texture(u_AlbedoTexUnit, v_TexCoord);

    vec4 OutputColour = vec4(0.0, 0.0, 0.0, 1.0);
    OutputColour += vec4(CalculateEnvironmentLight(diffuseColour.rgb, normal, 1.0), 0.0);
    for (int i = 0; i < PointLightCount; i++)
        OutputColour += vec4(CalculatePointLight(pointLights[i], normal, diffuseColour), 0.0);

    OutColour = OutputColour;
#ifdef VIEW_PICKING
    OutEntityMat = GetEntityMatSlot();
#endif
}