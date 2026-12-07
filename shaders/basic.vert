#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec3 aNormal;
layout (location = 4) in vec2 aTexCoord;

out vec3 vColor;
out vec3 vViewPos;
out vec3 vNormal;
out vec2 vTexCoord;
out vec3 vSunShadowCoord;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;
uniform mat3 uNormalMatrix; // invTransp(ModelView)
uniform mat4 uSunLightSpaceMatrix;
uniform int uUseVertexUV;
uniform float uTexScale;

void main(void) {
    vec4 worldPos = uModel * vec4(aPosition, 1.0);
    vec4 viewPos = uView * worldPos;

    vColor = aColor;
    vViewPos = viewPos.xyz;
    vNormal = uNormalMatrix * aNormal;
    vTexCoord = (uUseVertexUV == 1) ? aTexCoord : (aPosition.xz * uTexScale);
    vSunShadowCoord = (uSunLightSpaceMatrix * worldPos).xyz * 0.5 + 0.5;

    gl_Position = uProj * viewPos;
}
