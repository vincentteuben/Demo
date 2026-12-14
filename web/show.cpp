// Demo-local demoscene compositor. All pixels are computed in C++.
// KEHMRA renders the original animated vector artwork into a RGB565 texture.
// The final composite is presented by RAITH's existing Framebuffer.
#include "show.h"
#include "spectacle.h"
#include "rasta.h"
#include "kehmra.h"
#include <cstdio>
#include "system_font.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#ifdef SPECTACLE_TAB5
#include <esp_heap_caps.h>
#include <cstdlib>
#endif

namespace Show {
namespace {
constexpr float PI=3.14159265358979323846f,TAU=2*PI;
// Scene geometry stays in the original 720p logical coordinate system.
constexpr int LW=1280,LH=720;
constexpr int PW=Show::W,PH=Show::H;
constexpr int BW=(PW+1)/2,BH=(PH+1)/2,N=2048;
struct Polar {float r,a,x,y;};
#ifdef SPECTACLE_TAB5
uint16_t* artwork=nullptr;
Polar* polar=nullptr;
uint16_t* rampage_base=nullptr;
bool rampage_ready=false;
#else
alignas(16) uint16_t artwork[texture_w*texture_h];
#ifndef SPECTACLE_CARDPUTER
Polar polar[BW*BH];
#endif
#endif
inline Polar polar_at(int x,int y){
    float X=(2*x*float(LW)/PW-LW*.5f)/360.f;
    float Y=(2*y*float(LH)/PH-LH*.5f)/360.f;
    return {std::sqrt(X*X+Y*Y),std::atan2(Y,X),X,Y};
}
float sine[N];
bool prepared=false;
float clamp01(float x){return std::clamp(x,0.f,1.f);}
float smooth(float x){x=clamp01(x);return x*x*(3-2*x);}
float wave(float x){return sine[static_cast<unsigned>(static_cast<int>(x*(N/TAU)))&(N-1)];}
bool prepare(){
    if(prepared)return true;
#ifdef SPECTACLE_TAB5
    constexpr auto caps=MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    artwork=static_cast<uint16_t*>(heap_caps_aligned_alloc(16,size_t(texture_w)*texture_h*sizeof(uint16_t),caps));
    polar=static_cast<Polar*>(heap_caps_aligned_alloc(16,size_t(BW)*BH*sizeof(Polar),caps));
    rampage_base=static_cast<uint16_t*>(heap_caps_aligned_alloc(16,size_t(PW)*PH*sizeof(uint16_t),caps));
    if(!artwork||!polar||!rampage_base){release();return false;}
#endif
    for(int i=0;i<N;++i)sine[i]=std::sin(TAU*i/N);
#ifndef SPECTACLE_CARDPUTER
    for(int y=0;y<BH;++y)for(int x=0;x<BW;++x)polar[y*BW+x]=polar_at(x,y);
#endif
    prepared=true;
    return true;
}
uint16_t rgb(int r,int g,int b){
    return uint16_t((std::clamp(r,0,255)>>3)<<11|(std::clamp(g,0,255)>>2)<<5|(std::clamp(b,0,255)>>3));
}
uint16_t blend(uint16_t a,uint16_t b,int k){
    k=std::clamp(k,0,256);
    int q=256-k;
    return uint16_t((((a>>11)*q+(b>>11)*k+128)>>8)<<11 |
                    (((((a>>5)&63)*q+((b>>5)&63)*k+128)>>8)<<5) |
                    (((a&31)*q+(b&31)*k+128)>>8));
}
uint16_t scaleColor(uint16_t a,int k){return blend(0,a,k);}
uint16_t rainbow(float a,float value=1.f){
    return rgb(int((127.5f+127.5f*wave(a))*value),
               int((127.5f+127.5f*wave(a+2.0944f))*value),
               int((127.5f+127.5f*wave(a+4.1888f))*value));
}
uint32_t rand32(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
float rnd(uint32_t x){return float(rand32(x)&0xffffffu)/16777216.f;}
struct Ink {
    uint16_t* p;
    void native_pixel(int x,int y,uint16_t c,int a=256){
        if(unsigned(x)>=PW||unsigned(y)>=PH)return;
        auto& dst=p[y*PW+x];dst=a==256?c:blend(dst,c,a);
    }
    void pixel(int x,int y,uint16_t c,int a=256){
        if(unsigned(x)>=LW||unsigned(y)>=LH)return;
        native_pixel(x*PW/LW,y*PH/LH,c,a);
    }
    void line(float ax,float ay,float bx,float by,uint16_t c,int a=256){
        int x=int(ax*PW/LW),y=int(ay*PH/LH),X=int(bx*PW/LW),Y=int(by*PH/LH);
        int dx=std::abs(X-x),sx=x<X?1:-1,dy=-std::abs(Y-y),sy=y<Y?1:-1,err=dx+dy;
        for(;;){native_pixel(x,y,c,a);if(x==X&&y==Y)break;int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}
    }
    void ring(float cx,float cy,float rx,float ry,float spin,uint16_t color,int alpha,int n=64){
        float x=cx+rx*wave(spin+PI/2),y=cy+ry*wave(spin);
        for(int i=1;i<=n;++i){float q=spin+TAU*i/n,X=cx+rx*wave(q+PI/2),Y=cy+ry*wave(q);line(x,y,X,Y,color,alpha);x=X;y=Y;}
    }
};
void background(Ink d,int chapter,float t){
    // Dark, chromatically distinct 720p backdrops; evaluate the field once per
    // 2x2 pixels, leaving the original KEHMRA artwork at full resolution.
    constexpr int bases[6][3]={{7,4,19},{15,5,28},{3,8,24},{5,14,24},{15,4,24},{18,6,18}};
    for(int y=0;y<BH;++y){
        auto* row=d.p+2*y*PW;
        for(int x=0;x<BW;++x){
#ifdef SPECTACLE_CARDPUTER
            // Compute at half resolution on demand; no 127 KiB polar table.
            auto v=polar_at(x,y);
#else
            auto v=polar[y*BW+x];
#endif
            float r=v.r,a=v.a;
            float k=0,h=0;
            switch(chapter){
            case 0:k=.5f+.5f*wave(r*19-t*1.1f+wave(a*5+t*.3f));h=a+t*.22f;break;
            case 1:k=.5f+.5f*wave(a*8+t*.8f+r*8);h=2*a+r+t*.45f;break;
            case 2:k=.5f+.5f*wave(9.f/(r+.22f)+t*3.f+a*3.f);h=a*2+r*2-t*.5f;break;
            case 3:k=.5f+.5f*wave(v.x*12+t*.9f)*wave(v.y*14-t*.6f);h=v.x+v.y+t*.2f;break;
            case 4:k=.5f+.5f*wave(a*12+r*14-t*1.1f);h=a*3-r+t*.55f;break;
            default:k=.5f+.5f*wave(r*24-t*1.8f+wave(a*9));h=r*4-a*2+t*.8f;break;
            }
            float power=(.12f+.88f*k*k)*std::max(.08f,1.f-r*.33f);
            int level=int(36*power);
            int R=bases[chapter][0]+int(level*(.5f+.5f*wave(h)));
            int G=bases[chapter][1]+int(level*(.5f+.5f*wave(h+2.0944f)));
            int B=bases[chapter][2]+int(level*(.5f+.5f*wave(h+4.1888f)));
            uint16_t c=rgb(R,G,B);
            row[2*x]=c;
            if(2*x+1<PW)row[2*x+1]=c;
            if(2*y+1<PH){
                row[PW+2*x]=c;
                if(2*x+1<PW)row[PW+2*x+1]=c;
            }
        }
    }
}
void stars(Ink d,float t,int chapter){
    for(unsigned i=0;i<190;++i){
        float a=rnd(i*5+12)*TAU,offset=rnd(i*5+13),vel=.025f+rnd(i*5+14)*.052f;
        float z=offset+t*vel*(chapter==2?4.f:1.f);z-=std::floor(z);
        float r=35+z*z*780;
        float X=640+wave(a+PI/2)*r*1.45f,Y=360+wave(a)*r;
        int intensity=int(35+185*z*z);
        auto color=rainbow(a+t*.28f,.8f);
        if(chapter==2){
            float tail=8+z*z*78;
            d.line(X-wave(a+PI/2)*tail*1.45f,Y-wave(a)*tail,X,Y,color,intensity);
        }else{
            int x=int(X),y=int(Y);d.pixel(x,y,color,intensity);
            if(i%7==0){d.pixel(x-1,y,color,intensity/2);d.pixel(x+1,y,color,intensity/2);d.pixel(x,y-1,color,intensity/2);d.pixel(x,y+1,color,intensity/2);}
        }
    }
}
constexpr int TEX=720,LEFT=(LW-TEX)/2;
uint16_t sample(int x,int y){
    return artwork[(y*texture_h/LH)*texture_w+(x+LEFT)*texture_w/LW];
}
void sprite(Ink d,uint16_t key,float cx,float cy,float size,float angle,int alpha=256,bool mirror=false,float stretch=1.f){
    float ca=std::cos(angle),sa=std::sin(angle),sx=size*stretch/TEX,sy=size/TEX;
    if(sx<.02f||sy<.02f)return;
    float halfX=(std::abs(ca*sx)+std::abs(sa*sy))*TEX*.5f;
    float halfY=(std::abs(sa*sx)+std::abs(ca*sy))*TEX*.5f;
    constexpr float dx=float(LW)/PW,dy=float(LH)/PH;
    int x0=std::max(0,int((cx-halfX)/dx)),x1=std::min(PW-1,int((cx+halfX)/dx)+1);
    int y0=std::max(0,int((cy-halfY)/dy)),y1=std::min(PH-1,int((cy+halfY)/dy)+1);
    float du=ca/sx*dx,dv=-sa/sy*dx;
    for(int y=y0;y<=y1;++y){
        float X=(x0+.5f)*dx,Y=(y+.5f)*dy;
        float u=((X-cx)*ca+(Y-cy)*sa)/sx+TEX*.5f;
        float v=(-(X-cx)*sa+(Y-cy)*ca)/sy+TEX*.5f;
        for(int x=x0;x<=x1;++x,u+=du,v+=dv){
            if(u<0||u>=TEX||v<0||v>=TEX)continue;
            int ix=int(u);if(mirror)ix=TEX-1-ix;
            uint16_t c=sample(ix,int(v));
            if(c!=key)d.native_pixel(x,y,c,alpha);
        }
    }
}
struct Vertex {float x,y,z;};
struct Projected {float x,y,iz,u,v;};
float edge(const Projected& a,const Projected& b,float x,float y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);}
void triangle(Ink d,Projected a,Projected b,Projected c,uint16_t key,int shade,uint16_t rim){
    float area=edge(a,b,c.x,c.y);if(std::abs(area)<.01f)return;
    constexpr float dx=float(LW)/PW,dy=float(LH)/PH;
    int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x})/dx)));
    int x1=std::min(PW-1,int(std::ceil(std::max({a.x,b.x,c.x})/dx)));
    int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y})/dy)));
    int y1=std::min(PH-1,int(std::ceil(std::max({a.y,b.y,c.y})/dy)));
    const float inv=1/area;
    float da=(b.y-c.y)*inv*dx,db=(c.y-a.y)*inv*dx;
    for(int y=y0;y<=y1;++y){
        float X=(x0+.5f)*dx,Y=(y+.5f)*dy;
        float A=edge(b,c,X,Y)*inv,B=edge(c,a,X,Y)*inv;
        for(int x=x0;x<=x1;++x,A+=da,B+=db){
            float C=1-A-B;if(A<-.00001f||B<-.00001f||C<-.00001f)continue;
            float z=A*a.iz+B*b.iz+C*c.iz;
            int u=std::clamp(int((A*a.u*a.iz+B*b.u*b.iz+C*c.u*c.iz)/z),0,TEX-1);
            int v=std::clamp(int((A*a.v*a.iz+B*b.v*b.iz+C*c.v*c.iz)/z),0,TEX-1);
            uint16_t col=sample(u,v);
            if(u<8||v<8||u>=TEX-8||v>=TEX-8)col=rim;
            else if(col==key)col=rgb(15,18,42);
            d.native_pixel(x,y,scaleColor(col,shade));
        }
    }
}
void cube(Ink d,uint16_t key,float t){
    const Vertex corners[8]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    constexpr int faces[6][4]={{0,1,2,3},{5,4,7,6},{1,5,6,2},{4,0,3,7},{4,5,1,0},{3,2,6,7}};
    Vertex v[8];Projected p[8];
    float ay=t*.57f,ax=.48f+.35f*wave(t*.4f),az=.18f*wave(t*.55f);
    float cy=std::cos(ay),sy=std::sin(ay),cx=std::cos(ax),sx=std::sin(ax),cz=std::cos(az),sz=std::sin(az);
    float camera=4.2f+.25f*wave(t*.7f),f=775.f;
    for(int i=0;i<8;++i){
        auto q=corners[i];float x=q.x*cy+q.z*sy,z=-q.x*sy+q.z*cy;
        float y=q.y*cx-z*sx;z=q.y*sx+z*cx;
        v[i]={x*cz-y*sz,x*sz+y*cz,z};
        float iz=1/(camera+z);
        p[i]={640+v[i].x*f*iz,352+v[i].y*f*iz,iz,0,0};
    }
    for(int face=0;face<6;++face){
        float nz=0;for(int k:faces[face])nz+=v[k].z*.25f;
        // Convex cube: only outward faces facing the camera are visible.
        if(-camera*nz<=1.f)continue;
        Projected q[4];for(int j=0;j<4;++j)q[j]=p[faces[face][j]];
        q[0].u=q[3].u=0;q[1].u=q[2].u=TEX-1;
        q[0].v=q[1].v=0;q[2].v=q[3].v=TEX-1;
        int shade=int(145+111*std::clamp(-nz,0.f,1.f));
        auto rim=rainbow(t*.3f+face*1.2f);
        triangle(d,q[0],q[1],q[2],key,shade,rim);
        triangle(d,q[0],q[2],q[3],key,shade,rim);
        for(int j=0;j<4;++j)d.line(q[j].x,q[j].y,q[(j+1)%4].x,q[(j+1)%4].y,rim,230);
    }
}
class TextDisplay final:public Display{
    uint16_t* p;
    int width,height;
public:
    explicit TextDisplay(uint16_t* output,bool native=false)
        :Display(native?PW:LW,native?PH:LH,PixelFormat::RGBA8888),p(output),
         width(native?PW:LW),height(native?PH:LH){}
    void set_pixel(int x,int y,uint32_t c)override{
        if(unsigned(x)>=unsigned(width)||unsigned(y)>=unsigned(height))return;
        p[(y*PH/height)*PW+x*PW/width]=uint16_t(((c>>16)&0xf800)|((c>>13)&0x7e0)|((c>>11)&31));
    }
    uint32_t get_pixel(int x,int y)const override{
        if(unsigned(x)>=unsigned(width)||unsigned(y)>=unsigned(height))return 0;
        unsigned c=p[(y*PH/height)*PW+x*PW/width],r=c>>11,g=(c>>5)&63,b=c&31;
        return ((r<<3|r>>2)<<24)|((g<<2|g>>4)<<16)|((b<<3|b>>2)<<8)|255;
    }
    void fill_span(int x,int y,int n,uint32_t c)override{
        if(unsigned(y)>=unsigned(height)||n<=0)return;
        int a=std::max(0,x),b=std::min(width,x+n);if(b<=a)return;
        uint16_t v=uint16_t(((c>>16)&0xf800)|((c>>13)&0x7e0)|((c>>11)&31));
        auto* row=p+(y*PH/height)*PW;
        std::fill(row+a*PW/width,row+(b-1)*PW/width+1,v);
    }
    void clear(uint32_t c)override{uint16_t v=uint16_t(((c>>16)&0xf800)|((c>>13)&0x7e0)|((c>>11)&31));std::fill(p,p+PW*PH,v);}
    const void* pixels()const override{return nullptr;}
};

void label(Rasta& r,int x,int y,const char* s,uint32_t color,int scale=2){r.text(x,y,s,color,font_system,scale);}
void centered(Rasta& r,int y,const char* s,uint32_t c,int scale){label(r,(LW-r.text_width(s,font_system,scale))/2,y,s,c,scale);}
void vectorLabel(Kehmra& k,float x,float y,const char* s,float size,uint32_t c){k.text(x,y,s,size,c);}
uint32_t rgba565(uint16_t c){unsigned r=c>>11,g=(c>>5)&63,b=c&31;return ((r<<3|r>>2)<<24)|((g<<2|g>>4)<<16)|((b<<3|b>>2)<<8)|255u;}
void rampage(Ink d,float t){
    TextDisplay target(d.p);Rasta r(target);Kehmra k(target);
#ifdef SPECTACLE_TAB5
    if(rampage_ready){
        std::copy_n(rampage_base,size_t(PW)*PH,d.p);
    }else{
#endif
    r.clear(0x160b36ff);
    // A genuine KEHMRA rounded CRT bezel, framing a RASTA-only raster show.
    k.begin_path();k.move_to(114,72);k.line_to(1166,72);
    k.cubic_to(1220,72,1234,104,1234,152);k.line_to(1234,568);
    k.cubic_to(1234,620,1204,648,1150,648);k.line_to(130,648);
    k.cubic_to(76,648,46,620,46,568);k.line_to(46,152);
    k.cubic_to(46,104,60,72,114,72);k.close_path();
    k.draw_path(KehmraPaint{0x383260ff,0xd4c0ffff,3});
    r.fill_rect(80,107,1120,505,0x080c22ff);
#ifdef SPECTACLE_TAB5
        std::copy_n(d.p,size_t(PW)*PH,rampage_base);
        rampage_ready=true;
    }
#endif
    for(int i=0;i<14;++i){
        int y=164+i*25+int(16*wave(t*2+i*.45f));
        uint32_t c=rgba565(rainbow(i*.43f+t*1.6f,.85f));
        r.fill_rect(82,y,1116,15,c);r.line(82,y,1197,y,0xffffffff);
    }
    for(int i=0;i<85;++i){
        int x=90+int(std::fmod(rnd(i+701)*1100+t*(35+i%7*9),1100.f));
        int y=115+int(rnd(i+1001)*480);
        r.fill_circle(x,y,1+i%3,0xe1eaffff);
    }
    r.fill_rect(110,208,1060,125,0x080c22ff);
    centered(r,229,"R A S T A",0x34ffffff,12);
    r.fill_rect(110,344,1060,98,0x080c22ff);
    const char* text="RASTER  /  LINES  /  CIRCLES  /  TRIANGLES  /  BITMAP FONTS  /  ";
    int len=0;while(text[len])++len;
    for(int i=0;i<23;++i){
        int j=int(t*5)+i;char ch[2]={text[j%len],0};
        int x=126+i*45-int(std::fmod(t*225,45.f));
        if(x<112||x>1135)continue;
        label(r,x,365+int(23*wave(i*.55f+t*3)),ch,rgba565(rainbow(i*.36f+t*1.4f)),5);
    }
    for(int i=0;i<13;++i){
        int x=145+i*82,y=500+int(29*wave(t*2+i*.55f));
        auto col=rgba565(rainbow(i*.55f+t*.9f));
        if(i%3==0){r.fill_circle_aa(x,y,21,col);r.circle_aa(x,y,31,0xffffffff);}
        else if(i%3==1){r.fill_triangle(x,y-27,x-27,y+22,x+27,y+22,col);r.triangle(x,y-27,x-27,y+22,x+27,y+22,0xffffffff);}
        else{r.fill_rect(x-22,y-22,44,44,col);r.rect(x-28,y-28,56,56,0xffffffff);}
        r.line_aa(x,y,x+int(32*wave(t+i)),y-45,0xffffffff);
    }
    label(r,96,623,"RASTA / NATIVE BITMAP AND RASTER PRIMITIVES",0xded7ffff,2);
    label(r,1050,623,"RGB565",0xffffffff,2);
}
void typography(Ink d,float t){
    TextDisplay target(d.p);Rasta r(target);Kehmra k(target);
    r.clear(0xf4edddff);
    r.fill_rect(52,52,1176,4,0xb4924dff);
    r.fill_rect(52,650,1176,4,0xb4924dff);
    for(int i=0;i<7;++i)r.line(58,145+i*72,1222,145+i*72,0xe2d6c0ff);
    label(r,58,77,"KEHMRA / TYPE SPECIMEN 01",0x554634ff,3);
    const float size=137+9*wave(t*1.2f);
    const char* title="KEHMRA";
    vectorLabel(k,(LW-Kehmra::text_width(title,size))/2,255,title,size,0x262b30ff);
    vectorLabel(k,74,345,"Aa Bb Cc Dd Ee",57,0x8c5b2aff);
    vectorLabel(k,74,425,"0123456789",66,0x343b40ff);
    vectorLabel(k,74,505,"The quick brown fox",42,0x3e6366ff);
    vectorLabel(k,74,575,"Scalable vector type",38,0x262b30ff);
    k.circle(1090,466,100,KehmraPaint{0xd7bd80ff,0x9b713bff,2});
    const float s=90+11*wave(t*1.7f);
    vectorLabel(k,1090-Kehmra::text_width("Aa",s)/2,491,"Aa",s,0x342c21ff);
    label(r,62,672,"DEFAULT VECTOR FONT / ROBOTO OUTLINES / NATIVE KEHMRA",0x554634ff,2);
}
void guiScene(Ink d,float t){
    TextDisplay target(d.p);Rasta r(target);Kehmra k(target);
    r.clear(0x154f56ff);
    r.fill_rect(0,0,LW,48,0xe5e8dcff);r.line(0,48,LW-1,48,0x102e36ff);
    label(r,28,12,"PocketOS  /  WORKSTATION",0x173b40ff,3);
    label(r,1098,16,"01:23  READY",0x173b40ff,2);
    // Desktop icons and layered windows are a scripted GUI showcase, not a running OS.
    for(int i=0;i<4;++i){
        int y=90+i*114;
        r.fill_rect(39,y,66,54,0xcee0d4ff);r.rect(39,y,66,54,0x092e39ff);
        r.fill_rect(48,y+9,48,30,0x36727aff);
        const char* names[]={"FILES","DISPLAY","AUDIO","APPS"};
        label(r,32,y+66,names[i],0xe9f9eeff,2);
    }
    r.fill_rect(154,100,1030,516,0x0d3036ff);
    r.fill_rect(142,88,1030,516,0xe6e5d8ff);r.rect(142,88,1030,516,0x101e25ff);
    r.fill_rect(142,88,1030,47,0x1f3849ff);label(r,163,100,"SYSTEM CONTROL CENTER",0xf4f5eaff,3);
    for(int i=0;i<3;++i){r.fill_rect(1058+i*34,100,23,22,0xd6e0dfff);r.rect(1058+i*34,100,23,22,0x172b33ff);}
    r.fill_rect(160,150,227,434,0xc3cbc2ff);
    const char* tabs[]={"Overview","Display","Input","Audio","Storage"};
    int active=int(t/2)%5;
    for(int i=0;i<5;++i){if(i==active)r.fill_rect(168,167+i*63,210,47,0x417e83ff);label(r,181,180+i*63,tabs[i],i==active?0xffffffff:0x233d42ff,3);}
    vectorLabel(k,421,213,"System",51,0x233d42ff);
    const char* rows[]={"DISPLAY / RGB565","AUDIO / PCM","INPUT / TOUCH","STORAGE / LOCAL"};
    for(int i=0;i<4;++i){
        int y=253+i*66;label(r,425,y,rows[i],0x293d44ff,2);
        r.fill_rect(730,y-4,350,18,0xb0b9b2ff);
        int val=65+int(240*(.5f+.5f*wave(t*.9f+i)));
        r.fill_rect(730,y-4,val,18,0x398b85ff);
        r.circle_aa(730+val,y+5,10,0x183e44ff);
    }
    r.fill_rect(420,535,710,44,0xd0d5caff);
    label(r,434,546,"RAITH  /  RASTA  /  KEHMRA",0x25494cff,2);
    int px=650+int(370*wave(t*.67f)),py=350+int(145*wave(t*1.1f));
    r.fill_triangle(px,py,px,py+29,px+21,py+20,0xffffffff);
    r.triangle(px,py,px,py+29,px+21,py+20,0x10242aff);
    r.fill_rect(0,680,LW,40,0x17343cff);label(r,25,691,"POCKETOS CONCEPT   /   AUTOMATED GUI SHOWCASE",0xe6ece3ff,2);
}
void arcade(Ink d,float t){
    TextDisplay target(d.p);Rasta r(target);
    // Attract-mode futuristic racer; deterministic motion, no fake player input.
    r.clear(0x12152aff);
    for(int y=70;y<320;y+=3){
        int v=(y-70)/4;r.fill_rect(0,y,LW,3,rgba565(rgb(25+v,18+v/3,52+v)));
    }
    r.fill_circle(640,216,98,0xf5a34aff);
    for(int i=0;i<12;++i){
        int y=205+i*8;r.fill_rect(540,y,200,3,0x823660ff);
    }
    for(int i=0;i<18;++i){
        int x=i*80;int h=40+int(rnd(i+91)*113);
        r.fill_rect(x,320-h,65,h,0x242b50ff);
        for(int j=0;j<h-10;j+=17)r.fill_rect(x+8,320-h+8+j,12,4,0xde8f52ff);
    }
    // Perspective road, alternating stripes, curve, track markers.
    for(int y=320;y<LH;++y){
        float z=float(y-320)/400.f;float curve=wave(t*.75f+z*2.5f)*130*z*z;
        int cx=640+int(curve),half=22+int(z*610);
        int stripe=int(9.f/(z+.09f)+t*7)&1;
        r.fill_rect(0,y,LW,1,stripe?0x273b4dff:0x1d303eff);
        r.fill_rect(cx-half,y,half*2,1,stripe?0x30374aff:0x41485aff);
        int curb=3+int(z*18);
        r.fill_rect(cx-half,y,curb,1,stripe?0xffba57ff:0xeff4eaff);
        r.fill_rect(cx+half-curb,y,curb,1,stripe?0xffba57ff:0xeff4eaff);
        if(stripe)r.fill_rect(cx-1-int(z*6),y,3+int(z*12),1,0xf5e7bbff);
    }
    for(int i=0;i<5;++i){
        float z=std::fmod(t*.29f+i*.21f,1.f);int y=320+int(z*z*390);
        int x=640+int(wave(t*.75f+z*2.5f)*130*z*z)+int((i%2?1:-1)*z*210);
        int w=12+int(z*78),h=8+int(z*43);
        r.fill_rect(x-w/2,y-h,w,h,0x292439ff);r.fill_rect(x-w/2+3,y-h+3,w-6,h/2,rgba565(rainbow(i*1.7f+t*.4f)));
        r.fill_rect(x-w/2+3,y-5,6,4,0xff784dff);r.fill_rect(x+w/2-9,y-5,6,4,0xff784dff);
    }
    int x=640+int(170*wave(t*1.3f));
    r.fill_triangle(x,548,x-96,641,x+96,641,0x23dbdfff);
    r.fill_rect(x-77,605,154,35,0x17273bff);r.fill_rect(x-61,610,122,17,0x93f8f6ff);
    r.fill_rect(x-83,631,33,12,0xffa148ff);r.fill_rect(x+50,631,33,12,0xffa148ff);
    r.fill_rect(0,0,LW,70,0x080f20ff);
    label(r,28,15,"NEON CIRCUIT",0x36f4e3ff,4);
    char score[80];std::snprintf(score,sizeof score,"SCORE %06d   LAP %d/3",int(t*1250),1+int(t/4)%3);
    label(r,805,23,score,0xffd18aff,3);
    label(r,30,666,"ATTRACT MODE / AUTO DRIVE",0xeaf9ffff,2);
    label(r,980,666,"BOOST",0xffd18aff,3);
    r.rect(1090,661,150,22,0xffd18aff);r.fill_rect(1093,664,35+int(105*(.5f+.5f*wave(t*2))),16,0xffa148ff);
}

void captions(Ink d,int chapter,float local){
    const char* names[]={"01 / GENESIS","02 / RASTA RAMPAGE","03 / TYPE GALLERY","04 / PRISM","05 / POCKET GUI","06 / HYPERSPACE","07 / NEON CIRCUIT","08 / IMPOSSIBLE CUBE","09 / KALEIDOSCOPE","10 / APOTHEOSIS"};
#ifdef SPECTACLE_CARDPUTER
    TextDisplay surface(d.p,true);Rasta text(surface);
    text.fill_rect(0,0,PW,10,0x14182aff);
    text.text(2,1,"SPECTACLE",0xd1e8ffff,font_system,1);
    int n=text.text_width(names[chapter],font_system,1);
    text.fill_rect(0,PH-10,PW,10,0x14182aff);
    text.text((PW-n)/2,PH-9,names[chapter],0xe9f3ffff,font_system,1);
    (void)local;
#else
    TextDisplay surface(d.p);Rasta text(surface);
    text.text(27,21,"S P E C T A C L E",0xd1e8ffff,font_system,2);
    text.text(27,48,"RAITH  /  RASTA  /  KEHMRA",0x8795b9ff,font_system,1);
    int n=text.text_width(names[chapter],font_system,2);
    text.text((LW-n)/2,660,names[chapter],0xe9f3ffff,font_system,2);
    text.text(27,692,"1280 x 720  /  RGB565  /  NATIVE C++",0x9ca8c5ff,font_system,1);
    for(int i=0;i<chapters;++i){
        for(int y=689;y<693;++y)for(int x=0;x<28;++x)d.pixel(LW-27-chapters*34+i*34+x,y,rgb(44,48,68));
        int progress=i<chapter?28:i==chapter?int(28*local/chapter_seconds):0;
        for(int y=689;y<693;++y)for(int x=0;x<progress;++x)d.pixel(LW-27-chapters*34+i*34+x,y,rgb(142,219,251));
    }
#endif
}
void scene(Ink d,uint16_t key,int chapter,float t){
    background(d,chapter,t);stars(d,t,chapter);
    const auto c=rainbow(t*.7f,.9f);
    switch(chapter){
    case 0:{
        for(int i=0;i<12;++i){
            float r=145+i*23+8*wave(t*.9f+i*.65f);
            d.ring(640,350,r*1.45f,r,t*.13f+i*.1f,rainbow(i*.24f+t*.3f,.6f),80+i*7,80);
        }
        sprite(d,key,640,350,565+28*wave(t*.75f),.035f*wave(t),256);
        break;
    }
    case 1:{
        for(int i=0;i<8;++i){
            float q=i*TAU/8+t*.22f;
            d.line(640+95*wave(q+PI/2),350+95*wave(q),640+630*wave(q+PI/2),350+540*wave(q),rainbow(q+t,.8f),110);
        }
        float shift=18*wave(t*.55f);
        sprite(d,key,270+shift,350,420,.15f*wave(t*.8f),220,true);
        sprite(d,key,1010-shift,350,420,-.15f*wave(t*.8f),220);
        sprite(d,key,640,345,540,.07f*wave(t*.7f),256,false,1+.12f*wave(t*.9f));
        break;
    }
    case 2:{
        for(int i=0;i<18;++i){
            float z=i/18.f+t*.11f;z-=std::floor(z);
            float r=35+z*z*470;
            d.ring(640,350,r*1.5f,r,t*.3f+z,rainbow(z*7-t*.8f,.9f),int(35+170*z),8);
        }
        float spin=.42f*wave(t*.65f);
        for(int i=3;i>0;--i){float q=i*.7f+t*.6f;sprite(d,key,640+24*i*wave(q),350+10*i*wave(q+1),360+i*105,spin+i*.18f,45);}
        sprite(d,key,640,350,425+52*wave(t*.8f),spin,256,false,.75f+.23f*wave(t*.7f));
        break;
    }
    case 3:{
        // Horizon and floor grid in perspective behind a real texture-mapped cube.
        for(int i=-12;i<=12;++i)d.line(640+i*15,420,640+i*120,720,c,65);
        for(int i=0;i<18;++i){float z=i/18.f+t*.15f;z-=std::floor(z);float y=420+z*z*300;d.line(0,y,LW-1,y,c,int(40+z*85));}
        d.ring(640,352,400,290,t*.5f,c,110,12);
        cube(d,key,t);break;
    }
    case 4:{
        for(int i=0;i<7;++i){
            float q=i*TAU/7+t*.18f,X=640+390*wave(q+PI/2),Y=350+225*wave(q);
            d.line(640,350,X,Y,rainbow(q+t,.7f),90);
            sprite(d,key,X,Y,218+22*wave(q*2+t),q+PI/2,220,i%2);
        }
        d.ring(640,350,390,225,t*.18f,c,130,96);
        sprite(d,key,640,350,340,.15f*wave(t*.8f));break;
    }
    default:{
        for(int i=0;i<20;++i){
            float q=i*TAU/20+t*.23f,r=110+26*wave(q*5+t);
            float X=640+wave(q+PI/2)*r,Y=350+wave(q)*r;
            d.line(X,Y,640+wave(q+PI/2)*730,350+wave(q)*650,rainbow(q+t*.6f,.95f),160);
        }
        for(int i=0;i<5;++i){
            float q=i*TAU/5-t*.35f;
            sprite(d,key,640+445*wave(q+PI/2),350+260*wave(q),220,q*.5f,180);
        }
        for(int i=0;i<5;++i)d.ring(640,350,190+i*41,190+i*30,t*.3f+i,rainbow(t+i,.9f),130,10+i*2);
        sprite(d,key,640,350,560+30*wave(t*1.25f),.08f*wave(t*.85f));break;
    }}
}

#if !defined(SPECTACLE_CARDPUTER) && !defined(SPECTACLE_TAB5)
alignas(16) uint16_t outgoing[LW*LH];
#endif
bool drawChapter(Spectacle& original,int chapter,float local,uint16_t* output){
    const int order[]={0,6,7,1,8,2,9,3,4,5};
    int kind=order[chapter];Ink ink{output};
    if(kind==6||kind==7||kind==8||kind==9){
        if(kind==6)rampage(ink,local);
        else if(kind==7)typography(ink,local);
        else if(kind==8)guiScene(ink,local);
        else arcade(ink,local);
#ifdef SPECTACLE_CARDPUTER
        captions(ink,chapter,local);
#endif
        return true;
    }
    float t=chapter*chapter_seconds+local;
    Spectacle::FrameInfo info{};
    if(!original.frame(t,artwork,nullptr,nullptr,nullptr,&info))return false;
    scene(ink,info.background,kind,t);
    captions(ink,chapter,local);
    return true;
}
}
#ifdef SPECTACLE_TAB5
void release(){
    std::free(artwork);artwork=nullptr;
    std::free(polar);polar=nullptr;
    std::free(rampage_base);rampage_base=nullptr;
    rampage_ready=false;
    prepared=false;
}
#endif
bool frame(Spectacle& original,double seconds,uint16_t* output){
    if(!output||!std::isfinite(seconds)||seconds<0)return false;
    if(!prepare())return false;
    float t=float(std::fmod(seconds,double(duration)));
    int chapter=std::min(chapters-1,int(t/chapter_seconds));
    float local=t-chapter*chapter_seconds;
    if(!drawChapter(original,chapter,local,output))return false;
#if !defined(SPECTACLE_CARDPUTER) && !defined(SPECTACLE_TAB5)
    // Alternating hard cuts and sharp diagonal wipes; no blank frame or strobe.
    if(chapter%3!=2&&local<.62f){
        int previous=(chapter+chapters-1)%chapters;
        if(!drawChapter(original,previous,chapter_seconds-.001f,outgoing))return false;
        float p=smooth(local/.62f);
        for(int y=0;y<LH;++y){
            int edge=std::clamp(int(p*(LW+360)-360+float(y)*360/LH),0,LW);
            auto* dst=output+y*LW;auto* old=outgoing+y*LW;
            std::copy(old+edge,old+LW,dst+edge);
            if(edge>0&&edge<LW)for(int x=std::max(0,edge-3);x<std::min(LW,edge+3);++x)dst[x]=rgb(230,192,99);
        }
    }
#endif
    return true;
}
}
