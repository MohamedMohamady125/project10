// parallax.frag - Parallax Mapping (Parallax Occlusion Mapping) for the CUBE.
//
// A height field (Bump-Map.jpg, white = high brick, dark = deep mortar) is used
// to fake real surface relief on a flat face. We treat the texture as a depth
// slab of thickness heightScale and MARCH the tangent-space view ray through it
// in equal depth layers until the ray passes below the stored height; one linear
// interpolation between the last two layers (the "occlusion" refinement) gives
// the parallax-shifted texture coordinate. Sampling the diffuse map (Bump-
// Picture.jpg) at that shifted coordinate makes near-side bricks cover far-side
// mortar as the camera moves, so the flat face looks genuinely bumpy.
// (Kaneko 2001; Tatarchuk / Policarpo parallax-occlusion mapping, 2005-06.)
#version 330 core
in  vec2 vUV;
in  vec3 vTanFragPos;
in  vec3 vTanViewPos;
in  vec3 vTanLightPos;
out vec4 FragColor;

uniform sampler2D diffuseMap;
uniform sampler2D heightMap;
uniform float     heightScale;   // relief depth (~0.06)
uniform float     uvRepeat;      // texture tiling factor

// March the view ray V (tangent space) through the height field; return the
// parallax-corrected UV. More layers are used at grazing angles (steeper shift).
vec2 parallaxUV(vec2 uv, vec3 V)
{
    const float minLayers = 16.0;
    const float maxLayers = 48.0;
    float numLayers = mix(maxLayers, minLayers, abs(dot(vec3(0.0, 0.0, 1.0), V)));

    float layerDepth   = 1.0 / numLayers;
    float currentDepth = 0.0;

    // Total UV shift across the full slab depth, and the per-layer step.
    vec2 P    = (V.xy / V.z) * heightScale;
    vec2 dUV  = P / numLayers;

    vec2  curUV   = uv;
    float curH    = 1.0 - texture(heightMap, curUV).r;   // depth = 1 - height
    while (currentDepth < curH)
    {
        curUV        -= dUV;
        curH          = 1.0 - texture(heightMap, curUV).r;
        currentDepth += layerDepth;
    }

    // Occlusion refinement: lerp between the layer before and after the hit.
    vec2  prevUV      = curUV + dUV;
    float afterDepth  = curH - currentDepth;
    float beforeDepth = (1.0 - texture(heightMap, prevUV).r) - currentDepth + layerDepth;
    float weight      = afterDepth / (afterDepth - beforeDepth);
    return mix(curUV, prevUV, weight);
}

// Derive a tangent-space normal from the height field (central differences).
vec3 normalFromHeight(vec2 uv, float strength)
{
    vec2 texel = 1.0 / vec2(textureSize(heightMap, 0));
    float hl = texture(heightMap, uv - vec2(texel.x, 0.0)).r;
    float hr = texture(heightMap, uv + vec2(texel.x, 0.0)).r;
    float hd = texture(heightMap, uv - vec2(0.0, texel.y)).r;
    float hu = texture(heightMap, uv + vec2(0.0, texel.y)).r;
    return normalize(vec3((hl - hr) * strength, (hd - hu) * strength, 1.0));
}

void main()
{
    vec3 V  = normalize(vTanViewPos - vTanFragPos);
    vec2 uv = parallaxUV(vUV * uvRepeat, V);

    vec3 N = normalFromHeight(uv, 2.5);
    vec3 L = normalize(vTanLightPos - vTanFragPos);
    vec3 H = normalize(L + V);

    vec3  base = texture(diffuseMap, uv).rgb;
    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), 32.0) * 0.30;

    vec3 color = base * (0.25 + 0.85 * diff) + vec3(spec);
    FragColor  = vec4(color, 1.0);
}
