struct In { float2 position : TEXCOORD0; float2 uv : TEXCOORD1; float4 color : TEXCOORD2; };
struct Out { float4 position : SV_Position; float4 color : TEXCOORD0; float2 uv : TEXCOORD1; };
Out main(In input) {
    Out o;
    o.position = float4(input.position, 0, 1);
    o.color = input.color;
    o.uv = input.uv;
    return o;
}
