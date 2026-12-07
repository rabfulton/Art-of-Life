#include "common.hlsl"
[[vk::binding(0, 2)]] Texture2D<float4> density : register(t0, space2);
[[vk::binding(0, 2)]] SamplerState linearSampler : register(s0, space2);
[[vk::binding(1, 2)]] StructuredBuffer<ResourceCell> resources : register(t1, space2);
[[vk::binding(0, 3)]] cbuffer Display : register(b0, space3) {
    float4 image; // width, height, view mode, dark background
    float4 camera; // centre XY, visible width/height
    float4 habitat; // vegetation model, backdrop visible, plant capacity, nutrient capacity
};
float total(float4 value) { return dot(value,float4(1,1,1,1)); }
float3 palette(float4 d) {
    return (d.x*float3(.20,.92,.72)+d.y*float3(.95,.60,.27)
          +d.z*float3(.42,.57,1)+d.w*float3(.91,.36,.57))/max(total(d),.0001);
}
float3 volume(float3 pigment,float t,float3 background,bool slide) {
    const float iso=.24;
    float2 gradient=float2(ddx(t),ddy(t));
    float aa=max(fwidth(t),.002);
    float coverage=smoothstep(iso-.5*aa,iso+.5*aa,t);
    float distance=(t-iso)/max(length(gradient),.0001);
    float rim=1-smoothstep(.6,1.8,distance);
    // Screen derivatives converted to world units keep lighting stable on zoom.
    float2 slope=gradient*image.xy/camera.zw/max(t,.3);
    float3 normal=normalize(float3(-slope*.7,1));
    float3 light=normalize(float3(-.4,-.55,.8));
    float lighting=.65+.35*saturate(dot(normal,light));
    float specular=pow(saturate(dot(normal,normalize(light+float3(0,0,1)))),22)*.10;
    float thickness=1-exp(-t*.75);
    if (slide) {
        float3 absorption=max(float3(.08,.08,.08),1-pigment*.85);
        float3 interior=background*exp(-absorption*(.04+.23*thickness)*lighting);
        float3 edge=background*exp(-absorption*(1.05+.25*lighting));
        return lerp(background,lerp(interior,edge,rim*.9),coverage);
    }
    float3 core=lerp(pigment,float3(1,.82,.54),.25);
    float3 interior=lerp(pigment*.65,core,thickness)*lighting+specular;
    float3 edge=lerp(pigment,float3(.80,.93,1),.18)*lighting+specular*.4;
    float3 material=lerp(interior,edge,rim);
    float opacity=lerp(.12+.28*thickness,.88,rim);
    return lerp(background,material,coverage*opacity);
}
float2 nutrientAt(int2 cell) {
    cell=(cell+int2(64,40))%int2(64,40);
    ResourceCell c=resources[cell.x+cell.y*64];
    return float2(habitat.x>.5 ? c.plants/habitat.z : c.fuel/habitat.w,c.detritus);
}
float2 nutrientField(float2 worldPos) {
    worldPos-=floor(worldPos/float2(1024,640))*float2(1024,640);
    float2 grid=worldPos/16-.5;
    int2 cell=int2(floor(grid)); float2 f=frac(grid);
    return lerp(lerp(nutrientAt(cell),nutrientAt(cell+int2(1,0)),f.x),
                lerp(nutrientAt(cell+int2(0,1)),nutrientAt(cell+int2(1,1)),f.x),f.y);
}
float3 plantBackground(float2 uv,float3 background,bool slide) {
    float2 worldPos=camera.xy+(uv-.5)*camera.zw;
    worldPos-=floor(worldPos/float2(1024,640))*float2(1024,640);
    float p=saturate(nutrientField(worldPos).x);
    // Stable visual granules sample the biomass field; their area scales with
    // edible concentration. They are not independent simulated plant particles.
    float2 grid=worldPos/4;
    int2 base=int2(floor(grid));
    int2 step=int2(frac(grid).x<.5 ? -1 : 1,frac(grid).y<.5 ? -1 : 1);
    float3 colour=0; float weight=0,transmission=1;
    // Full-cell jitter removes visible rows. A radius below half a sample cell
    // needs only these four candidates, including granules crossing cell seams.
    [unroll] for (int y=0;y<2;++y) [unroll] for (int x=0;x<2;++x) {
        int2 c=base+int2(x,y)*step,wrapped=(c+int2(256,160))%int2(256,160);
        uint h=hash(uint(wrapped.x+wrapped.y*256)+0x3c6ef372u),h2=hash(h);
        float2 centre=float2(c)+.02+.96*float2(h&65535,h>>16)/65535;
        float radius=(.22+.08*(h2&255)/255.0)*sqrt(p);
        float2 local=(grid-centre)/max(radius,1e-5);
        float r=length(local),aa=max(camera.z/image.x/(4*max(radius,1e-5)),.02);
        float cover=(1-smoothstep(1-aa*.5,1+aa*.5,r))*saturate(3.14159265/(aa*aa));
        float z=sqrt(max(0.0,1-r*r)),core=1-smoothstep(.55,.95,r);
        float alpha=cover*(.42+.14*core);
        float3 pigment=lerp(float3(.16,.24,.22),float3(.34,.42,.33),((h2>>8)&255)/255.0);
        float light=.55+.45*saturate(dot(float3(local.x,-local.y,z),normalize(float3(-.4,.55,.8))));
        float3 material=slide ? background*exp(-float3(.42,.30,.46)*(.35+.55*z)) : pigment*light;
        colour+=material*alpha; weight+=alpha; transmission*=1-alpha;
    }
    return lerp(background,colour/max(weight,1e-8),1-transmission);
}
float4 main(float4 position : SV_Position,float2 uv : TEXCOORD0) : SV_Target0 {
    float4 d=density.Sample(linearSampler,uv);
    float t=total(d);
    bool dark=image.w>.5;
    float3 bg=dark ? float3(0,0,0) : float3(.022,.037,.052);
    bool backdrop=habitat.x>.5 && habitat.y>.5;
    if (backdrop && image.z>.5 && (image.z<1.5 || (image.z>2.5 && image.z<4.5) || image.z>5.5)) bg=plantBackground(uv,bg,false);
    float3 color;
    if (image.z>5.5) {
        float3 roles=d.xyz/max(d.w,.0001);
        float3 pigment=roles.x*float3(.16,.94,.72)+roles.y*float3(1,.62,.20)+roles.z*float3(.59,.41,.98);
        color=volume(pigment,d.w,bg,false);
    } else if (image.z>4.5) {
        float2 worldPos=camera.xy+(uv-.5)*camera.zw;
        float2 nutrients=nutrientField(worldPos);
        float food=saturate(nutrients.x),debris=1-exp(-nutrients.y*.3);
        float3 field=float3(.008,.014,.025)+food*(habitat.x>.5 ? float3(.18,.26,.235) : float3(.12,.20,.24))+debris*float3(.24,.16,.12);
        color=volume(palette(d),t,field,false);
    } else if (image.z>3.5) {
        float energy=d.x/max(d.w,.0001);
        float3 low=float3(.78,.22,.43),middle=float3(1,.65,.23),high=float3(.20,.92,.74);
        float3 pigment=energy<.5 ? lerp(low,middle,energy*2) : lerp(middle,high,(energy-.5)*2);
        color=volume(pigment,d.w,bg,false);
    } else if (image.z>2.5) {
        float3 state=d.xyz/max(d.w,.0001);
        float3 pigment=(float3(.018,.028,.05)+state.x*float3(1,.64,.20)
            +state.z*float3(.18,.88,.72)+state.y*float3(.57,.40,.96))
            /max(.08+state.x+state.y+state.z,.0001);
        pigment*=.45+.55*saturate(max(state.x,max(state.y,state.z)));
        color=volume(pigment,d.w,bg,false);
    } else if (image.z>1.5) {
        float a=1-exp(-t*.75);
        color=lerp(bg,lerp(float3(.10,.30,.43),float3(1,.80,.43),a*a),a);
    } else if (image.z>.5) {
        float opacity=1-exp(-t*2.0);
        float core=pow(saturate(t*.7),3);
        color=lerp(bg,lerp(palette(d),float3(.88,.96,1),core*.28),opacity);
    } else {
        if (!dark) bg=float3(.96,.95,.925)*(1-.06*dot(uv-.5,uv-.5));
        if (backdrop) bg=plantBackground(uv,bg,!dark);
        float3 pigment=lerp(palette(d),float3(.65,.48,.90),.08);
        color=volume(pigment,t,bg,!dark);
    }
    return float4(saturate(color),1);
}
