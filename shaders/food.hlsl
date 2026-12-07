float foodAt(int2 cell) {
    cell=(cell+int2(64,40))%int2(64,40);
    ResourceCell c=resources[cell.x+cell.y*64];
    return habitat.x!=0 ? c.plants/8 : c.fuel/feeding.z;
}
float foodSample(float2 position) {
    position-=floor(position/world.xy)*world.xy;
    float2 grid=position/16-.5;
    int2 cell=int2(floor(grid)); float2 t=frac(grid);
    return lerp(lerp(foodAt(cell),foodAt(cell+int2(1,0)),t.x),
        lerp(foodAt(cell+int2(0,1)),foodAt(cell+int2(1,1)),t.x),t.y);
}
float3 sampleFood(float2 position) {
    float2 grid=position/world.xy*float2(64,40)-.5;
    int2 cell=int2(floor(grid));
    float2 t=frac(grid);
    float a=foodAt(cell),b=foodAt(cell+int2(1,0)),c=foodAt(cell+int2(0,1)),d=foodAt(cell+int2(1,1));
    float3 result=float3(lerp(lerp(a,b,t.x),lerp(c,d,t.x),t.y),lerp(b-a,d-c,t.y),lerp(c-a,d-b,t.x));
    if (habitat.x!=0) result.yz=float2(foodSample(position+float2(48,0))-foodSample(position-float2(48,0)),
        foodSample(position+float2(0,48))-foodSample(position-float2(0,48)));
    return result;
}
