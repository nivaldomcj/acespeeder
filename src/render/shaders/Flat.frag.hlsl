// One pixel of a flat picture: its texture times its color. The texture's
// colors are already multiplied by how much they cover. SDL wants textures
// in space2 and uniforms in space3 here.

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer Look : register(b0, space3) {
  float4 tint;
  // The part of the texture that may be read, left, top, right and bottom:
  // smoothing must not bring in the picture next to it on its sheet.
  float4 bounds;
};

struct Input {
  float4 position : SV_Position;
  float2 place : TEXCOORD0;
};

float4 main(Input input) : SV_Target0 {
  float2 place = clamp(input.place, bounds.xy, bounds.zw);
  float4 color = picture.Sample(pictureSampler, place);
  return float4(color.rgb * tint.rgb, color.a);
}
