#include "af/Render.h"
#include "af/Palette.h"
#include <charconv>
#include <cstdio>
#include <fstream>
#include <string>
namespace af {
bool writeBytes(const std::string& path,std::span<const uint8_t> bytes){
    std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    f.close();return bool(f);
}
namespace {
void be(std::vector<uint8_t>& out,uint32_t n){
    for(int k=24;k>=0;k-=8)out.push_back(uint8_t(n>>k));
}
void chunk(std::vector<uint8_t>& out,const char* type,std::span<const uint8_t> data){
    static const auto table=[]{
        std::array<uint32_t,256> t{};
        for(uint32_t i=0;i<256;++i){uint32_t v=i;for(int j=0;j<8;++j)v=(v>>1)^(0xedb88320u&uint32_t(-int(v&1)));t[i]=v;}return t;
    }();
    be(out,uint32_t(data.size()));size_t start=out.size();
    out.insert(out.end(),type,type+4);out.insert(out.end(),data.begin(),data.end());
    uint32_t c=~0u;for(size_t i=start;i<out.size();++i)c=table[(c^out[i])&255]^(c>>8);be(out,~c);
}
struct Text {
    std::ofstream f;std::string buf;
    explicit Text(const std::string& path):f(path,std::ios::binary){buf.reserve(1<<17);}
    void flush(){f.write(buf.data(),std::streamsize(buf.size()));buf.clear();}
    void add(float x){char s[64];auto r=std::to_chars(s,s+64,x,std::chars_format::general,8);buf.append(s,r.ptr);}
    void add(uint32_t x){char s[32];auto r=std::to_chars(s,s+32,x);buf.append(s,r.ptr);}
    void add(const char* s){buf+=s;}
    template<class... T>void line(T... a){(add(a),...);buf+='\n';if(buf.size()>65536)flush();}
    bool close(){flush();f.close();return bool(f);}
};
}
// PNG with an internal streaming zlib stored-block encoder. No library or platform dependencies.
std::vector<uint8_t> makePNG(const uint8_t* rgb,int w,int h,int channels){
    if(!rgb||w<1||w>16384||h<1||h>16384||(channels!=1&&channels!=3&&channels!=4&&channels!=2))return {};
    std::vector<uint8_t> png{137,80,78,71,13,10,26,10},header;
    size_t stride=size_t(w)*channels,raw=(stride+1)*h;
    png.reserve(raw+raw/3000+128);
    be(header,w);be(header,h);header.insert(header.end(),{uint8_t(channels==2?16:8),uint8_t(channels==4?6:channels==3?2:0),0,0,0});
    chunk(png,"IHDR",header);
    std::vector<uint8_t> block;block.reserve(65600);block.push_back(120);block.push_back(1);
    uint32_t a=1,b=0;size_t x=0,k=0;
    while(raw){
        const uint16_t len=uint16_t(std::min<size_t>(65535,raw));raw-=len;
        block.push_back(uint8_t(!raw));block.push_back(uint8_t(len));block.push_back(uint8_t(len>>8));
        block.push_back(uint8_t(~len));block.push_back(uint8_t(~len>>8));
        for(unsigned i=0;i<len;++i){
            uint8_t v=x?rgb[k++]:0;block.push_back(v);
            if(++x>stride)x=0;a+=v;b+=a;
            if((i&4095)==4095){a%=65521;b%=65521;}
        }
        a%=65521;b%=65521;
        if(!raw)be(block,(b<<16)|a);
        chunk(png,"IDAT",block);block.clear();
    }
    chunk(png,"IEND",{});return png;
}
bool writeOBJ(const std::string& path,const MeshBuffer& m){
    if(!allowed(m.owner)||!m.size())return false;
    Text f(path);auto base=path.substr(0,path.find_last_of('.'));
    auto mtl=base+".mtl";Text mat(mtl);
    f.line("# AetherForge. Units: centimeters. Z up, front -Y.");
    f.line("mtllib ",mtl.substr(mtl.find_last_of("/\\")+1).c_str());
    std::array<bool,256> used{};
    for(size_t i=0;i<m.size();++i){
        f.line("v ",m.x[i]," ",m.y[i]," ",m.z[i]);
        f.line("vn ",m.nx[i]," ",m.ny[i]," ",m.nz[i]);
        f.line("vt ",m.u[i]," ",1.f-m.v[i]);
        const auto id=m.material[i];
        if(!used[id]){
            V3 col=palette(id)*(1.f/255);
            mat.line("newmtl finish_",uint32_t(id));mat.line("Kd ",col.x," ",col.y," ",col.z);
            mat.line("Ks ",id==9?"0.8 0.62 0.24":"0.08 0.08 0.08");mat.line("Ns 48");used[id]=true;
        }
    }
    int last=-1;uint32_t vt=uint32_t(m.size());
    for(size_t i=0;i<m.faces();++i){
        auto t=m.faceUV(i);auto* face=m.indices.data()+3*i;int id=m.material[face[0]];
        if(id!=last){f.line("usemtl finish_",uint32_t(id));last=id;}
        uint32_t tex[3];
        for(int j=0;j<3;++j){
            auto q=face[j];tex[j]=q+1;
            if(t[j].u!=m.u[q]||t[j].v!=m.v[q]){
                f.line("vt ",t[j].u," ",1.f-t[j].v);tex[j]=++vt;
            }
        }
        f.add("f");
        for(int j=0;j<3;++j){uint32_t q=face[j]+1;f.add(" ");f.add(q);f.add("/");f.add(tex[j]);f.add("/");f.add(q);}
        f.line("");
    }
    return f.close()&&mat.close();
}
bool learnPPM(TextureRecipe& r,const std::string& file){
    std::ifstream stream(file,std::ios::binary);std::string magic;unsigned w=0,h=0,max=0;
    stream>>magic;
    auto value=[&](unsigned& n){stream>>std::ws;while(stream.peek()=='#'){std::string s;std::getline(stream,s);stream>>std::ws;}stream>>n;};
    value(w);value(h);value(max);
    if(!stream||magic!="P6"||w<2||h<2||w>16384||h>16384||max!=255)return false;
    int separator=stream.get();if(separator=='\r'&&stream.peek()=='\n')stream.get();
    if(separator!='\r'&&separator!='\n'&&separator!=' '&&separator!='\t')return false;
    std::vector<uint8_t> pixels(size_t(w)*h*3);
    stream.read(reinterpret_cast<char*>(pixels.data()),std::streamsize(pixels.size()));
    return bool(stream)&&r.learn(pixels,w,h);
}
static bool sphereAndTiles(const std::string& root,const Texture& m){
    const int w=1024,h=512;
    std::vector<uint8_t> rgb(w*h*3),repeat(768*768*3);
    auto decode=[](uint32_t col){return V3{float(col&255),float((col>>8)&255),float((col>>16)&255)}*(1/255.f);};
    auto shade=[&](float u,float v,V3 right,V3 down,V3 outward){
        size_t x=std::min(m.width-1,int((u-std::floor(u))*m.width));
        size_t y=std::min(m.rows-1,int((v-std::floor(v))*m.rows));
        size_t i=y*m.width+x;
        auto q=decode(m.normal[i])*2-V3{1,1,1},n=unit(right*q.x+down*q.y+outward*q.z);
        V3 light=unit({-.71f,-.51f,.54f}),halfway=unit(light+V3{0,0,1});
        float r=m.roughness[i]/255.f,ao=m.ao[i]/255.f,diffuse=sat(dot(light,n));
        float lobe=std::pow(sat(dot(n,halfway)),2/std::max(.01f,r*r*r*r)-2);
        return decode(m.albedo[i])*(.16f+diffuse*.91f)*ao+V3{1,.93f,.82f}*(lobe*.067f);
    };
    auto convert=[](V3 c,uint8_t* dest){for(int i=0;i<3;++i)dest[i]=uint8_t(255*std::pow(sat(c[i]),1.f/2.2f)+.5f);};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        V3 c{};
        for(int j=0;j<2;++j)for(int k=0;k<2;++k){
            float u=(x+.25f+.5f*k)/h,v=(y+.25f+.5f*j)/h;
            if(x>=h){c+=shade(u-1,v,{1,0,0},{0,1,0},{0,0,1});continue;}
            float a=(u-.5f)*2.25f,b=(v-.5f)*2.25f,d=a*a+b*b;
            if(d>1){c+=V3{.015f,.022f,.031f}*(1.42f-.83f*v);continue;}
            V3 n{a,b,std::sqrt(1-d)},t=unit(cross({0,1,0},n));
            c+=shade(std::atan2(n.x,n.z)/pi+.5f,std::asin(n.y)/pi+.5f,t,cross(n,t),n);
        }
        convert(c*.25f,rgb.data()+3*(y*w+x));
    }
    for(int y=0;y<768;++y)for(int x=0;x<768;++x){
        V3 c{};
        for(int j=0;j<2;++j)for(int k=0;k<2;++k)c+=shade((x+.25f+.5f*k)/384,(y+.25f+.5f*j)/384,{1,0,0},{0,1,0},{0,0,1});
        convert(c*.25f,repeat.data()+3*(y*768+x));
    }
    return writeBytes(root+"preview.png",makePNG(rgb.data(),w,h,3))&&writeBytes(root+"repeat.png",makePNG(repeat.data(),768,768,3));
}
bool writeTextures(const std::string& root,const Texture& m){
    int w=m.width,h=m.rows;
    if(!allowed(m.kind())||w<=0||h<=0)return false;
    auto save=[&](const char* name,const uint8_t* p,int channels){return writeBytes(root+name,makePNG(p,w,h,channels));};
    std::array<uint8_t,256> srgb{};
    for(int i=0;i<256;++i){float c=i/255.f;srgb[i]=uint8_t(.5f+255*(c<=.0031308f?12.92f*c:1.055f*std::pow(c,1/2.4f)-.055f));}
    std::vector<uint8_t> buffer(m.height.size()*3);
    for(size_t i=0;i<m.height.size();++i)for(int c=0;c<3;++c)buffer[3*i+c]=srgb[(m.albedo[i]>>(8*c))&255];
    if(!save("albedo.png",buffer.data(),3))return false;
    for(size_t i=0;i<m.height.size();++i)for(int c=0;c<3;++c)buffer[3*i+c]=uint8_t(m.normal[i]>>(8*c));
    if(!save("normal-dx.png",buffer.data(),3))return false;
    for(size_t i=0;i<m.height.size();++i){unsigned q=unsigned(sat(m.height[i])*65535+.5f);buffer[i*2]=uint8_t(q>>8);buffer[i*2+1]=uint8_t(q);}
    return sphereAndTiles(root,m)&&save("height.png",buffer.data(),2)&&save("roughness.png",m.roughness.data(),1)&&save("ao.png",m.ao.data(),1);
}
}
