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
  // x: 1 if light falls on the mesh, the scene's on a lit one and the sky's on
  // an unlit one, 0 if it keeps its own colors. y: how much the normal leans
  // outwards for what mirrors.
  float4 lit;
};

struct Light {
  // From these sides, without a direction.
  float4 above;
  float4 around;
  float4 below;
  // What shines one way, and that way.
  float4 color;
  float4 direction;
};

cbuffer View : register(b1, space1) {
  row_major float4x4 toClip;
  float4 viewer;
  // For lit meshes, and for unlit ones under the sky.
  Light light;
  Light skyLight;
};

// What a surface gets of a light, square to the normal. Exactly the same from
// all sides if the light is.
float3 Falling(Light on, float3 normal, float towardsLight) {
  float3 far = normal.y > 0.0 ? on.above.rgb : on.below.rgb;
  return on.around.rgb + (far - on.around.rgb) * abs(normal.y) +
         on.color.rgb * towardsLight;
}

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
#ifdef MIRROR
  centroid float3 normal : TEXCOORD6;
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
#ifdef PLAIN
  if (lit.x > 0.5) {
    // Buildings are stretched, each to its own height: what leans on them
    // gets steeper as they get higher, and the other way round.
    float3 square = float3(dot(toWorld[0].xyz, toWorld[0].xyz),
                           dot(toWorld[1].xyz, toWorld[1].xyz),
                           dot(toWorld[2].xyz, toWorld[2].xyz));
    float3 normal =
        normalize(mul(input.normal / square, (float3x3)toWorld));
    float towardsLight = max(0.0, dot(normal, -skyLight.direction.xyz));
    // Can be more than 1: a texture is darker than that.
    color *= Falling(skyLight, normal, towardsLight);
  }
#else
  float3 highlight = float3(0.0, 0.0, 0.0);
  if (lit.x > 0.5) {
    float3 normal = normalize(mul(input.normal, (float3x3)toWorld));
    float towardsLight = max(0.0, dot(normal, -light.direction.xyz));
    color = saturate(color * Falling(light, normal, towardsLight) +
                     emissive.rgb);
    if (towardsLight > 0.0) {
      float3 halfway =
          normalize(normalize(viewer.xyz - world.xyz) - light.direction.xyz);
      float shine = pow(max(0.0, dot(normal, halfway)), specular.w);
      highlight = saturate(specular.rgb * light.color.rgb * shine);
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
#ifdef MIRROR
  output.normal =
      mul(input.normal + lit.y * input.position, (float3x3)toWorld);
#endif
#ifdef WIRES
  // Every triangle has three corners of its own.
  uint corner = number % 3;
  output.corner = float3(corner == 0, corner == 1, corner == 2);
#endif
  return output;
}
