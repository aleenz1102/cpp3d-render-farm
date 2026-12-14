#pragma once

// Wear is sampled in a moving part's own coordinates. One unit is 10 cm.
// Keep the part number stable. Neither the camera nor the clock belongs here.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace enamel {
struct Point { double x, y; };
struct Finish {
    double primer, metal;   // Coverages over the paint
    double dx, dy;          // Surface slope in the part's tangent frame
    double bead, grain;
};

inline double ramp(double lo, double hi, double x) {
    double u = std::clamp((x - lo) / (hi - lo), 0., 1.);
    return u*u*(3.-2.*u);
}

inline double random(int x, int y, unsigned part) {
    std::uint32_t h = (std::uint32_t(x)*0x8da6b343u) ^ (std::uint32_t(y)*0xd8163841u)
                    ^ (part*0xcb1ab31fu);
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return (h ^ (h >> 16)) * 0x1p-32;
}

inline double noise(double x, double y, unsigned key) {
    int i = int(std::floor(x)), j = int(std::floor(y));
    double u = ramp(0,1,x-i), v = ramp(0,1,y-j);
    return std::lerp(std::lerp(random(i,j,key),random(i+1,j,key),u),
                     std::lerp(random(i,j+1,key),random(i+1,j+1,key),u), v);
}

// Tapered scores on a few scales. Vary their direction, length and depth by part.
inline Finish sample(Point p, unsigned part) {
    double x=p.x, y=p.y;
    double grain = noise(x*290,y*290,part+29);
    double mottling = noise(x*67,y*67,part+43);
    double chips = ramp(.74, .98, .46*grain + .33*mottling + .21*noise(x*16,y*16,part));
    double wear = chips, dx = .028*(grain-.5), dy = .032*(mottling-.5);
    for (int k=0; k<3; ++k) {
        double u = x*(k==1 ? 7. : 3.) + random(7,k,part);
        double v = y*(k==1 ? 7. : 3.) + random(8,k,part);
        int i = int(std::floor(u)), j = int(std::floor(v));
        unsigned s = part+173*k;
        double strength = random(i,j,s);
        if (strength < .62) continue;
        double a = u-i-.5, b = v-j-.5;
        double slant = 1.7*random(i+7,j,s)-.85;
        if (k==2) std::swap(a,b);
        double reach = .12+.30*random(i,j+5,s);
        if (std::abs(a)>=reach) continue;
        double along = a/reach;
        double cut = b-slant*a+.052*along*along+.009*(grain-.5);
        double w = (.002+.014*strength*strength)*(1-along*along);
        double f = (1-ramp(w*.22,w+.004,std::abs(cut)))*strength;
        wear=std::max(wear,f);
        double wall = .44*f*std::clamp(cut/(.35*w+.0001),-1.,1.);
        dx += wall*(k==2 ? 1. : -slant);
        dy += wall*(k==2 ? -slant : 1.);
    }

    // Water forms rounded caps. A smaller population fills the spaces in between.
    double bead=0;
    for (int density : {14,41,102}) {
        double u=x*density, v=y*density;
        int i=int(std::floor(u)), j=int(std::floor(v));
        unsigned s=part+density;
        double r = random(i,j,s);
        if (r<(density==14 ? .76 : .64)) continue;
        double radius = .044+.21*std::pow(ramp(.62,1.,r),2);
        double a=(u-i-.31-.38*random(i+3,j,s))/radius;
        double b=(v-j-.31-.38*random(i,j+3,s))/(radius*1.08);
        a+=(noise(x*87,y*87,s)-.5)*.14;
        double q=a*a+b*b;
        if (q>=1.) continue;
        bead=1.-ramp(.58,1.,q);
        dx=-a*bead*.8; dy=-b*bead*.8;
        break;
    }
    return {ramp(.21,.59,wear),ramp(.58,.89,wear),dx,dy,bead,grain};
}
} // namespace enamel
