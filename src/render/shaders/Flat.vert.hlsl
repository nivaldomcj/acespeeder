// One corner of a flat picture, made from its number: no mesh is needed.
// SDL wants uniforms in space1 here.

cbuffer Place : register(b0, space1) {
  // Left, top, right and bottom on the screen, from -1 to 1 with y up.
  float4 to;
  // The same in the texture, from 0 to 1 with v down.
  float4 from;
  // x: how much farther right the top is than the bottom.
  float4 lean;
};

struct Output {
  float4 position : SV_Position;
  float2 place : TEXCOORD0;
};

Output main(uint corner : SV_VertexID) {
  // Two triangles: left top, right top, right bottom, and left top, right
  // bottom, left bottom.
  bool isRight = corner == 1 || corner == 2 || corner == 4;
  bool isLow = corner == 2 || corner == 4 || corner == 5;
  Output output;
  output.position = float4((isRight ? to.z : to.x) + (isLow ? 0.0 : lean.x),
                           isLow ? to.w : to.y, 0.0, 1.0);
  output.place = float2(isRight ? from.z : from.x, isLow ? from.w : from.y);
  return output;
}
