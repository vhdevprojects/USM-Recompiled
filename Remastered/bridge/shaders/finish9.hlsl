// The city of the renderer comes finished. After the picture passes of the mod its pixels are put back: where the depth of the whole scene is still the city's own,
// nothing of the game stands in front. A soft contact shadow under the hero lies on it.
sampler scene : register(s0); sampler city : register(s1); sampler depth : register(s2);
float4 hero : register(c0);              // place, strength of the shadow
float4x4 back : register(c1);            // clip space -> world, row vectors
float4 size : register(c5);               // one point
float own(float2 uv) { return abs(tex2Dlod(city, float4(uv, 0, 0)).r - tex2Dlod(depth, float4(uv, 0, 0)).r) < 3e-7 ? 1 : 0; }
float4 main(float2 uv : TEXCOORD0) : COLOR
{
    float a = tex2D(city, uv).r, b = tex2D(depth, uv).r; clip(3e-7 - abs(a - b));
    float4 c = tex2D(scene, uv), p = mul(float4(uv.x * 2 - 1, 1 - uv.y * 2, a, 1), back); float3 d = p.xyz / p.w - hero.xyz;
    float under = -d.y, r = 0.45 + 0.22 * under; float blob = exp(-dot(d.xz, d.xz) / (r * r)) * saturate(1 - under / 6) * saturate(under * 3 - 0.6);
    c.rgb *= 1 - hero.w * (a < 1 ? blob : 0);
    // at the edge of a figure the smoothed edge and the ink line of the mod stay partly: without this the edge is a staircase
    float n = 0; for (int y = -1; y < 2; ++y) for (int x = -1; x < 2; ++x) n += own(uv + float2(x, y) * size.xy); c.a = n / 9; return c;
}
