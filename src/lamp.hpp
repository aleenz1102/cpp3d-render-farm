#pragma once

#include "enamel.hpp"
#include <array>
#include <numbers>
#include <utility>

namespace lamp {
using enamel::Point;
using enamel::ramp;
constexpr double tau = 2*std::numbers::pi;
constexpr int count = 10;

struct Rotation {
    double c, s;
    explicit Rotation(double a) : c(std::cos(a)), s(std::sin(a)) {}
    Point apply(Point p) const { return {c*p.x-s*p.y,s*p.x+c*p.y}; }
    Point undo(Point p) const { return {c*p.x+s*p.y,-s*p.x+c*p.y}; }
};

inline Point operator+(Point a, Point b) { return {a.x+b.x,a.y+b.y}; }
inline Point operator-(Point a, Point b) { return {a.x-b.x,a.y-b.y}; }

// Each curved leaf turns on its own pin, tucked under the fixed outer ring.
struct Blade {
    static constexpr double radius=1.55, pin=1.04;
    Point pivot, centre;
    Rotation turn;
    unsigned id;
    Blade(unsigned index, double opening) :
        pivot(Rotation(tau*index/count).apply({pin,0})),
        turn(tau*index/count+opening), id(index) {
        centre=world({0,-radius});
    }
    Point world(Point p) const { return pivot+turn.apply(p-Point{pin,0}); }
    Point local(Point p) const { return turn.undo(p-pivot)+Point{pin,0}; }
    enamel::Finish surface(Point p) const {
        Point uv=local(p);
        auto coat=enamel::sample(uv,id);
        // One identifiable chipped score to follow through the turn.
        if (id==1) {
            double u=uv.x-.54, v=uv.y+.206-.21*u+.54*u*u;
            double across=v+.004*(coat.grain-.5);
            double cut=std::abs(across)+.22*u*u;
            coat.primer=std::max(coat.primer,1.-ramp(.004,.009,cut));
            coat.metal=std::max(coat.metal,1.-ramp(.001,.0058,cut));
            double wall=.46*std::clamp(across/.0015,-1.,1.)*(1.-ramp(.004,.009,cut));
            coat.dx+=wall*(-.21+1.08*u);
            coat.dy+=wall;
        }
        return coat;
    }
};

struct Iris {
    std::array<Blade,count> blades;
    template<std::size_t... I>
    Iris(double angle, std::index_sequence<I...>) : blades{Blade(I,angle)...} {}
    explicit Iris(double angle) : Iris(angle,std::make_index_sequence<count>{}) {}

    // Take the leading leaf in the overlap. The uncovered centre sees the lens.
    const Blade* visible(Point p) const {
        const Blade* hit=nullptr;
        double best=-4;
        for (const Blade &b : blades) {
            Point d=p-b.centre;
            double order=p.y*b.centre.x-p.x*b.centre.y;
            if (order>best && d.x*d.x+d.y*d.y < Blade::radius*Blade::radius) {
                best=order;
                hit=&b;
            }
        }
        return hit;
    }
};
} // namespace lamp
