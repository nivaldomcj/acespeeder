// One corner of a mesh: places it in the picture and lights it the way
// Direct3D's fixed pipeline did. SDL wants uniforms in space1 here.

// The mesh's own. Every push takes up a multiple of 256 bytes, so what is the
// same for a whole pass is in the other one.
cbuffer Object : register(b0, space1) {
  row_major float4x4 toWorld;
  // The fourth number is the highlight's power.
  float4 specular;
  float4 emissive;
  // Multiplies every color of the mesh.
  float4 tint;
  // Where the texture goes: scale, then offset.
  float4 texturePlace;
  // x: 1 if light falls on the mesh, 0 if it keeps its own colors.
  float4 lit;
};

cbuffer View : register(b1, space1) {
  row_major float4x4 toClip;
  float4 viewer;
  // The way the light shines.
  float4 lightDirection;
  float4 lightColor;
  float4 ambient;
};

struct Input {
  float3 position : TEXCOORD0;
  float3 normal : TEXCOORD1;
  float2 place : TEXCOORD2;
  float3 color : TEXCOORD3;
};

struct Output {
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
  // From the viewer.
  centroid float3 away : TEXCOORD5;
#endif
#ifdef WIRES
  // 1 at one corner of the triangle and 0 at the others, for each corner.
  float3 corner : TEXCOORD6;
#endif
};

#ifdef WIRES
Output main(Input input, uint number : SV_VertexID) {
#else
Output main(Input input) {
#endif
  float4 world = mul(float4(input.position, 1.0), toWorld);
  float3 color = input.color * tint.rgb;
#ifndef PLAIN
  float3 highlight = float3(0.0, 0.0, 0.0);
  if (lit.x > 0.5) {
    float3 normal = normalize(mul(input.normal, (float3x3)toWorld));
    float towardsLight = max(0.0, dot(normal, -lightDirection.xyz));
    color = saturate(color * (ambient.rgb + lightColor.rgb * towardsLight) +
                     emissive.rgb);
    if (towardsLight > 0.0) {
      float3 halfway =
          normalize(normalize(viewer.xyz - world.xyz) - lightDirection.xyz);
      float shine = pow(max(0.0, dot(normal, halfway)), specular.w);
      highlight = saturate(specular.rgb * lightColor.rgb * shine);
    }
  }
#endif

  Output output;
  output.position = mul(world, toClip);
  // The fourth number is how far ahead of the viewer the corner is, which
  // the fog needs.
  output.smoothColor = float4(color, output.position.w);
#ifndef PLAIN
  output.smoothHighlight = highlight;
  output.flatColor = output.smoothColor;
  output.flatHighlight = highlight;
#endif
  output.place = input.place * texturePlace.xy + texturePlace.zw;
  output.away = world.xyz - viewer.xyz;
#ifdef WIRES
  // Every triangle has three corners of its own.
  uint corner = number % 3;
  output.corner = float3(corner == 0, corner == 1, corner == 2);
#endif
  return output;
}
