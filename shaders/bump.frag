// bump.frag - Bump Mapping for the CYLINDER.
//
// Classic Blinn (1978) bump mapping: the geometry stays smooth, but the surface
// NORMAL is perturbed per fragment from the gradient of a height field
// (Bump-Map.jpg). We read the height at the four neighbouring texels and build
// a tangent-space normal from the finite-difference slopes
// (dH/du, dH/dv): N = normalize(-dH/du, -dH/dv, 1). Lighting that perturbed
// normal with Blinn-Phong makes the smooth cylinder look as if the brick
// courses and mortar grooves were really carved into it, with no extra polygons.
#version 330 core
in  vec2 vUV;
in  vec3 vTanFragPos;
in  vec3 vTanViewPos;
in  vec3 vTanLightPos;
out vec4 FragColor;

uniform sampler2D diffuseMap;
uniform sampler2D heightMap;
uniform float     bumpStrength;   // slope exaggeration (~6)
uniform float     uvRepeat;       // texture tiling factor

vec3 normalFromHeight(vec2 uv)
{
    vec2 texel = 1.0 / vec2(textureSize(heightMap, 0));
    float hl = texture(heightMap, uv - vec2(texel.x, 0.0)).r;
    float hr = texture(heightMap, uv + vec2(texel.x, 0.0)).r;
    float hd = texture(heightMap, uv - vec2(0.0, texel.y)).r;
    float hu = texture(heightMap, uv + vec2(0.0, texel.y)).r;
    // -gradient in x/y, +1 in z = the surface normal in tangent space.
    return normalize(vec3((hl - hr) * bumpStrength, (hd - hu) * bumpStrength, 1.0));
}

void main()
{
    vec2 uv = vUV * uvRepeat;

    vec3 N = normalFromHeight(uv);
    vec3 L = normalize(vTanLightPos - vTanFragPos);
    vec3 V = normalize(vTanViewPos  - vTanFragPos);
    vec3 H = normalize(L + V);

    vec3  base = texture(diffuseMap, uv).rgb;
    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), 24.0) * 0.25;

    vec3 color = base * (0.25 + 0.90 * diff) + vec3(spec);
    FragColor  = vec4(color, 1.0);
}
