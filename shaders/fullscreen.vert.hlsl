struct Out { float4 position : SV_Position; float2 uv : TEXCOORD0; };
Out main(uint vertex : SV_VertexID) {
    Out o;
    o.uv = float2((vertex << 1) & 2, vertex & 2);
    o.position = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}
