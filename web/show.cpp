// Demo-local demoscene compositor. All pixels are computed in C++.
// KEHMRA renders the original animated vector artwork into a RGB565 texture.
// The final composite is presented by RAITH's existing Framebuffer.
#include "show.h"
#include "spectacle.h"
#include "rasta.h"
#include "system_font.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Show {
namespace {
constexpr float PI=3.14159265358979323846f,TAU=2*PI;
constexpr int BW=W/2,BH=H/2,N=2048;
alignas(16) uint16_t artwork[W*H];
struct Polar {float r,a,x,y;};
Polar polar[BW*BH];
float sine[N];
bool prepared=false;
float clamp01(float x){return std::clamp(x,0.f,1.f);}
float smooth(float x){x=clamp01(x);return x*x*(3-2*x);}
float wave(float x){return sine[static_cast<unsigned>(static_cast<int>(x*(N/TAU)))&(N-1)];}
void prepare(){
    if(prepared)return;
    for(int i=0;i<N;++i)sine[i]=std::sin(TAU*i/N);
    for(int y=0;y<BH;++y)for(int x=0;x<BW;++x){
        float X=(2*x-W*.5f)/360.f,Y=(2*y-H*.5f)/360.f;
        polar[y*BW+x]={std::sqrt(X*X+Y*Y),std::atan2(Y,X),X,Y};
    }
    prepared=true;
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
    void pixel(int x,int y,uint16_t c,int a=256){
        if(unsigned(x)>=W||unsigned(y)>=H)return;
        auto& dst=p[y*W+x];dst=a==256?c:blend(dst,c,a);
    }
    void line(float ax,float ay,float bx,float by,uint16_t c,int a=256){
        int x=int(ax),y=int(ay),X=int(bx),Y=int(by);
        int dx=std::abs(X-x),sx=x<X?1:-1,dy=-std::abs(Y-y),sy=y<Y?1:-1,err=dx+dy;
        for(;;){pixel(x,y,c,a);if(x==X&&y==Y)break;int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}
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
        auto* row=d.p+2*y*W;
        for(int x=0;x<BW;++x){
            auto v=polar[y*BW+x];float r=v.r,a=v.a;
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
            row[2*x]=row[2*x+1]=row[W+2*x]=row[W+2*x+1]=c;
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
constexpr int TEX=720,LEFT=(W-TEX)/2;
uint16_t sample(int x,int y){return artwork[y*W+x+LEFT];}
void sprite(Ink d,uint16_t key,float cx,float cy,float size,float angle,int alpha=256,bool mirror=false,float stretch=1.f){
    float ca=std::cos(angle),sa=std::sin(angle),sx=size*stretch/TEX,sy=size/TEX;
    if(sx<.02f||sy<.02f)return;
    float halfX=(std::abs(ca*sx)+std::abs(sa*sy))*TEX*.5f;
    float halfY=(std::abs(sa*sx)+std::abs(ca*sy))*TEX*.5f;
    int x0=std::max(0,int(cx-halfX)),x1=std::min(W-1,int(cx+halfX)+1);
    int y0=std::max(0,int(cy-halfY)),y1=std::min(H-1,int(cy+halfY)+1);
    float du=ca/sx,dv=-sa/sy;
    for(int y=y0;y<=y1;++y){
        float u=((x0+.5f-cx)*ca+(y+.5f-cy)*sa)/sx+TEX*.5f;
        float v=(-(x0+.5f-cx)*sa+(y+.5f-cy)*ca)/sy+TEX*.5f;
        for(int x=x0;x<=x1;++x,u+=du,v+=dv){
            if(u<0||u>=TEX||v<0||v>=TEX)continue;
            int ix=int(u);if(mirror)ix=TEX-1-ix;
            uint16_t c=sample(ix,int(v));
            if(c!=key)d.pixel(x,y,c,alpha);
        }
    }
}
struct Vertex {float x,y,z;};
struct Projected {float x,y,iz,u,v;};
float edge(const Projected& a,const Projected& b,float x,float y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);}
void triangle(Ink d,Projected a,Projected b,Projected c,uint16_t key,int shade,uint16_t rim){
    float area=edge(a,b,c.x,c.y);if(std::abs(area)<.01f)return;
    int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x}))));
    int x1=std::min(W-1,int(std::ceil(std::max({a.x,b.x,c.x}))));
    int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y}))));
    int y1=std::min(H-1,int(std::ceil(std::max({a.y,b.y,c.y}))));
    const float inv=1/area;
    float da=(b.y-c.y)*inv,db=(c.y-a.y)*inv;
    for(int y=y0;y<=y1;++y){
        float A=edge(b,c,x0+.5f,y+.5f)*inv,B=edge(c,a,x0+.5f,y+.5f)*inv;
        for(int x=x0;x<=x1;++x,A+=da,B+=db){
            float C=1-A-B;if(A<-.00001f||B<-.00001f||C<-.00001f)continue;
            float z=A*a.iz+B*b.iz+C*c.iz;
            int u=std::clamp(int((A*a.u*a.iz+B*b.u*b.iz+C*c.u*c.iz)/z),0,TEX-1);
            int v=std::clamp(int((A*a.v*a.iz+B*b.v*b.iz+C*c.v*c.iz)/z),0,TEX-1);
            uint16_t col=sample(u,v);
            if(u<8||v<8||u>=TEX-8||v>=TEX-8)col=rim;
            else if(col==key)col=rgb(15,18,42);
            d.pixel(x,y,scaleColor(col,shade));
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
public:
    explicit TextDisplay(uint16_t* output):Display(W,H,PixelFormat::RGBA8888),p(output){}
    void set_pixel(int x,int y,uint32_t c)override{
        if(unsigned(x)>=W||unsigned(y)>=H)return;p[y*W+x]=uint16_t(((c>>16)&0xf800)|((c>>13)&0x7e0)|((c>>11)&31));
    }
    uint32_t get_pixel(int x,int y)const override{
        if(unsigned(x)>=W||unsigned(y)>=H)return 0;
        unsigned c=p[y*W+x],r=c>>11,g=(c>>5)&63,b=c&31;
        return ((r<<3|r>>2)<<24)|((g<<2|g>>4)<<16)|((b<<3|b>>2)<<8)|255;
    }
    const void* pixels()const override{return nullptr;}
};
void captions(Ink d,int chapter,float local){
    const char* names[]={"01 / GENESIS","02 / PRISM","03 / HYPERSPACE","04 / IMPOSSIBLE CUBE","05 / KALEIDOSCOPE","06 / APOTHEOSIS"};
    TextDisplay surface(d.p);Rasta text(surface);
    text.text(27,21,"S P E C T A C L E",0xd1e8ffff,font_system,2);
    text.text(27,48,"RAITH  /  RASTA  /  KEHMRA",0x8795b9ff,font_system,1);
    int n=text.text_width(names[chapter],font_system,2);
    text.text((W-n)/2,660,names[chapter],0xe9f3ffff,font_system,2);
    text.text(27,692,"1280 x 720  /  RGB565  /  NATIVE C++",0x9ca8c5ff,font_system,1);
    for(int i=0;i<chapters;++i){
        for(int y=689;y<693;++y)for(int x=0;x<28;++x)d.pixel(W-27-chapters*34+i*34+x,y,rgb(44,48,68));
        int progress=i<chapter?28:i==chapter?int(28*local/chapter_seconds):0;
        for(int y=689;y<693;++y)for(int x=0;x<progress;++x)d.pixel(W-27-chapters*34+i*34+x,y,rgb(142,219,251));
    }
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
        for(int i=0;i<18;++i){float z=i/18.f+t*.15f;z-=std::floor(z);float y=420+z*z*300;d.line(0,y,W-1,y,c,int(40+z*85));}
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
}
bool frame(Spectacle& original,double seconds,uint16_t* output){
    if(!output||!std::isfinite(seconds)||seconds<0)return false;
    prepare();
    float t=float(std::fmod(seconds,double(duration)));
    int chapter=std::min(chapters-1,int(t/chapter_seconds));
    float local=t-chapter*chapter_seconds;
    Spectacle::FrameInfo info{};
    if(!original.frame(t,artwork,nullptr,nullptr,nullptr,&info))return false;
    Ink ink{output};
    scene(ink,info.background,chapter,t);
    // Gentle, continuous dip at chapter boundaries. No strobe or white flashes.
    float fade=smooth(local/.85f)*smooth((chapter_seconds-local)/.85f);
    if(fade<1){int k=int(256*fade);for(int i=0;i<W*H;++i)output[i]=blend(rgb(4,4,13),output[i],k);}
    captions(ink,chapter,local);
    return true;
}
}
