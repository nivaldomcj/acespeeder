// One pixel of a mesh: its texture times its color, lighter where the small
// light is near, then the highlight, then the fog. SDL wants textures in
// space2 and uniforms in space3 here.

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);
#ifdef MIRROR
// All that is around, in a round picture: straight above is its middle, and
// the farther from there the lower, to its rim, which is straight below.
Texture2D<float4> surroundings : register(t1, space2);
SamplerState surroundingsSampler : register(s1, space2);
#endif

cbuffer Look : register(b0, space3) {
  float4 fogColor;
  // x: where the fog starts, y: where it hides everything, z: 1 for fog that
  // counts how far ahead something is, 2 for how far away, w: 1 if each
  // triangle has one color.
  float4 fogAndShading;
  // The small light, where it reaches the mesh: its place, from the viewer,
  // and one over its reach's square, which is 0 for none; then its color.
  float4 lightPlace;
  float4 lightColor;
#ifdef MIRROR
  // How much is mirrored, x: from straight before, y: from along the surface.
  float4 mirror;
  // The way to the light that shines one way, and how small its spot is; then
  // the spot's color.
  float4 towardsLight;
  float4 shine;
#endif
};

// At a triangle's edge the middle of a pixel can be outside it. The colors
// and the fog come from a place inside (centroid); the texture doesn't, as
// the steps from pixel to pixel, which decide its size, have to be even.
struct Input {
  float4 position : SV_Position;
  centroid float4 smoothColor : TEXCOORD0;
#ifdef PLAIN
  float2 place : TEXCOORD1;
  centroid float3 away : TEXCOORD2;
#else
  centroid float3 smoothHighlight : TEXCOORD1;
  nointerpolation float4 flatColor : TEXCOORD2;
  nointerpolation float3 flatHighlight : TEXCOORD3;
  float2 place : TEXCOORD4;
  centroid float3 away : TEXCOORD5;
#endif
#ifdef MIRROR
  centroid float3 normal : TEXCOORD6;
#endif
#ifdef WIRES
  float3 corner : TEXCOORD6;
#endif
};

float4 main(Input input) : SV_Target0 {
#ifdef WIRES
  // How many pixels it is to each side of the triangle: only the sides show.
  float3 across = ddx(input.corner);
  float3 down = ddy(input.corner);
  float3 away = input.corner / sqrt(across * across + down * down);
  if (min(away.x, min(away.y, away.z)) > 1.0) {
    discard;
  }
#endif
#ifdef PLAIN
  float3 color = input.smoothColor.rgb;
  float3 highlight = float3(0.0, 0.0, 0.0);
#else
  bool isFlat = fogAndShading.w > 0.5;
  float3 color = isFlat ? input.flatColor.rgb : input.smoothColor.rgb;
  float3 highlight = isFlat ? input.flatHighlight : input.smoothHighlight;
#endif
  float3 lighter = float3(1.0, 1.0, 1.0);
  if (lightPlace.w > 0.0) {
    float3 between = lightPlace.xyz - input.away;
    float left = saturate(1.0 - dot(between, between) * lightPlace.w);
    lighter += lightColor.rgb * (left * left);
  }
  color = color * picture.Sample(pictureSampler, input.place).rgb * lighter;
#ifdef MIRROR
  float3 normal = normalize(input.normal);
  float3 from = normalize(input.away);
  float3 seen = reflect(from, normal);
  // As far from the picture's middle as the sine of half the angle from
  // straight above. Never quite straight below, which is all of the rim.
  float2 across = seen.xz + 0.00001;
  float2 aside =
      across / length(across) * sqrt(saturate(0.5 - 0.5 * seen.y));
  // One of its smaller sizes where a pixel mirrors a wide piece. Worked out
  // from the way it looks, as the place in the picture jumps straight below.
  float2 size;
  surroundings.GetDimensions(size.x, size.y);
  float wide = max(length(ddx(seen)), length(ddy(seen))) * 0.25 * size.x;
  float3 around = surroundings
                      .SampleLevel(surroundingsSampler, 0.5 + 0.5 * aside,
                                   log2(max(wide, 1.0)))
                      .rgb;
  float slant = 1.0 - saturate(-dot(from, normal));
  float much = lerp(mirror.x, mirror.y, slant * slant * slant);
  color = saturate(color);
  color += saturate(around * much) * (1.0 - color);
  // The light's own spot, in place of the highlight from the corners. It fades
  // out where the surface turns away from the light, but not yet on a level one
  // under the lowest light there is.
  float3 halfway = normalize(towardsLight.xyz - from);
  highlight =
      saturate(shine.rgb * pow(saturate(dot(normal, halfway)), towardsLight.w)) *
      saturate(5.0 * dot(normal, towardsLight.xyz));
#endif
  color = saturate(color + highlight);
  if (fogAndShading.z > 0.5) {
    float distance =
        fogAndShading.z > 1.5 ? length(input.away) : input.smoothColor.w;
    float hidden = saturate((distance - fogAndShading.x) /
                            (fogAndShading.y - fogAndShading.x));
    color = lerp(color, fogColor.rgb, hidden);
  }
  return float4(color, 1.0);
}
