// One pixel of a finished picture, smeared along the way that what it shows
// goes past the viewer. How near that is stands in the picture's fourth
// number: one less it is 1 at NEAR units and nearer, 0 for what is infinitely
// far away or goes along with the viewer, and stays sharp. SDL wants textures
// in space2 and uniforms in space3 here.

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer Rush : register(b0, space3) {
  // How far the viewer goes while the picture is taken, to the right, up and
  // ahead, in units, over NEAR; then the longest smear, in picture heights.
  float4 way;
  // Half of what the picture shows across and up, one unit ahead; then its
  // size in pixels.
  float4 view;
  // Where it is in the texture: left, top, right and bottom.
  float4 part;
};

struct Input {
  float4 position : SV_Position;
  float2 place : TEXCOORD0;
};

float4 main(Input input) : SV_Target0 {
  float4 here = picture.SampleLevel(pictureSampler, input.place, 0.0);
  float near = 1.0 - here.a;
  float2 size = part.zw - part.xy;
  float2 inside = (input.place - part.xy) / size;
  float2 seen = float2(2.0 * inside.x - 1.0, 1.0 - 2.0 * inside.y);
  float2 moved = near * (seen * way.z - way.xy / view.xy);
  // In parts of the picture, with y down.
  float2 smear = 0.5 * float2(moved.x, -moved.y);
  float2 pixels = smear * view.zw;
  float length2 = dot(pixels, pixels);
  if (length2 < 1.0) {
    return float4(here.rgb, 1.0);
  }
  float longest = way.w * view.w;
  smear *= size * min(1.0, longest / sqrt(length2));
  // Other places from pixel to pixel, or the steps would show: Jorge Jimenez's
  // interleaved gradient noise (SIGGRAPH 2014).
  float noise = frac(
      52.9829189 * frac(dot(input.position.xy, float2(0.06711056, 0.00583715))));
  float2 rim = 0.5 * size / view.zw;
  const int STEPS = 8;
  float3 color = here.rgb;
  float shares = 1.0;
  for (int i = 0; i < STEPS; ++i) {
    float along = (float(i) + noise) / float(STEPS) - 0.5;
    // Nothing from beyond the picture, nor half of it: between its last pixel
    // and the next one both are read.
    float2 place =
        clamp(input.place + along * smear, part.xy + rim, part.zw - rim);
    float4 there = picture.SampleLevel(pictureSampler, place, 0.0);
    // What goes past more slowly than this leaves less in the smear, and what
    // stays sharp nothing.
    float share = saturate((1.0 - there.a) / near);
    color += there.rgb * share;
    shares += share;
  }
  return float4(color / shares, 1.0);
}
