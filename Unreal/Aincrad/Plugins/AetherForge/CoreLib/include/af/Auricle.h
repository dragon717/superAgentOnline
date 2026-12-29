#pragma once
#include "PortraitProfile.h"

namespace af {
// The auricle folds out of the scalp around the conchal bowl. Its cross
// section turns twice: skin behind the ear -> posterior helix -> rolled rim
// -> scapha -> antihelix -> concha. A single-valued bump cannot do this.
// Coordinates are millimetres in the ear's own anterior / superior plane.
struct Auricle {
    static bool enabled(const Part& p){return p.shape==Shape::Loft&&(p.profile.size()==6||p.profile.size()==8);}
    static float meridian(int j,int sides){
        float h=2.f*std::min(j,sides-j)/sides;
        float theta=h<.422f?lerp(-pi*.5f,-.301f,h/.422f):
            (h<.825f?lerp(-.301f,.565f,(h-.422f)/.403f):lerp(.565f,.5f*pi,(h-.825f)/.175f));
        return j>sides/2?pi-theta:theta;
    }
    static float width(float v){return 15.33f*(1+.112f*v-.107f*v*v);}
    static float offset(float v){return -1.85f-6.48f*v+1.35f*v*v;}
    static V3 section(float c,float s,float r){
        // c points towards the temple, s towards the crown. Each sample
        // (radial distance, relief, 0) is one nested ring of the cartilage.
        // The anterior rim dies into the temple. There is no lip around
        // the tragus or along the point where the lobule meets the cheek.
        const float free=smooth((.785f-c+.159f*s)/1.06f);
        const float curl=free*smooth((s+.807f)/.53f);
        const float recess=free*smooth((s+1.04f)/.52f);
        const float lift=17.09f-8.37f*s*s+1.4f*s;
        const float h=free*lift;
        const float lobe=smooth((-s-.46f)/.51f);
        const V3 profile[]={
            {0,0,0},{.076f,.012f,0},{.151f,.044f,0},{.224f,.085f,0},
            {.296f,.064f,0},{.373f,.249f,0},{.464f,.435f,0},{.535f,.549f,0},
            {.61f,.629f,0},{.691f,.694f-.126f*curl,0},{.736f,.814f-.251f*curl,0},
            {.79f,.93f-.359f*curl,0},{.836f-.101f*curl,.968f-.173f*curl,0},
            {.898f-.064f*curl,.987f,0},{.942f,.952f,0},{.991f,.835f,0},
            {1.f,.662f,0},{1.03f-.127f*free,.462f,0},{1.06f-.397f*free,.346f,0},
            {1.09f-.624f*free,.171f,0},{1.156f-.49f*free,-.024f*recess,0},
            {1.212f-.263f*free,-.019f*recess,0},{1.293f,0,0},
        };
        float t=std::min(r*25,22.f);int i=std::min(21,int(t));
        auto at=[&](int j){return profile[std::clamp(j,0,22)];};
        V3 sect=cubic(at(i-1),at(i),at(i+1),at(i+2),t-i,true);
        float v=sect.x*s;
        float a=width(v)*c*sect.x+offset(v);
        float z=25.68f*v;
        float n=sect.y*h*(1-.26f*lobe);
        float foldA=0,foldZ=0;
        // Fill the scapha only at the inferior end; widen the returning helix.
        n+=1.32f*free*PortraitProfile::bell((r-.493f)/.083f);
        n+=2.32f*lobe*free*PortraitProfile::bell((r-.34f)/.173f);
        // The lobe has a continuous soft pad rather than a second sharp rim.
        n+=5.87f*PortraitProfile::bump(a,z,5.84f,-18.09f,8.2f,6.5f)*smooth((.755f-r)/.217f);
        // The Y of the antihelix separates the triangular fossa from the
        // scapha. The intertragic notch stays open above the soft lobule.
        if(r<.52f){
            auto b=PortraitProfile::bump;
            float boundary=1-smooth((r-.331f)/.183f);
            float stalk=-9.16f+.039f*(z-1.29f)*(z-1.29f);
            float arm=b(a,z,stalk,1.51f,2.4f,11.23f);
            float superior=b(a+.164f*z,z,-7.71f,11.08f,2.21f,7.96f);
            float inferior=b(a,z-.384f*a,-4.47f,9.33f,6.64f,1.83f);
            float crus=b(a,z-.204f*a,1.59f,3.47f,6.94f,1.68f);
            float fossa=b(a,z,-5.23f,12.32f,3.26f,2.94f);
            float cymba=b(a,z-.388f*a,.17f,6.72f,4.81f,1.84f);
            float tragus=b(a+.142f*z,z,7.34f,-2.72f,2.62f,3.87f);
            float notch=b(a,z,6.21f,-8.23f,2.43f,2.22f);
            float antitragus=b(a,z+.421f*a,2.11f,-9.21f,3.89f,2.58f);
            float bowl=b(a,z,-2.03f,-2.08f,5.27f,5.06f);
            float canal=b(a,z,3.12f,-3.12f,3.6f,3.79f);
            n+=boundary*(4.52f*arm+4.1f*superior+4.8f*inferior+5.31f*crus+
                5.76f*tragus-3.06f*notch+3.95f*antitragus-3.66f*bowl-4.08f*canal-
                2.21f*fossa-1.62f*cymba);
            // Return the antihelical stem over the bowl and the tragus over
            // the entrance, leaving an actual notch between the lower folds.
            foldA=boundary*(1.09f*arm+.76f*inferior-1.19f*tragus-.59f*crus);
            foldZ=boundary*(.88f*antitragus-.83f*inferior-.63f*crus);
        }
        const float out=smooth((r-.797f)/.174f);
        const float base=1.54f*r;
        float q=lerp(sect.x,base,out);
        // Relax the forward attachment as one surface, without compressing
        // the cartilage into the finite-width skin at the skull.
        const float blend=smooth((c-.362f)/.596f)*smooth((r-.39f)/.48f);
        q=lerp(q,base,blend);
        return {offset(q*s)+width(q*s)*q*c+foldA,25.68f*q*s+foldZ,n*(1-out)};
    }
    // Relax only the new fold. Adjacent sampling intervals differ at the
    // oral/ocular section transitions. Recompute normals after the relaxation.
    static void relax(MeshBuffer& mesh,const Part& p,int rows){
        const int n=p.sides;
        const int steps=n>=300?5:2;
        struct Sample {int index;float weight;V3 next;};
        std::vector<Sample> patch;
        for(int i=n;i<(rows-1)*n;++i){
            V3 a=mesh.pos(i);
            if(std::abs(a.x)<3.7f||i%n==0||i%n==n-1)continue;
            const float r=(a.z-p.profile[4].axial)/p.profile[4].radius;
            const float u=(a.y-p.profile[5].axial)/p.profile[4].radius;
            float w=smooth((1.76f-r*r-u*u)/.54f);
            // Keep the concha and both crura sharp. Smooth the insertion and
            // the soft lobe over a broader neighbourhood than the cartilage.
            float attachment=smooth((std::abs(r)-.61f)/.39f)+smooth((-u-.359f)/.29f);
            float amount=lerp(.088f,.49f,sat(attachment));
            if(w>0)patch.push_back({i,w*amount,{}});
        }
        for(int j=0;j<steps;++j){
            for(auto& q:patch){
                int i=q.index;
                V3 avg=(mesh.pos(i-1)+mesh.pos(i+1)+mesh.pos(i-n)+mesh.pos(i+n))*.25f;
                q.next=lerp(mesh.pos(i),avg,q.weight);
            }
            for(auto& q:patch){
                mesh.x[q.index]=q.next.x;mesh.y[q.index]=q.next.y;mesh.z[q.index]=q.next.z;
            }
        }
    }
};
}
