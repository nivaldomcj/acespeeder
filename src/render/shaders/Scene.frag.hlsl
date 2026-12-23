// One pixel of a mesh: its texture times its color, then the highlight,
// then the fog. SDL wants textures in space2 and uniforms in space3 here.

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer Look : register(b0, space3) {
  float4 fogColor;
  // x: where the fog starts, y: where it hides everything, z: 1 for fog that
  // counts how far ahead something is, 2 for how far away, w: 1 if each
  // triangle has one color.
  float4 fogAndShading;
};

// At a triangle's edge the middle of a pixel can be outside it. The colors
// and the fog come from a place inside (centroid); the texture doesn't, as
// the steps from pixel to pixel, which decide its size, have to be even.
struct Input {
  float4 position : SV_Position;
  centroid float4 smoothColor : TEXCOORD0;
  centroid float3 smoothHighlight : TEXCOORD1;
  nointerpolation float4 flatColor : TEXCOORD2;
  nointerpolation float3 flatHighlight : TEXCOORD3;
  float2 place : TEXCOORD4;
  centroid float3 away : TEXCOORD5;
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
  bool isFlat = fogAndShading.w > 0.5;
  float3 color = isFlat ? input.flatColor.rgb : input.smoothColor.rgb;
  float3 highlight = isFlat ? input.flatHighlight : input.smoothHighlight;
  color = saturate(
      color * picture.Sample(pictureSampler, input.place).rgb + highlight);
  if (fogAndShading.z > 0.5) {
    float distance =
        fogAndShading.z > 1.5 ? length(input.away) : input.smoothColor.w;
    float hidden = saturate((distance - fogAndShading.x) /
                            (fogAndShading.y - fogAndShading.x));
    color = lerp(color, fogColor.rgb, hidden);
  }
  return float4(color, 1.0);
}
