// bump.vs - vertex stage for the Bump-mapped CYLINDER.
// Identical tangent-space setup to parallax.vs: it builds the TBN basis and
// moves the fragment, eye and light positions into tangent space. Bump mapping
// does NOT shift texture coordinates (that is parallax mapping); it only needs
// the tangent-space light/view directions to light the perturbed normal.
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in vec3 aTangent;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;
uniform vec3 lightPos;
uniform vec3 viewPos;

out vec2 vUV;
out vec3 vTanFragPos;
out vec3 vTanViewPos;
out vec3 vTanLightPos;

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    vUV = aTexCoord;

    vec3 N = normalize(normalMatrix * aNormal);
    vec3 T = normalize(normalMatrix * aTangent);
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T);

    mat3 toTangent = transpose(mat3(T, B, N));
    vTanFragPos  = toTangent * world.xyz;
    vTanViewPos  = toTangent * viewPos;
    vTanLightPos = toTangent * lightPos;

    gl_Position = projection * view * world;
}
