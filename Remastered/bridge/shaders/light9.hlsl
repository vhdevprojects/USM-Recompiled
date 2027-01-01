// HDR only: where the city is seen, the finished picture and in alpha how much brighter than white it was before its colours were squeezed. What lies over it (smoke, contact shadow) takes light away.
sampler scene : register(s0); sampler city : register(s1); sampler depth : register(s2); sampler own : register(s3);
float4 main(float2 uv : TEXCOORD0) : COLOR
{
    clip(3e-7 - abs(tex2D(city, uv).r - tex2D(depth, uv).r)); float3 c = tex2D(scene, uv).rgb; float4 o = tex2D(own, uv); float3 gap = abs(c - o.rgb);
    return float4(c, o.a * saturate(1.3 - 14 * max(gap.r, max(gap.g, gap.b))));
}
