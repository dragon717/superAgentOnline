// Intersect the sun ray at the receiving point with the actual curved sheet.
// Distances are in metres. Positive radius denotes the concave side. The
// horizontal and vertical extents are half arc length and half height.
[branch] if (PaneSun.w<=0.) return Under;
float3 direction=PaneSun.xyz;
float facing=saturate(dot(N,direction)*3.);
[branch] if (facing<=0.) return Under;
float3 receiver=Pos*.01;
float shade=0.;
float4 centers[4]={Pane0Center,Pane1Center,Pane2Center,Pane3Center};
float4 rights[4]={Pane0Right,Pane1Right,Pane2Right,Pane3Right};
float4 ups[4]={Pane0Up,Pane1Up,Pane2Up,Pane3Up};
[unroll] for(int j=0;j<4;j++){
    float4 C=centers[j], R=rights[j], U=ups[j];
    float3 delta=receiver-C.xyz;
    [branch] if (R.w>0. && dot(delta,delta)<36.) {
        float3 F=cross(R.xyz,U.xyz);
        float2 ray=float2(dot(direction,R.xyz),dot(direction,F));
        float2 from=float2(dot(delta,R.xyz),dot(delta,F)+C.w);
        float aa=dot(ray,ray), bb=dot(from,ray);
        float det=bb*bb-aa*(dot(from,from)-C.w*C.w);
        [branch] if(det>0. && aa>.00001) {
            float root=sqrt(det);
            float2 t=float2(-bb-root,-bb+root)/aa;
            [unroll] for(int side=0;side<2;side++){
                float travel=t[side];
                float2 p=from+ray*travel;
                if(travel>.002 && p.y>0.) {
                    float2 uv=float2(atan2(p.x,p.y)*C.w,dot(delta+direction*travel,U.xyz));
                    float bevel=min(.023,min(R.w,U.w));
                    float2 q=abs(uv)-float2(R.w,U.w)+bevel;
                    float edge=length(max(q,0.))+min(max(q.x,q.y),0.)-bevel;
                    float blur=.004+travel*PaneLight.w*.011;
                    float coverage=1.-smoothstep(-blur,blur,edge);
                    shade=max(shade,coverage*(1.-smoothstep(3.,5.8,travel)));
                }
            }
        }
    }
}
return Under*(1.-float3(.225,.201,.168)*shade*PaneSun.w*facing);
