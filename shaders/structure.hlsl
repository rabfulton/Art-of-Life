// Included after the simulation resources and uniforms are declared.
uint resolveCell(uint stableId) {
    if (stableId==0xffffffff) return 0xffffffff;
    uint mask=uint(structural.w),slot=hash(stableId)&mask;
    for (uint probe=0;probe<=mask;++probe) {
        uint2 record=idMap[slot];
        if (record.x==stableId) return record.y;
        if (record.x==0xffffffff) return 0xffffffff;
        slot=(slot+1)&mask;
    }
    return 0xffffffff;
}
struct StructuralEdge { uint index; float2 u; float length; float angle; };
StructuralEdge structuralEdge(Particle p,uint slot) {
    StructuralEdge edge=(StructuralEdge)0; edge.index=0xffffffff;
    uint index=resolveCell(p.bonds[slot]);
    if (index==0xffffffff) return edge;
    Particle q=particles[index]; bool reciprocal=false;
    for (uint i=0;i<8;++i) reciprocal=reciprocal || q.bonds[i]==p.tags.y;
    if (!reciprocal) return edge;
    float2 d=periodicDelta(q.motion.xy-p.motion.xy,world.xy); float distance=length(d);
    if (distance<1e-4 || distance>p.bondLengths[slot]*structural.z) return edge;
    edge.index=index; edge.u=d/distance; edge.length=distance; edge.angle=atan2(d.y,d.x);
    return edge;
}
void applyStructure(inout Particle p,inout float2 force) {
    StructuralEdge edges[8]; float2 frame=0; float strain=0; uint degree=0;
    for (uint i=0;i<8;++i) {
        StructuralEdge e=structuralEdge(p,i); edges[i]=e;
        if (e.index==0xffffffff) continue;
        Particle q=particles[e.index];
        float target=p.bondLengths[i]*(1-behavior.x*.5*(p.tension+q.tension));
        force+=structural.x*(e.length-target)*e.u;
        strain+=abs(e.length/p.bondLengths[i]-1); ++degree;
        frame+=float2(cos(e.angle-p.bondAngles[i]),sin(e.angle-p.bondAngles[i]));
    }
    for (uint a=0;a<8;++a) if (edges[a].index!=0xffffffff) {
        StructuralEdge u=edges[a];
        for (uint b=a+1;b<8;++b) if (edges[b].index!=0xffffffff) {
            StructuralEdge v=edges[b];
            float f=structural.y*wrapAngle(v.angle-u.angle-(p.bondAngles[b]-p.bondAngles[a]));
            force+=f*(float2(-v.u.y,v.u.x)/v.length-float2(-u.u.y,u.u.x)/u.length);
        }
        Particle q=particles[u.index]; uint back=0;
        for (uint j=0;j<8;++j) if (q.bonds[j]==p.tags.y) { back=j; break; }
        for (uint k=0;k<8;++k) if (k!=back) {
            StructuralEdge v=structuralEdge(q,k);
            if (v.index==0xffffffff) continue;
            float f=structural.y*wrapAngle((u.angle+3.14159265359)-v.angle-(q.bondAngles[back]-q.bondAngles[k]));
            force+=f*float2(-u.u.y,u.u.x)/u.length;
        }
    }
    for (uint c=0;c<8;++c) if (edges[c].index==0xffffffff) {
        p.bonds[c]=0xffffffff; p.bondLengths[c]=p.bondAngles[c]=0;
    }
    p.structureState.x=degree ? atan2(frame.y,frame.x) : p.structureState.x;
    p.structureState.y=degree ? strain/degree : 0; p.structureState.z=degree;
}
