struct In {
    float4 position : SV_Position;
    float2 local : TEXCOORD0;
    nointerpolation float4 material : TEXCOORD1;
    nointerpolation float mode : TEXCOORD2;
};
float4 main(In input) : SV_Target0 {
    float r2 = dot(input.local, input.local);
    if (input.mode>.5 && input.mode<1.5) {
        // Compact, antialiased microbeads instead of Gaussian point halos.
        float r=sqrt(max(r2,1e-8));
        float aa=max(fwidth(r),.02);
        float coverage=1-smoothstep(1-aa,1,r);
        float z=sqrt(max(0.0,1-r2));
        float lighting=.45+.55*saturate(dot(float3(input.local.x,-input.local.y,z),normalize(float3(-.4,.55,.8))));
        float weight=coverage*(.3+.7*z)*lighting;
        return input.material*weight;
    }
    if (r2 > 1) discard;
    float weight = exp(-4.5 * r2) * (1.0 - smoothstep(0.75, 1.0, r2));
    return input.material*weight;
}
