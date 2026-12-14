// A marine signal lamp. Coordinates are decimetres, positive z faces the camera.
#include "lamp.hpp"
#include <charconv>
#include <cstdio>
#include <iterator>
#include <string_view>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace lamp {
using std::abs;
using std::cos;
using std::sin;
using std::sqrt;
using std::exp;
using std::pow;
using std::max;
using std::min;
using enamel::noise;

struct V {
    double x,y,z;
    V operator+(V a) const { return {x+a.x,y+a.y,z+a.z}; }
    V operator-(V a) const { return {x-a.x,y-a.y,z-a.z}; }
    V operator*(V a) const { return {x*a.x,y*a.y,z*a.z}; }
    V operator*(double s) const { return {x*s,y*s,z*s}; }
};
double dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
V unit(V a) { return a*(1./sqrt(dot(a,a))); }
V mix(V a,V b,double t) { return a+(b-a)*t; }
double sq(double x) { return x*x; }
double length(Point p) { return sqrt(p.x*p.x+p.y*p.y); }
double sat(double x) { return std::clamp(x,0.,1.); }
double gauss(double x) { return exp(-x*x); }
constexpr V amber{1.,.44,.13}, ice{.63,.84,1.}, brass{.36,.187,.065};
constexpr V blue{.008,.054,.095}, steel{.18,.22,.24};

struct Ray {
    Point atZero, slope;
    Point at(double z) const { return atZero+Point{slope.x*z,slope.y*z}; }
};

// The barrel is a lathed section. Each line segment sweeps a cone or an annulus.
struct Ring { double radius, depth; V colour; };
constexpr Ring rim[]={
    {.949,-.04,steel},{.952,.050,brass},{.965,.062,brass},{.987,.062,brass},
    {1.003,.046,steel},{1.020,.046,steel},{1.028,.09,blue},{1.061,.124,blue},
    {1.242,.124,blue},{1.262,.096,brass},{1.278,.085,brass},{1.31,.085,brass},
    {1.343,.052,brass},{1.343,-.031,steel},{1.323,-.053,steel},{1.323,-.16,blue},{1.288,-.19,steel},
    {1.288,-.61,blue},{1.315,-.65,brass},{1.315,-.72,brass},{1.24,-.78,blue}
};

struct Frame {
    double time, reveal, open, key;
    Iris iris;
    V eye, look, side, up;
    explicit Frame(double t) :
        time(t), reveal(ramp(.34,4.04,t)),
        open(ramp(1.48,3.34,t)-ramp(4.04,4.68,t)+ramp(4.85,5.56,t)),
        key(.93-1.79*ramp(0,3,t)+.9*ramp(3.,6.,t)),
        iris(.789*open) {
        double settle=ramp(2.36,4.58,t);
        eye={1.0-3.05*ramp(.0,5.95,t),.46-1.06*reveal,1.12+2.1*reveal+1.18*settle};
        V focus{.545-.49*reveal,.115+.13*reveal-.24*settle,0};
        look=unit(focus-eye);
        side=unit({-look.z,0,look.x});
        up={-side.z*look.y,side.z*look.x-side.x*look.z,side.x*look.y};
    }

    // A moving strip light and a warm reflection from the lamp below the lip.
    V shade(V pigment,V n,V view,double spec,double rough,double ao,double glow) const {
        double nv=sat(dot(n,view));
        V r=n*(2*nv)-view;
        double sky=.06+.65*ramp(-.16,.69,r.y);
        double window=gauss((r.x+.31*r.y-key)/rough)*ramp(-.32,.36,r.z);
        window*=.27+.73*ramp(-.48,.38,r.y);
        double top=gauss((r.y-.59+.12*r.x)/(rough*1.6));
        double edge=gauss((r.x+.72-.13*r.y)/(rough*1.1));
        V reflection=ice*(sky*.24+3.45*window+top*1.9)+amber*(edge*1.9+.7*gauss((r.y+.71)/.17));
        double fresnel=spec+(.94-spec)*pow(1.-nv,5.);
        V diffuse=ice*(.15+.98*sat(dot(n,{-.54,.69,.49})))+amber*(.045+.27*sat(-n.y));
        V light=pigment*diffuse*(1.-.56*spec)+reflection*fresnel*mix(V{1,1,1},pigment*2.54,spec);
        return (light+amber*glow*(pigment+V{.32,.32,.32}))*ao;
    }

    V shutter(Point p,V view,const Blade &b) const {
        Point q=p-b.centre;
        double d=length(q);
        double border=Blade::radius-d;
        auto coat=b.surface(p);
        Point slope=b.turn.apply({coat.dx,coat.dy});
        double bevel=.63*(1.-ramp(0,.012,border));
        V n=unit({q.x*bevel/d-slope.x+.14*p.x+.024*sin(21*b.id),
                  q.y*bevel/d-slope.y+.14*p.y+.036*cos(8*b.id),1});
        double fleck=coat.grain;
        V paint=blue*((.74+.30*enamel::random(2,5,b.id))*(.73+.46*fleck));
        V c=mix(mix(paint,V{.015,.019,.021},coat.primer),steel*(.6+fleck),coat.metal);
        double lip=1.-ramp(.0009,.0045,border);
        double gloss=.061+.69*coat.metal+.49*lip+.36*coat.bead;
        c=mix(c,brass,lip)*(.94-.22*coat.bead);
        Point next=p-iris.blades[(b.id+count-1)%count].centre;
        double seam=abs(length(next)-Blade::radius);
        double occlusion=(.14+.86*ramp(0.,.033,seam))*(.09+.91*ramp(0.,.13,.95-length(p)));
        double spill=open*(.46*exp(-border*62)+.044*(1.-ramp(.52,.86,length(p))));
        return shade(c,n,view,gloss,.108-.066*coat.bead,occlusion,spill)+ice*(.48*coat.bead*pow(sat(-n.y+.21),4.));
    }

    V lens(Point p) const {
        double r=length(p),a=std::atan2(p.y,p.x);
        double rib=std::remainder(r*13.5,1.);
        double reflection=pow(.5+.5*sin(5*a+.47*r+8*r*r+eye.x),5.);
        double ring=.036+.33*gauss((rib-.14)/.14)+2.8*gauss((rib+.394)/.073);
        ring*=.21+.55*reflection+.24*sq(sin(6*a));
        double streak=.86+.092*sin(117*a)+.07*cos(56*a)+.14*sin(7*a);
        double beam=gauss((p.x+.08*eye.x+.055)/.22)*gauss((p.y+.11*eye.y)/.215);
        double energy=(.14+3.21*open)*(.19+beam*10.4+.58*exp(-r*3));
        double caustic=gauss((rib+.19*sin(6.*a+eye.x))/.086)*reflection;
        V flash=V{1,.61,.29}*((2.+17.*open)*beam*beam+caustic*.88);
        return V{1,.33+.32*beam,.07+.32*beam}*(energy*ring*streak)+flash+ice*(.13*reflection*sq(r));
    }

    V housing(Point p,V view,int ring,double height) const {
        auto [r,z,c]=rim[ring];
        double dr=rim[ring+1].radius-r,dz=rim[ring+1].depth-z;
        double dist=length(p), a=std::atan2(p.y,p.x);
        Point radial{p.x/dist,p.y/dist};
        V n=unit({-dz*radial.x,-dz*radial.y,dr});
        double gloss=c.x>.3 ? .64 : .066;
        double ao=.31+.69*sat(n.z), bump=0;
        double tarnish=noise(54*dist,69*a,51)*.35+noise(p.x*12,p.y*12,38)*.65;
        if (c.x>.3) {
            c=c*(.34+.95*tarnish);
            gloss*=.36+.7*tarnish;
            bump=dr==0 ? 0. : .42*((dist-r)/dr-.52);
        }
        // Recessed slotted screws. Alternating narrow and long graduation marks.
        if (ring==7) {
            constexpr double step=tau/12;
            int i=int(std::round(a/step));
            Point screw=Rotation(-i*step).apply(p);
            Point slot=Rotation(.8*sin(5.*i)).apply({screw.x-1.156,screw.y});
            double h=length(slot);
            if (h<.065) {
                ao*=.16+.84*ramp(.051,.065,h);
                if (h<.046) {
                    double notch=(1.-ramp(.004,.007,abs(slot.y)))*(1.-ramp(.031,.037,h));
                    ao=.88-.81*notch;
                    c=brass; gloss=.56;
                    n=unit({screw.x-1.156,screw.y,.084-.05*ramp(.034,.046,h)});
                    n={n.x*cos(i*step)-n.y*sin(i*step),n.y*cos(i*step)+n.x*sin(i*step),n.z};
                }
            }
            double notch=abs(std::remainder(a,step/10));
            double end=abs(std::remainder(a,step/2))<.008 ? 1.114 : 1.093;
            if (dist>1.072 && dist<end && notch<.0025) { c=brass; gloss=.44; }
            bump=.19*(ramp(1.199,1.242,dist)-(1.-ramp(1.061,1.104,dist)));
        }
        if (ring==12) ao*=.6+.4*sin(a*320);
        if (ring>=14) {
            double rib=ramp(.28,.72,cos(46*height));
            ao*=.48+.42*rib;
            n=unit(n+V{0,0,.34*sin(46*height)});
            c=mix(c,brass,.12*rib);
        }
        if (ring==2 || ring==10) bump+=.075*sin(dist*630);
        auto coat=enamel::sample(ring<14?p:Point{a*1.32,height},41);
        gloss+=.21*coat.bead;
        c=mix(c,steel,coat.metal)*(.65+.56*coat.grain);
        n=unit(n+V{radial.x*bump-coat.dx,radial.y*bump-coat.dy,0});
        return shade(c,n,view,gloss,.082,ao,.15*open*sat(-n.x*radial.x-n.y*radial.y));
    }

    V trace(Ray ray,V view) const {
        Point p=ray.atZero;
        double r=length(p);
        if (r<.949 && length(ray.at(.124))<.949) {
            if (auto b=iris.visible(p)) return shutter(p,view,*b);
            return lens(ray.at(-.12));
        }
        double h=-1;
        int hit=-1;
        for (int j=0; j+1<int(std::size(rim)); ++j) {
            auto [ra,za,c]=rim[j];
            double rb=rim[j+1].radius,zb=rim[j+1].depth;
            if (max(za,zb)<=h) continue;
            if (za==zb) {
                double radial=length(ray.at(za));
                if (radial>=ra && radial<=rb) { h=za; hit=j; }
                continue;
            }
            double k=(rb-ra)/(zb-za),base=ra-k*za;
            auto [sx,sy]=ray.slope;
            double A=sx*sx+sy*sy-k*k, B=p.x*sx+p.y*sy-base*k, C=r*r-base*base;
            double disc=B*B-A*C;
            if (disc<0) continue;
            double q=-B-std::copysign(sqrt(disc),B);
            for (double z : {A==0 ? -2. : q/A, q==0 ? -2. : C/q}) {
                if (z>h && z>=min(za,zb) && z<=max(za,zb)) { hit=j; h=z; }
            }
        }
        if (hit>=0) return housing(ray.at(h),view,hit,h);
        if (r<.949) {
            if (auto b=iris.visible(p)) return shutter(p,view,*b);
            return lens(ray.at(-.12));
        }
        // A short bronze socket anchors the lamp below the barrel.
        double A=1.+sq(ray.slope.x), B=p.x*ray.slope.x+.32;
        double disc=B*B-A*(sq(p.x)+sq(.32)-sq(.19));
        if (disc>=0.) {
            double z=(-B+sqrt(disc))/A;
            Point stem=ray.at(z);
            if (stem.y< -1.18) {
                V n=unit({stem.x,0,z+.32});
                double band=1.-ramp(.008,.017,abs(stem.y+1.392));
                double patina=noise(122*stem.x,82*stem.y,104);
                return shade(mix(steel*.42,brass,band)*(.6+.45*patina),n,view,
                             .36,.18,.13+.7*ramp(1.28,1.54,-stem.y),0);
            }
        }
        // Defocused dock lights beyond the housing.
        Point bg=ray.at(-5.);
        V colour=ice*(.004+.073*ramp(-1.,3.,bg.y)*noise(bg.x*.48,bg.y*.52,1));
        int harbour=int(std::floor(bg.x/1.22));
        for (int i=harbour-1;i<=harbour+1;i++) {
            double dx=bg.x-i*1.22,dy=bg.y-.62*sin(9.*i)+.6;
            double d=dx*dx+dy*dy;
            double reflection=gauss(dx/.31)*exp(-abs(dy)*.97)*noise(bg.x,7*bg.y+time,3);
            double falloff=1.-ramp(.79,1.22,abs(dx));
            colour=colour+(i%3?amber:ice)*(falloff*(.04+.48*sq(cos(i))))*
                (.33*exp(-d*1.6)+1.-ramp(.028,.115,d)+.38*reflection);
        }
        return colour;
    }

    V picture(double u,double v) const {
        V dir=unit(look+side*(u*.318)+up*(v*.318));
        Point slope{dir.x/dir.z,dir.y/dir.z};
        Ray ray{{eye.x-slope.x*eye.z,eye.y-slope.y*eye.z},slope};
        V rgb=trace(ray,dir*(-1.));
        // The light catches mist in front of the shutter as the beam crosses the lens.
        double x=ray.atZero.x+.18*eye.x, y=ray.atZero.y+.18*eye.y;
        double haze=gauss(x/.82)*gauss(y/.81);
        double flare=gauss(y/.037)*gauss(x/1.62);
        double beam=gauss(eye.x/.98)*ramp(.02,.34,open);
        rgb=rgb+amber*((.054*open+.41*beam)*haze+.096*flare*beam);
        return rgb*(1.-.13*(u*u+v*v));
    }
};
} // namespace lamp

unsigned char encode(double x) {
    x=std::max(0.,x);
    double y=x*(2.51*x+.03)/(x*(2.43*x+.59)+.14);
    return static_cast<unsigned char>(255.99*std::sqrt(std::min(1.,y)));
}

bool render(int number,int width) {
    int height=width*9/16;
    std::vector<unsigned char> pixels(width*height*3);
    // Eight subpixel positions span half a frame. Scramble time separately
    // so the edge of a moving scratch doesn't line up with the sample grid.
    constexpr int offsets[]={7,2,4,0,6,3,1,5};
    constexpr int samples=std::size(offsets);
    std::vector<lamp::Frame> scenes;
    scenes.reserve(samples);
    for (int slot : {3,6,0,5,2,7,1,4})
        scenes.emplace_back((number+.5*((slot+.5)/samples-.5))/24.);
    int jobs=std::clamp(std::thread::hardware_concurrency(),1u,8u);
    auto rows=[&](int start) {
        for (int y=start;y<height;y+=jobs) {
            for (int x=0;x<width;x++) {
                lamp::V sum{};
                for (int k=0;k<samples;k++)
                    sum=sum+scenes[k].picture((2*(x+(offsets[k]+.5)/samples)-width)/height,
                                             1.-2*(y+(k+.5)/samples)/height);
                auto out=pixels.data()+3*(y*width+x);
                out[0]=encode(sum.x/samples); out[1]=encode(sum.y/samples); out[2]=encode(sum.z/samples);
            }
        }
    };
    std::vector<std::thread> workers;
    for (int i=1;i<jobs;i++) workers.emplace_back(rows,i);
    rows(0);
    for (auto &w:workers) w.join();
    std::printf("P6\n%d %d\n255\n",width,height);
    return std::fwrite(pixels.data(),1,pixels.size(),stdout)==pixels.size();
}

int main(int argc,char** argv) {
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    auto parse=[](std::string_view s) {
        int n=-1;
        auto end=s.data()+s.size();
        auto [at,err]=std::from_chars(s.data(),end,n);
        return err==std::errc{} && at==end ? n : -1;
    };
    bool all=argc>1 && std::string_view(argv[1])=="all";
    int frame=all ? 0 : argc>1 ? parse(argv[1]) : -1;
    int width=argc>2 ? parse(argv[2]) : 1024;
    if (argc>3 || frame<0 || frame>=144 || width<160 || width>3840 || width%16) {
        std::fputs("Usage: lamp FRAME(0..143)|all [WIDTH, 160..3840 in steps of 16] > output.ppm\n",stderr);
        return 2;
    }
    for (int i=frame;i<(all ? 144 : frame+1);i++) if (!render(i,width)) return 1;
    return std::fflush(stdout)!=0;
}
