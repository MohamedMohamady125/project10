// envmap.vs - vertex stage for the environment-mapped (cube-mapped) SPHERE.
// Passes world-space position and world-space normal to the fragment stage,
// where the reflection vector is computed and used to look up the cube map.
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;     // transpose(inverse(mat3(model)))

out vec3 vWorldPos;
out vec3 vNormal;

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    vWorldPos  = world.xyz;
    vNormal    = normalize(normalMatrix * aNormal);
    gl_Position = projection * view * world;
}
