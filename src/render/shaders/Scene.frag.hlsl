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

#ifdef SHADOWED
// How far from the light its nearest mesh is, seen from its side: up to three
// square pictures side by side, each of a larger part of the course.
#ifdef MIRROR
Texture2D<float> depths : register(t2, space2);
SamplerComparisonState depthsSampler : register(s2, space2);
#else
Texture2D<float> depths : register(t1, space2);
SamplerComparisonState depthsSampler : register(s1, space2);
#endif
#endif

cbuffer Look : register(b0, space3) {
  // The fourth number: 1 if it rushes past the viewer, -1 if it is light that
  // is added to what does, or else 0.
  float4 fogColor;
  // x: where the fog starts, y: where it hides everything, z: 1 for fog that
  // counts how far ahead something is, 2 for how far away, w: 1 if each
  // triangle has one color.
  float4 fogAndShading;
  // The small light, where it reaches the mesh: its place, from the viewer,
  // and one over its reach's square, which is 0 for none; then its color, and
  // as the fourth number how much shadows darken the mesh.
  float4 lightPlace;
  float4 lightColor;
#if defined(MIRROR) || defined(SHADOWED)
  // How much is mirrored, x: from straight before, y: from along the surface.
  float4 mirror;
  // The way to the light that shines one way, and how small its spot is; then
  // the spot's color.
  float4 towardsLight;
  float4 shine;
#endif
#ifdef SHADOWED
  // Where shadows can fall on the mesh, from the viewer along the axes of the
  // light that throws them: from xy to zw, and x along the last axis, up to
  // farthest.
  float4 within;
  float4 farthest;
#endif
};

#ifdef SHADOWED
cbuffer Shadows : register(b1, space3) {
  // The light's own axes: it shines along the last. Fourth numbers: how many
  // pictures there are, the pixels along a side of one, and how far they see
  // before and behind the viewer.
  float4 lightRight;
  float4 lightUp;
  float4 lightAhead;
  // What is left of a color in a shadow.
  float4 left;
  // Of each picture x and y: where its middle is, from the viewer along the
  // light's axes, z: how wide one of its pixels is.
  float4 parts[3];
};

// How much light gets to a place in one of the pictures, from 0 to 1, as four
// pixels around it say. off: how far from the place that is meant, in pixels;
// depth and slope: how far from the light that one is, and how much farther a
// pixel to its right and up.
float Light(int part, float2 pixel, float2 off, float depth, float2 slope) {
  float size = lightUp.w;
  float2 read = pixel + off;
  float there = depth + slope.x * off.x - slope.y * off.y;
  return depths.SampleCmpLevelZero(
      depthsSampler,
      float2((read.x + part * size) / (lightRight.w * size), read.y / size),
      0.5 + 0.5 * there / lightAhead.w);
}

// How much of the light is gone at a place, from the viewer, of a surface
// that looks this way.
float Shadow(float3 place, float3 normal) {
  // Most of a road lies far from every machine's shadow.
  float2 across = float2(dot(place, lightRight.xyz), dot(place, lightUp.xyz));
  if (any(across < within.xy) || any(across > within.zw) ||
      dot(place, lightAhead.xyz) > farthest.x) {
    return 0.0;
  }
  float3 turned = float3(dot(normal, lightRight.xyz), dot(normal, lightUp.xyz),
                         dot(normal, lightAhead.xyz));
  // How much farther from the light the surface is, one unit to its right and
  // up. Without it a slope would darken itself.
  float2 slope = -turned.xy / min(turned.z, -0.1);
  float count = lightRight.w;
  float size = lightUp.w;
  int part = 0;
  float edge = 0.0;
  float2 pixel = float2(0.0, 0.0);
  float depth = 0.0;
  for (; part < int(count); ++part) {
    float3 from = place + normal * (0.5 * parts[part].z + 0.2);
    float2 away = float2(dot(from, lightRight.xyz), dot(from, lightUp.xyz)) -
                  parts[part].xy;
    pixel = 0.5 * size + float2(away.x, -away.y) / parts[part].z;
    edge = min(min(pixel.x, pixel.y), size - max(pixel.x, pixel.y));
    depth = dot(from, lightAhead.xyz);
    // The pixels around it are read too.
    if (edge > 4.0) {
      break;
    }
  }
  if (part >= int(count)) {
    return 0.0;
  }
  float unit = parts[part].z;
  slope *= unit;
  depth -= 0.3 + 0.5 * unit + 0.75 * (abs(slope.x) + abs(slope.y));
  // They fade out where the last picture ends.
  float last = part == int(count) - 1 ? saturate(edge / (0.12 * size)) : 1.0;
  // A quick look around first: most places lie in the light or in the shadow
  // altogether.
  float quick = Light(part, pixel, float2(0.0, 0.0), depth, slope);
  for (int i = 0; i < 4; ++i) {
    float2 off = float2(i % 2 == 0 ? -1.75 : 1.75, i < 2 ? -1.75 : 1.75);
    quick += Light(part, pixel, off, depth, slope);
  }
  if (quick < 0.001) {
    return last;
  }
  if (quick > 4.999) {
    return 0.0;
  }
  // A tent five pixels wide, in nine reads that blend four pixels each: Ignacio
  // Castaño's filter for The Witness, with his weights ("Shadow Mapping Summary,
  // Part 1", 2013).
  float2 corner = floor(pixel + 0.5);
  float2 in4 = pixel + 0.5 - corner;
  float3 weightX = float3(4.0 - 3.0 * in4.x, 7.0, 1.0 + 3.0 * in4.x);
  float3 weightY = float3(4.0 - 3.0 * in4.y, 7.0, 1.0 + 3.0 * in4.y);
  float3 atX = float3((3.0 - 2.0 * in4.x) / weightX.x - 2.0,
                      (3.0 + in4.x) / 7.0, in4.x / weightX.z + 2.0);
  float3 atY = float3((3.0 - 2.0 * in4.y) / weightY.x - 2.0,
                      (3.0 + in4.y) / 7.0, in4.y / weightY.z + 2.0);
  float light = 0.0;
  for (int y = 0; y < 3; ++y) {
    for (int x = 0; x < 3; ++x) {
      float2 off = corner - 0.5 + float2(atX[x], atY[y]) - pixel;
      light += weightX[x] * weightY[y] * Light(part, pixel, off, depth, slope);
    }
  }
  return (1.0 - light / 144.0) * last;
}
#endif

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
#ifdef SHADOWED
  // The side of the surface that shows. One that is turned away from the light
  // has none to lose.
  float3 side = normalize(cross(ddx(input.away), ddy(input.away)));
  side = dot(side, input.away) > 0.0 ? -side : side;
  float dark = saturate(-4.0 * dot(side, lightAhead.xyz)) * lightColor.w;
  if (dark > 0.0) {
    dark *= Shadow(input.away, side);
  }
  lighter -= dark * (1.0 - left.rgb);
#endif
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
#ifdef SHADOWED
  highlight *= 1.0 - dark;
#endif
  color = saturate(color + highlight);
  if (fogAndShading.z > 0.5) {
    float distance =
        fogAndShading.z > 1.5 ? length(input.away) : input.smoothColor.w;
    float hidden = saturate((distance - fogAndShading.x) /
                            (fogAndShading.y - fogAndShading.x));
    color = lerp(color, fogColor.rgb, hidden);
  }
  // How near it is, for the smear of what rushes past (Rush.frag.hlsl).
  // Light that is added stays sharp, unless it is very weak.
  float still = fogColor.a < 0.0
                    ? saturate(2.5 * max(color.r, max(color.g, color.b)))
                    : 1.0 - fogColor.a * saturate(40.0 / input.smoothColor.w);
  return float4(color, still);
}
