[[vk::binding(0, 2)]] Texture2D<float> font : register(t0, space2);
[[vk::binding(0, 2)]] SamplerState fontSampler : register(s0, space2);
float4 main(float4 position : SV_Position, float4 color : TEXCOORD0, float2 uv : TEXCOORD1) : SV_Target0 {
    return float4(color.rgb,color.a*font.Sample(fontSampler,uv));
}
