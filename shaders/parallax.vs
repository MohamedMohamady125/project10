// parallax.vs - vertex stage for the Parallax-mapped CUBE.
//
// Parallax and bump mapping both work in TANGENT SPACE (the per-surface frame
// where the texture's U axis is +x, V axis is +y, and the geometric normal is
// +z). We build the TBN basis from the interpolated normal and tangent, then
// transport the fragment, eye and light positions into tangent space so the
// fragment shader can march along the view ray and do lighting cheaply.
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
out vec3 vTanFragPos;      // fragment position, tangent space
out vec3 vTanViewPos;      // eye position,      tangent space
out vec3 vTanLightPos;     // light position,    tangent space

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    vUV = aTexCoord;

    // Build an orthonormal TBN basis (Gram-Schmidt keeps T perpendicular to N).
    vec3 N = normalize(normalMatrix * aNormal);
    vec3 T = normalize(normalMatrix * aTangent);
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T);

    // transpose(TBN) maps world space -> tangent space (TBN is orthonormal).
    mat3 toTangent = transpose(mat3(T, B, N));
    vTanFragPos  = toTangent * world.xyz;
    vTanViewPos  = toTangent * viewPos;
    vTanLightPos = toTangent * lightPos;

    gl_Position = projection * view * world;
}
