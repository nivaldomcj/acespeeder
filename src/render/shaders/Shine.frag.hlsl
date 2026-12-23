// One pixel of what shines, for the glow around it: its texture times its
// color, as bright as the glow is to be. What doesn't shine is black here and
// hides what is behind it. SDL wants textures in space2 and uniforms in
// space3 here.

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer Shine : register(b0, space3) {
  // As in Scene.frag.hlsl.
  float4 fogAndShading;
  // x: how bright, y: 1 if only as much as the texture's fourth number says.
  float4 glow;
};

// What Plain.vert.hlsl gives.
struct Input {
  float4 position : SV_Position;
  centroid float4 smoothColor : TEXCOORD0;
  float2 place : TEXCOORD1;
  centroid float3 away : TEXCOORD2;
};

float4 main(Input input) : SV_Target0 {
  float4 own = picture.Sample(pictureSampler, input.place);
  float bright = glow.x * lerp(1.0, own.a, glow.y);
  if (fogAndShading.z > 0.5) {
    float distance =
        fogAndShading.z > 1.5 ? length(input.away) : input.smoothColor.w;
    bright *= saturate((fogAndShading.y - distance) /
                       (fogAndShading.y - fogAndShading.x));
  }
  return float4(saturate(input.smoothColor.rgb * own.rgb) * bright, 1.0);
}
