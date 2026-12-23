// One pixel of a picture blurred along one direction: the mean of those
// around it, the nearer the more, as far as eight steps away. Between two
// pixels a texture gives their mean, so nine places stand for 17. SDL wants
// textures in space2 and uniforms in space3 here.

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer Blur : register(b0, space3) {
  // One step across and down, in parts of the picture, and how many times as
  // bright it gets.
  float4 along;
};

struct Input {
  float4 position : SV_Position;
  float2 place : TEXCOORD0;
};

float4 main(Input input) : SV_Target0 {
  // A bell curve that is four steps wide.
  const float STEPS[5] = {0.0, 1.4766, 3.4455, 5.4149, 7.3849};
  const float PARTS[5] = {0.1032, 0.1910, 0.1404, 0.0807, 0.0363};
  float3 color = picture.Sample(pictureSampler, input.place).rgb * PARTS[0];
  for (int i = 1; i < 5; ++i) {
    float2 away = along.xy * STEPS[i];
    color += picture.Sample(pictureSampler, input.place + away).rgb * PARTS[i];
    color += picture.Sample(pictureSampler, input.place - away).rgb * PARTS[i];
  }
  return float4(color * along.z, 1.0);
}
