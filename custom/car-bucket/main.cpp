// What If Your Car Died Tomorrow? — original C++ animation scene.
// Usage: scene <frame> [width] [height]   (24 fps, timeline 0..40.5 s)
// Writes a binary PPM to stdout. All geometry/lighting is procedural code.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

static const double PI = 3.14159265358979;
static double clampd(double x, double a, double b) { return std::min(b, std::max(a, x)); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double smooth(double a, double b, double t) {
    double x = clampd((t - a) / (b - a), 0.0, 1.0);
    return x * x * (3 - 2 * x);
}
static double fractd(double x) { return x - std::floor(x); }

struct V3 {
    double x, y, z;
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(double s) const { return {x * s, y * s, z * s}; }
};
static double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static double len(V3 a) { return std::sqrt(dot(a, a)); }
static V3 unit(V3 a) { double l = len(a); return l > 1e-9 ? a * (1.0 / l) : V3{0, 1, 0}; }

struct Mat { // rotation matrix (Euler XYZ degrees) + translation, no scale (scale baked in builders)
    double m[3][3]; V3 t;
    static Mat ident() { Mat r{}; r.m[0][0] = r.m[1][1] = r.m[2][2] = 1; r.t = {0, 0, 0}; return r; }
    static Mat euler(double rx, double ry, double rz) {
        double ax = rx * PI / 180, ay = ry * PI / 180, az = rz * PI / 180;
        double cx = cos(ax), sx = sin(ax), cy = cos(ay), sy = sin(ay), cz = cos(az), sz = sin(az);
        Mat r = ident();
        double X[3][3] = {{1,0,0},{0,cx,-sx},{0,sx,cx}};
        double Y[3][3] = {{cy,0,sy},{0,1,0},{-sy,0,cy}};
        double Z[3][3] = {{cz,-sz,0},{sz,cz,0},{0,0,1}};
        auto mul = [](double A[3][3], double B[3][3]) {
            double C[3][3] = {};
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
                for (int k = 0; k < 3; k++) C[i][j] += A[i][k] * B[k][j];
            memcpy(A, C, sizeof(C));
        };
        mul(r.m, Z); mul(r.m, Y); mul(r.m, X);
        return r;
    }
    V3 apply(V3 p) const {
        return {m[0][0]*p.x + m[0][1]*p.y + m[0][2]*p.z + t.x,
                m[1][0]*p.x + m[1][1]*p.y + m[1][2]*p.z + t.y,
                m[2][0]*p.x + m[2][1]*p.y + m[2][2]*p.z + t.z};
    }
    V3 applyDir(V3 p) const {
        return {m[0][0]*p.x + m[0][1]*p.y + m[0][2]*p.z,
                m[1][0]*p.x + m[1][1]*p.y + m[1][2]*p.z,
                m[2][0]*p.x + m[2][1]*p.y + m[2][2]*p.z};
    }
};

struct Col { double r, g, b; };
static Col mixc(Col a, Col b, double t) { return {lerp(a.r,b.r,t), lerp(a.g,b.g,t), lerp(a.b,b.b,t)}; }
static Col mulc(Col a, double s) { return {a.r*s, a.g*s, a.b*s}; }

struct Tri {
    V3 p[3];
    Col col;
    double spec = 0.0;      // specular strength
    bool transparent = false;
    double alpha = 1.0;
    double emissive = 0.0;  // 0..1 unlit fraction
};
static std::vector<Tri> tris;
static void addTri(V3 a, V3 b, V3 c, Col col, double spec = 0, double emissive = 0) {
    tris.push_back({{a, b, c}, col, spec, false, 1.0, emissive});
}
static void addQuad(V3 a, V3 b, V3 c, V3 d, Col col, double spec = 0, double emissive = 0) {
    addTri(a, b, c, col, spec, emissive); addTri(a, c, d, col, spec, emissive);
}
static void addBox(const Mat& M, double sx, double sy, double sz, Col col, double spec = 0, double emissive = 0) {
    double x = sx/2, y = sy/2, z = sz/2;
    V3 c[8] = {{-x,-y,-z},{x,-y,-z},{x,y,-z},{-x,y,-z},{-x,-y,z},{x,-y,z},{x,y,z},{-x,y,z}};
    for (auto& v : c) v = M.apply(v);
    int f[6][4] = {{0,1,2,3},{4,7,6,5},{0,4,5,1},{3,2,6,7},{0,3,7,4},{1,5,6,2}};
    for (auto& q : f) addQuad(c[q[0]], c[q[1]], c[q[2]], c[q[3]], col, spec, emissive);
}
static void addCylinder(const Mat& M, double r1, double r2, double h, int seg, Col col, double spec = 0, bool caps = true) {
    for (int i = 0; i < seg; i++) {
        double a0 = 2*PI*i/seg, a1 = 2*PI*(i+1)/seg;
        V3 b0{cos(a0)*r1, -h/2, sin(a0)*r1}, b1{cos(a1)*r1, -h/2, sin(a1)*r1};
        V3 t0{cos(a0)*r2,  h/2, sin(a0)*r2}, t1{cos(a1)*r2,  h/2, sin(a1)*r2};
        addQuad(M.apply(b0), M.apply(b1), M.apply(t1), M.apply(t0), col, spec);
        if (caps) {
            V3 cb = M.apply({0,-h/2,0}), ct = M.apply({0,h/2,0});
            addTri(cb, M.apply(b1), M.apply(b0), col, spec);
            addTri(ct, M.apply(t0), M.apply(t1), col, spec);
        }
    }
}
static void addSphere(const Mat& M, double r, int seg, int rings, Col col, double emissive = 0) {
    for (int j = 0; j < rings; j++) {
        double p0 = PI*j/rings, p1 = PI*(j+1)/rings;
        for (int i = 0; i < seg; i++) {
            double a0 = 2*PI*i/seg, a1 = 2*PI*(i+1)/seg;
            auto P = [&](double p, double a){ return M.apply({r*sin(p)*cos(a), r*cos(p), r*sin(p)*sin(a)}); };
            addQuad(P(p0,a0), P(p0,a1), P(p1,a1), P(p1,a0), col, 0, emissive);
        }
    }
}
static void addTorus(const Mat& M, double R, double r, int seg, int tube, Col col) {
    for (int i = 0; i < seg; i++) {
        double a0 = 2*PI*i/seg, a1 = 2*PI*(i+1)/seg;
        for (int j = 0; j < tube; j++) {
            double b0 = 2*PI*j/tube, b1 = 2*PI*(j+1)/tube;
            auto P = [&](double a, double b){
                return M.apply({(R + r*cos(b))*cos(a), r*sin(b), (R + r*cos(b))*sin(a)});
            };
            addQuad(P(a0,b0), P(a1,b0), P(a1,b1), P(a0,b1), col);
        }
    }
}
static void addTransparent(V3 a, V3 b, V3 c, Col col, double alpha) {
    tris.push_back({{a, b, c}, col, 0, true, alpha, 1.0});
}
static void addBillboard(V3 centre, double size, Col col, double alpha, V3 right, V3 up) {
    V3 r = right * (size/2), u = up * (size/2);
    V3 a = centre - r - u, b = centre + r - u, c = centre + r + u, d = centre - r + u;
    addTransparent(a, b, c, col, alpha); addTransparent(a, c, d, col, alpha);
}

// ---------- palette ----------
static const Col PAINT{0.72, 0.30, 0.20}, PAINT_D{0.55, 0.22, 0.15}, GLASS{0.16, 0.24, 0.32};
static const Col TYRE{0.10, 0.11, 0.13}, HUB{0.62, 0.66, 0.70}, BUMPER{0.20, 0.22, 0.26};
static const Col FLOOR{0.31, 0.34, 0.39}, FLOOR_D{0.20, 0.22, 0.27}, WALL{0.40, 0.30, 0.24}, WALL_D{0.29, 0.22, 0.18};
static const Col CARD{0.66, 0.16, 0.22}, CARD_S{0.34, 0.09, 0.13}, GOLD{0.92, 0.68, 0.22}, GOLD_L{0.98, 0.80, 0.36};
static const Col BUCKET{0.52, 0.58, 0.64}, BUCKET_D{0.38, 0.43, 0.49};
static const Col LAMPBULB{1.0, 0.78, 0.42}, DAWN{1.0, 0.84, 0.58}, WARN{1.0, 0.16, 0.10};
static const Col DEBTS[4] = {{0.62,0.16,0.14},{0.55,0.13,0.12},{0.48,0.11,0.11},{0.40,0.09,0.10}};

// ---------- timeline helpers ----------
static double debtLevel(double t) { // 0..12 blocks
    double up = smooth(6, 12, t), down = smooth(21, 28, t);
    return 12.0 * up * (1.0 - down);
}
static double cardIn(double t) { return smooth(5.0, 6.6, t) * (1.0 - smooth(13.5, 15.0, t)); }
static double bucketFill(double t) { return smooth(14, 27, t); }
static double lightsOn(double t) {
    if (t < 3.0) return (std::fmod(t, 0.7) < 0.35) ? 1.0 : 0.0; // flicker dying
    if (t < 24.0) return 0.0;
    return smooth(24.0, 24.8, t);
}
static double dawnAmt(double t) { return smooth(33.5, 38.5, t); }

// camera keyframes: pos + look
struct Key { double t; V3 pos, look; };
static const Key KEYS[] = {
    {0.0,  {5.4, 2.1, 6.4},  {0.2, 0.85, 0}},
    {8.0,  {4.3, 1.55, 5.1}, {0.7, 0.8, 0}},
    {16.0, {-5.6, 2.0, 6.4}, {0.2, 0.95, 0}},
    {26.0, {0.2, 2.7, 8.6},  {0.2, 0.9, 0.3}},
    {34.0, {3.6, 1.15, 4.8}, {0.2, 0.8, 0}},
    {40.5, {5.2, 2.2, 6.5},  {0.2, 0.9, 0}},
};
static void cameraAt(double t, V3& pos, V3& look) {
    int n = sizeof(KEYS)/sizeof(KEYS[0]);
    if (t <= KEYS[0].t) { pos = KEYS[0].pos; look = KEYS[0].look; return; }
    if (t >= KEYS[n-1].t) { pos = KEYS[n-1].pos; look = KEYS[n-1].look; return; }
    for (int i = 0; i + 1 < n; i++) {
        if (t >= KEYS[i].t && t <= KEYS[i+1].t) {
            double u = smooth(KEYS[i].t, KEYS[i+1].t, t);
            pos = KEYS[i].pos + (KEYS[i+1].pos - KEYS[i].pos) * u;
            look = KEYS[i].look + (KEYS[i+1].look - KEYS[i].look) * u;
            return;
        }
    }
    pos = KEYS[0].pos; look = KEYS[0].look;
}

// ---------- scene ----------
static void buildScene(double t) {
    tris.clear();
    double dawn = dawnAmt(t);
    double lights = lightsOn(t);
    double drive = smooth(36.5, 40.0, t);       // car rolls slightly at end
    double carX = drive * 0.85;
    double wheelRot = drive * 140.0;            // degrees

    // floor + joints + walls
    {
        Mat M = Mat::ident(); M.t = {0, -0.05, 0.5};
        addBox(M, 20, 0.1, 15, FLOOR);
        for (int i = -2; i <= 2; i++) {
            Mat J = Mat::ident(); J.t = {i * 3.0, 0.012, 0.5};
            addBox(J, 0.07, 0.025, 15, FLOOR_D);
        }
        Mat B = Mat::ident(); B.t = {0, 2.1, -3.4};
        addBox(B, 20, 4.4, 0.3, WALL);
        for (int i = -3; i <= 3; i++) {
            Mat P = Mat::ident(); P.t = {i * 2.6, 2.1, -3.22};
            addBox(P, 0.09, 4.4, 0.06, WALL_D);
        }
        Mat L = Mat::ident(); L.t = {-6.2, 2.1, 0.5};
        addBox(L, 0.3, 4.4, 8.5, WALL_D);
        // skirting glow strip along back wall base
        Mat S = Mat::ident(); S.t = {0, 0.12, -3.2};
        addBox(S, 20, 0.1, 0.05, mulc(WALL, 0.7));
    }

    // garage door on back wall (right of centre), opens with dawn
    {
        double openU = smooth(34.0, 38.0, t);
        // dawn glow plane behind door
        Mat G = Mat::ident(); G.t = {2.9, 1.35, -3.45};
        addBox(G, 3.4, 2.7, 0.06, DAWN, 0, 0.85);
        // slats
        for (int i = 0; i < 4; i++) {
            double y = 0.32 + i * 0.66 + openU * 2.05;
            Mat D = Mat::euler(0, 0, 0); D.t = {2.9, y, -3.28};
            addBox(D, 3.3, 0.6, 0.08, mixc(WALL_D, DAWN, openU * 0.35), 0.05);
        }
        // frame
        Mat F1 = Mat::ident(); F1.t = {1.15, 1.35, -3.24}; addBox(F1, 0.16, 2.9, 0.1, BUMPER);
        Mat F2 = Mat::ident(); F2.t = {4.65, 1.35, -3.24}; addBox(F2, 0.16, 2.9, 0.1, BUMPER);
        Mat F3 = Mat::ident(); F3.t = {2.9, 2.82, -3.24}; addBox(F3, 3.7, 0.18, 0.1, BUMPER);
        // light spill on floor (transparent)
        double spill = openU * (0.10 + 0.16 * dawnAmt(t));
        if (spill > 0.01) {
            V3 a{1.3, 0.02, -3.1}, b{4.5, 0.02, -3.1}, c{5.3, 0.02, 0.6}, d{0.9, 0.02, 0.6};
            tris.push_back({{a, b, c}, DAWN, 0, true, spill, 1.0});
            tris.push_back({{a, c, d}, DAWN, 0, true, spill, 1.0});
        }
    }

    // hanging lamp
    {
        Mat cord = Mat::ident(); cord.t = {0.5, 3.75, 0.6};
        addCylinder(cord, 0.02, 0.02, 1.1, 6, BUMPER);
        Mat bulb = Mat::ident(); bulb.t = {0.5, 3.12, 0.6};
        addSphere(bulb, 0.13, 10, 7, LAMPBULB, 1.0);
        Mat shade = Mat::euler(0, 0, 0); shade.t = {0.5, 3.28, 0.6};
        addCylinder(shade, 0.30, 0.10, 0.18, 12, BUMPER);
    }

    // ---- car ----
    {
        auto carMat = [&](double x, double y, double z, double rx, double ry, double rz) {
            Mat M = Mat::euler(rx, ry, rz); M.t = {x + carX, y, z}; return M;
        };
        // main body
        addBox(carMat(0, 0.74, 0, 0, 0, 0), 4.5, 0.66, 1.72, PAINT, 0.35);
        // lower skirt darker
        addBox(carMat(0, 0.42, 0, 0, 0, 0), 4.54, 0.22, 1.74, PAINT_D, 0.2);
        // hood slope piece (front, +x)
        addBox(carMat(1.72, 1.06, 0, 0, 0, -7), 1.35, 0.16, 1.62, PAINT, 0.35);
        // cabin glass
        addBox(carMat(-0.25, 1.22, 0, 0, 0, 0), 2.05, 0.52, 1.52, GLASS, 0.5);
        // roof
        addBox(carMat(-0.25, 1.52, 0, 0, 0, 0), 1.75, 0.10, 1.56, PAINT, 0.35);
        // windshield slope
        addBox(carMat(0.95, 1.24, 0, 0, 0, -38), 0.85, 0.07, 1.46, GLASS, 0.5);
        // rear window slope
        addBox(carMat(-1.45, 1.24, 0, 0, 0, 34), 0.8, 0.07, 1.46, GLASS, 0.5);
        // bumpers + grille
        addBox(carMat(2.32, 0.62, 0, 0, 0, 0), 0.22, 0.3, 1.7, BUMPER);
        addBox(carMat(-2.32, 0.62, 0, 0, 0, 0), 0.22, 0.3, 1.7, BUMPER);
        addBox(carMat(2.28, 0.88, 0, 0, 0, 0), 0.1, 0.22, 1.1, BUMPER);
        // wheels
        double wz[4] = {-0.92, 0.92, -0.92, 0.92};
        double wx[4] = {1.5, 1.5, -1.5, -1.5};
        for (int i = 0; i < 4; i++) {
            Mat W = Mat::euler(90 + wheelRot * (wx[i] > 0 ? 1 : 1), 0, 0);
            W.t = {wx[i] + carX, 0.43, wz[i]};
            addCylinder(W, 0.43, 0.43, 0.26, 14, TYRE, 0.05);
            Mat H = Mat::euler(90 + wheelRot, 0, 0); H.t = {wx[i] + carX, 0.43, wz[i] + (wz[i] > 0 ? 0.1 : -0.1)};
            addCylinder(H, 0.21, 0.21, 0.1, 10, HUB, 0.3);
        }
        // headlights (emissive when on)
        for (double zz : {-0.55, 0.55}) {
            Mat HL = Mat::euler(0, 0, 0); HL.t = {2.44, 0.88, zz};
            Col hc = mulc(mixc(Col{0.55,0.5,0.4}, LAMPBULB, lights), 0.35 + 0.75 * lights);
            addBox(HL, 0.08, 0.16, 0.34, hc, 0.4, lights * 0.9);
        }
        // taillights
        for (double zz : {-0.58, 0.58}) {
            Mat TL = Mat::ident(); TL.t = {-2.44, 0.9, zz};
            addBox(TL, 0.07, 0.13, 0.36, mixc(Col{0.4,0.08,0.08}, WARN, 0.35 + 0.4 * (t < 8 ? (fractd(t*1.4)<0.5?1:0.2) : 0.3)));
        }
        // dashboard warning light (tiny red quad on windshield base)
        if (t < 9.0) {
            double blink = (fractd(t * 1.6) < 0.55) ? 1.0 : 0.08;
            Mat Wm = Mat::euler(0, 0, -38); Wm.t = {1.0 + carX, 1.30, 0.0};
            // small emissive box sitting on dash line
            addBox(Wm, 0.28, 0.13, 0.36, mulc(WARN, blink), 0, blink);
        }
        // headlight cones (transparent)
        if (lights > 0.02) {
            for (double zz : {-0.55, 0.55}) {
                V3 src{2.48 + carX, 0.88, zz};
                double spread = 0.55, len2 = 3.6;
                V3 tip{src.x + len2, 0.55, zz * 1.7};
                V3 u1{0, spread, 0}, u2{0, 0, spread};
                V3 ring[4] = {tip + u1, tip + u2, tip - u1, tip - u2};
                for (int i = 0; i < 4; i++) {
                    V3 a = src, b = ring[i], c = ring[(i + 1) % 4];
                    tris.push_back({{a, b, c}, LAMPBULB, 0, true, 0.07 * lights, 1.0});
                }
            }
        }
        // hood smoke (billboards, later in render pass need camera axes -> handled via stored centres;
        // approximate with fixed camera-right at build time is wrong, so smoke is drawn as small
        // camera-facing quads computed in the shading pass from a special marker: see smokeSprites.)
        extern std::vector<V3> g_smoke;
        extern std::vector<double> g_smokeA;
        if (t < 12.0) {
            double emit = 1.0 - smooth(8.5, 12.0, t);
            for (int i = 0; i < 13; i++) {
                double age = fractd(t * 0.45 + i * 0.077);
                double h1 = fractd(sin(i * 127.1) * 43758.5);
                V3 c{1.65 + carX + (h1 - 0.5) * 0.5 + age * 0.7, 1.15 + age * 1.5, (h1 - 0.5) * 0.9};
                g_smoke.push_back(c);
                g_smokeA.push_back((1.0 - age) * 0.5 * emit);
            }
        }
        // lamp glow + headlight glow sprites are added in shading pass via markers
        extern std::vector<V3> g_glow;
        extern std::vector<double> g_glowA;
        extern std::vector<double> g_glowS;
        g_glow.push_back({0.5, 3.12, 0.6}); g_glowA.push_back(0.20); g_glowS.push_back(1.5);
        if (lights > 0.02) {
            g_glow.push_back({2.5 + carX, 0.88, 0}); g_glowA.push_back(0.16 * lights); g_glowS.push_back(1.1);
        }
    }

    // ---- giant credit card (appears 5-15 s) ----
    {
        double u = cardIn(t);
        if (u > 0.01) {
            double pop = u; // scale with slight overshoot via smooth already
            Mat C = Mat::euler(6 * sin(t * 0.9), -32 + 10 * sin(t * 0.6), 7);
            C.t = {2.55, 1.78 + 0.12 * sin(t * 1.3), 0.45};
            Mat Cs = C; // bake scale into translations of parts: build card in local units then scale points
            // build via scaled matrix: apply scale by premultiplying local coords manually
            double s = pop * 0.85;
            auto L = [&](V3 p) { return C.apply({p.x * s, p.y * s, p.z * s}); };
            // body as 6 quads (box) manually
            double hx = 0.95, hy = 0.58, hz = 0.035;
            V3 c[8] = {{-hx,-hy,-hz},{hx,-hy,-hz},{hx,hy,-hz},{-hx,hy,-hz},{-hx,-hy,hz},{hx,-hy,hz},{hx,hy,hz},{-hx,hy,hz}};
            for (auto& v : c) v = L(v);
            int f[6][4] = {{0,1,2,3},{4,7,6,5},{0,4,5,1},{3,2,6,7},{0,3,7,4},{1,5,6,2}};
            for (auto& q : f) addQuad(c[q[0]], c[q[1]], c[q[2]], c[q[3]], CARD, 0.25);
            // stripe + chip on front (+z local)
            addQuad(L({-hx, 0.18, hz + 0.006}), L({hx, 0.18, hz + 0.006}), L({hx, 0.38, hz + 0.006}), L({-hx, 0.38, hz + 0.006}), CARD_S, 0.1);
            addQuad(L({-0.62, -0.12, hz + 0.006}), L({-0.28, -0.12, hz + 0.006}), L({-0.28, 0.08, hz + 0.006}), L({-0.62, 0.08, hz + 0.006}), GOLD, 0.5);
            addQuad(L({-0.62, -0.34, hz + 0.006}), L({0.55, -0.34, hz + 0.006}), L({0.55, -0.44, hz + 0.006}), L({-0.62, -0.44, hz + 0.006}), mulc(CARD, 0.75), 0.1);
            (void)Cs;
        }
    }

    // ---- debt tower (left of car) ----
    {
        double lvl = debtLevel(t);
        int whole = (int)std::floor(lvl);
        double frac = lvl - whole;
        for (int i = 0; i < whole; i++) {
            Mat B = Mat::euler(0, (i % 2) * 14 - 7, 0);
            B.t = {-4.15, 0.27 + i * 0.52, -1.25};
            addBox(B, 0.72, 0.48, 0.72, DEBTS[i % 4], 0.08);
        }
        if (frac > 0.02 && whole < 12) {
            Mat B = Mat::euler(0, (whole % 2) * 14 - 7, 0);
            B.t = {-4.15, 0.27 + whole * 0.52, -1.25};
            Mat Bs = B;
            // scale Y of box by frac via custom: shrink height
            double sy = 0.48 * frac;
            Bs.t.y = 0.27 + whole * 0.52 - (0.48 - sy) / 2;
            addBox(Bs, 0.72, sy, 0.72, DEBTS[whole % 4], 0.08);
        }
    }

    // ---- savings bucket + falling coins ----
    {
        Mat Bk = Mat::ident(); Bk.t = {2.7, 0.31, 2.2};
        addCylinder(Bk, 0.34, 0.44, 0.62, 14, BUCKET, 0.25, false);
        Mat Rim = Mat::ident(); Rim.t = {2.7, 0.62, 2.2};
        addTorus(Rim, 0.44, 0.045, 16, 7, BUCKET_D);
        // dark hollow interior disc just below rim
        Mat Inner = Mat::ident(); Inner.t = {2.7, 0.56, 2.2};
        addCylinder(Inner, 0.40, 0.40, 0.03, 14, Col{0.07, 0.08, 0.10});
        // coin pile inside (grows)
        double fill = bucketFill(t);
        int pile = (int)std::floor(fill * 9);
        for (int i = 0; i < pile; i++) {
            double a = i * 2.4, rr = (i % 3) * 0.09;
            Mat Cn = Mat::euler(90, 0, 0);
            Cn.t = {2.7 + cos(a) * rr, 0.60 + i * 0.016, 2.2 + sin(a) * rr};
            addCylinder(Cn, 0.11, 0.11, 0.028, 12, (i % 2 ? GOLD : GOLD_L), 0.45);
        }
        // falling coins (one every ~1.15 s from t=14.5 to 30)
        if (t > 14.5 && t < 30.5) {
            double cyc = (t - 14.5) / 1.15;
            double ph = fractd(cyc);
            if (ph < 0.82) {
                double u = ph / 0.82;
                double y = lerp(2.35, 0.72, u * u * (3 - 2 * u) * 0.4 + u * u * 0.6);
                double xo = 2.7 + sin(cyc * 12.0) * 0.10;
                Mat Cn = Mat::euler(90 + u * 320, 0, 20);
                Cn.t = {xo, y, 2.2};
                addCylinder(Cn, 0.11, 0.11, 0.028, 12, GOLD_L, 0.5);
            }
        }
    }

    // small props: traffic cone + toolbox for garage life
    {
        Mat Cone = Mat::ident(); Cone.t = {-2.7, 0.3, 2.3};
        addCylinder(Cone, 0.30, 0.05, 0.6, 12, Col{0.85, 0.42, 0.12}, 0.1);
        Mat Tb = Mat::euler(0, 18, 0); Tb.t = {-4.7, 0.16, 1.9};
        addBox(Tb, 0.62, 0.3, 0.3, Col{0.62, 0.20, 0.16}, 0.15);
        Mat Handle = Mat::euler(0, 18, 0); Handle.t = {-4.7, 0.38, 1.9};
        addBox(Handle, 0.4, 0.07, 0.08, BUMPER);
    }

    double fadeIn = smooth(0.0, 0.5, t);
    double fadeOut = 1.0 - smooth(39.7, 40.5, t);
    (void)fadeIn; (void)fadeOut; (void)dawn;
}
std::vector<V3> g_smoke;
std::vector<double> g_smokeA;
std::vector<V3> g_glow;
std::vector<double> g_glowA;
std::vector<double> g_glowS;

// ---------- shading / raster ----------
struct Frame { int W, H; std::vector<unsigned char> rgb; std::vector<float> depth; };

static void shadeTriPix(Frame& fr, int x, int y, Col c) {
    size_t i = ((size_t)y * fr.W + x) * 3;
    fr.rgb[i] = (unsigned char)(clampd(c.r, 0, 1) * 255.99);
    fr.rgb[i+1] = (unsigned char)(clampd(c.g, 0, 1) * 255.99);
    fr.rgb[i+2] = (unsigned char)(clampd(c.b, 0, 1) * 255.99);
}

static void renderFrame(double t, int W, int H, Frame& fr) {
    g_smoke.clear(); g_smokeA.clear(); g_glow.clear(); g_glowA.clear(); g_glowS.clear();
    buildScene(t);
    V3 camPos, look;
    cameraAt(t, camPos, look);
    V3 fwd = unit(look - camPos);
    V3 right = unit(cross(fwd, {0, 1, 0}));
    V3 up = cross(right, fwd);
    double fovY = 52.0 * PI / 180.0;
    double focal = (H / 2.0) / std::tan(fovY / 2);
    double dawn = dawnAmt(t);
    Col skyAmb = mixc(Col{0.16, 0.19, 0.28}, Col{0.42, 0.40, 0.38}, dawn);
    Col gndAmb = mixc(Col{0.16, 0.14, 0.13}, Col{0.30, 0.26, 0.20}, dawn);
    Col fogC = mixc(Col{0.05, 0.06, 0.10}, Col{0.55, 0.48, 0.38}, dawn * 0.8);
    V3 lampPos{0.5, 3.12, 0.6};

    struct PTri {
        double sx[3], sy[3], dep[3];
        Col base; double spec; bool transp; double alpha; double emissive;
        V3 normal; V3 centroid; double shade = 1;
    };
    std::vector<PTri> opaque, transp;
    for (auto& tr : tris) {
        V3 centroid = (tr.p[0] + tr.p[1] + tr.p[2]) * (1.0/3.0);
        V3 normal = unit(cross(tr.p[1] - tr.p[0], tr.p[2] - tr.p[0]));
        if (dot(normal, camPos - centroid) < 0) normal = normal * -1.0;
        // per-face lighting
        V3 L = lampPos - centroid;
        double dist = len(L); L = L * (1.0 / dist);
        double ndl = std::max(0.0, dot(normal, L));
        double atten = 1.0 / (1.0 + 0.06 * dist * dist);
        double hemi = 0.5 + 0.5 * normal.y;
        Col amb = mixc(gndAmb, skyAmb, hemi);
        V3 dawnDir = unit(V3{0.45, 0.35, -0.8});
        double dawnNdl = std::max(0.0, dot(normal, dawnDir)) * dawn;
        double specv = 0;
        if (tr.spec > 0) {
            V3 V = unit(camPos - centroid);
            V3 Hv = unit(L + V);
            specv = std::pow(std::max(0.0, dot(normal, Hv)), 28.0) * tr.spec * atten;
        }
        double diff = (0.34 + 1.15 * ndl * atten);
        Col baseCol = tr.col;
        Col lit = {baseCol.r * (amb.r * 2.9 + diff * 1.05) + dawnNdl * dawn * baseCol.r * 0.9 + specv * (0.9 + 0.5*dawn),
                   baseCol.g * (amb.g * 2.9 + diff * 1.0) + dawnNdl * dawn * baseCol.g * 0.85 + specv * (0.85 + 0.4*dawn),
                   baseCol.b * (amb.b * 2.9 + diff * 0.92) + dawnNdl * dawn * baseCol.b * 0.7 + specv * 0.8};
        if (tr.emissive > 0) lit = mixc(lit, mulc(baseCol, 1.6), tr.emissive * 0.9);
        if (tr.transparent) lit = baseCol; // cones/spill use raw colour + alpha
        // camera-space points, then clip against near plane z >= 0.15
        V3 cs[3];
        for (int i = 0; i < 3; i++) {
            V3 d = tr.p[i] - camPos;
            cs[i] = {dot(d, right), dot(d, up), dot(d, fwd)};
        }
        std::vector<V3> poly = {cs[0], cs[1], cs[2]}, clipped;
        for (size_t i = 0; i < poly.size(); i++) {
            V3 cur = poly[i], nxt = poly[(i + 1) % poly.size()];
            bool curIn = cur.z >= 0.15, nxtIn = nxt.z >= 0.15;
            if (curIn) clipped.push_back(cur);
            if (curIn != nxtIn) {
                double u = (0.15 - cur.z) / (nxt.z - cur.z);
                clipped.push_back({lerp(cur.x, nxt.x, u), lerp(cur.y, nxt.y, u), 0.15});
            }
        }
        if (clipped.size() < 3) continue;
        for (size_t k = 1; k + 1 < clipped.size(); k++) {
            PTri p;
            p.base = lit; p.spec = tr.spec; p.transp = tr.transparent; p.alpha = tr.alpha; p.emissive = tr.emissive;
            p.normal = normal; p.centroid = centroid;
            V3 pts[3] = {clipped[0], clipped[k], clipped[k + 1]};
            for (int j = 0; j < 3; j++) {
                p.sx[j] = W/2.0 + focal * pts[j].x / pts[j].z;
                p.sy[j] = H/2.0 - focal * pts[j].y / pts[j].z;
                p.dep[j] = pts[j].z;
            }
            (tr.transparent ? transp : opaque).push_back(p);
        }
    }
    // opaque/transp lists are already split correctly during the build loop above.

    fr.W = W; fr.H = H;
    fr.rgb.assign((size_t)W * H * 3, 0);
    fr.depth.assign((size_t)W * H, 1e9f);
    // background (clear colour by dawn)
    Col bg = mixc(Col{0.05, 0.06, 0.10}, Col{0.45, 0.40, 0.32}, dawn);
    for (int i = 0; i < W * H; i++) {
        fr.rgb[i*3] = bg.r * 255.99; fr.rgb[i*3+1] = bg.g * 255.99; fr.rgb[i*3+2] = bg.b * 255.99;
    }

    auto raster = [&](const PTri& p, bool blend) {
        double minx = std::max(0.0, std::floor(std::min({p.sx[0], p.sx[1], p.sx[2]})));
        double maxx = std::min((double)W - 1, std::ceil(std::max({p.sx[0], p.sx[1], p.sx[2]})));
        double miny = std::max(0.0, std::floor(std::min({p.sy[0], p.sy[1], p.sy[2]})));
        double maxy = std::min((double)H - 1, std::ceil(std::max({p.sy[0], p.sy[1], p.sy[2]})));
        double den = (p.sy[1]-p.sy[2])*(p.sx[0]-p.sx[2]) + (p.sx[2]-p.sx[1])*(p.sy[0]-p.sy[2]);
        if (std::abs(den) < 1e-9) return;
        for (int y = (int)miny; y <= (int)maxy; y++) {
            for (int x = (int)minx; x <= (int)maxx; x++) {
                double px = x + 0.5, py = y + 0.5;
                double w0 = ((p.sy[1]-p.sy[2])*(px-p.sx[2]) + (p.sx[2]-p.sx[1])*(py-p.sy[2])) / den;
                double w1 = ((p.sy[2]-p.sy[0])*(px-p.sx[2]) + (p.sx[0]-p.sx[2])*(py-p.sy[2])) / den;
                double w2 = 1 - w0 - w1;
                if (w0 < -0.001 || w1 < -0.001 || w2 < -0.001) continue;
                double z = 1.0 / (w0/p.dep[0] + w1/p.dep[1] + w2/p.dep[2]);
                size_t idx = (size_t)y * W + x;
                if (z >= fr.depth[idx]) continue;
                Col c = p.base;
                if (!blend) {
                    double fog = 1.0 - std::exp(-0.028 * z);
                    c = mixc(c, fogC, fog * 0.85);
                    // vignette
                    double vx = (x - W/2.0) / (W/2.0), vy = (y - H/2.0) / (H/2.0);
                    double vig = 1.0 - 0.28 * (vx*vx + vy*vy) * 0.5;
                    c = mulc(c, vig);
                    shakeDummy:;
                    shadeTriPix(fr, x, y, c);
                    fr.depth[idx] = (float)z;
                } else {
                    double a = p.alpha;
                    size_t ii = idx * 3;
                    double r = fr.rgb[ii]/255.0, g = fr.rgb[ii+1]/255.0, b = fr.rgb[ii+2]/255.0;
                    r = r * (1-a) + c.r * a; g = g * (1-a) + c.g * a; b = b * (1-a) + c.b * a;
                    fr.rgb[ii] = clampd(r,0,1)*255.99; fr.rgb[ii+1] = clampd(g,0,1)*255.99; fr.rgb[ii+2] = clampd(b,0,1)*255.99;
                }
            }
        }
    };
    for (auto& p : opaque) raster(p, false);
    std::sort(transp.begin(), transp.end(), [](const PTri& a, const PTri& b){
        double za = (a.dep[0]+a.dep[1]+a.dep[2])/3, zb = (b.dep[0]+b.dep[1]+b.dep[2])/3;
        return za > zb;
    });
    for (auto& p : transp) raster(p, true);

    // smoke billboards (camera-facing quads, depth-tested approx via centre depth)
    for (size_t i = 0; i < g_smoke.size(); i++) {
        V3 c = g_smoke[i];
        V3 d = c - camPos;
        double z = dot(d, fwd);
        if (z < 0.3) continue;
        double size = 0.55 + (0.34 / std::max(0.05, g_smokeA[i])) * 0.12;
        // project centre, draw soft disc
        double cx = dot(d, right), cy = dot(d, up);
        double px = W/2.0 + focal * cx / z, py = H/2.0 - focal * cy / z;
        double rad = focal * size / z;
        double alpha = g_smokeA[i];
        int x0 = std::max(0, (int)(px - rad)), x1 = std::min(W-1, (int)(px + rad));
        int y0 = std::max(0, (int)(py - rad)), y1 = std::min(H-1, (int)(py + rad));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            double dx = x - px, dy = y - py;
            double rr = std::sqrt(dx*dx + dy*dy) / rad;
            if (rr > 1) continue;
            size_t idx = (size_t)y * W + x;
            if (z >= fr.depth[idx]) continue;
            double a = alpha * (1 - rr) * (1 - rr);
            size_t ii = idx * 3;
            double cr = 0.62, cg = 0.64, cb = 0.68;
            fr.rgb[ii]   = clampd(fr.rgb[ii]/255.0*(1-a) + cr*a, 0, 1) * 255.99;
            fr.rgb[ii+1] = clampd(fr.rgb[ii+1]/255.0*(1-a) + cg*a, 0, 1) * 255.99;
            fr.rgb[ii+2] = clampd(fr.rgb[ii+2]/255.0*(1-a) + cb*a, 0, 1) * 255.99;
        }
    }
    // glow sprites (additive-ish soft discs)
    for (size_t i = 0; i < g_glow.size(); i++) {
        V3 c = g_glow[i];
        V3 d = c - camPos;
        double z = dot(d, fwd);
        if (z < 0.3) continue;
        double cx = dot(d, right), cy = dot(d, up);
        double px = W/2.0 + focal * cx / z, py = H/2.0 - focal * cy / z;
        double rad = focal * g_glowS[i] / z;
        double alpha = g_glowA[i];
        int x0 = std::max(0, (int)(px - rad)), x1 = std::min(W-1, (int)(px + rad));
        int y0 = std::max(0, (int)(py - rad)), y1 = std::min(H-1, (int)(py + rad));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            double dx = x - px, dy = y - py;
            double rr = std::sqrt(dx*dx + dy*dy) / rad;
            if (rr > 1) continue;
            size_t idx = (size_t)y * W + x;
            double a = alpha * (1 - rr) * (1 - rr) * (1 - rr);
            size_t ii = idx * 3;
            fr.rgb[ii]   = clampd(fr.rgb[ii]/255.0 + 1.0*a, 0, 1) * 255.99;
            fr.rgb[ii+1] = clampd(fr.rgb[ii+1]/255.0 + 0.80*a, 0, 1) * 255.99;
            fr.rgb[ii+2] = clampd(fr.rgb[ii+2]/255.0 + 0.45*a, 0, 1) * 255.99;
        }
    }

    // global fades for clean loop seam
    double fade = smooth(0.0, 0.45, t) * (1.0 - smooth(39.75, 40.5, t));
    fade = std::max(0.0, std::min(1.0, fade));
    if (fade < 0.999) {
        for (size_t i = 0; i < fr.rgb.size(); i++) fr.rgb[i] = (unsigned char)(fr.rgb[i] * fade);
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: scene <frame> [width] [height]\n"); return 1; }
    double frame = std::atof(argv[1]);
    int W = argc > 2 ? std::atoi(argv[2]) : 1024;
    int H = argc > 3 ? std::atoi(argv[3]) : (W * 9 / 16);
    double t = frame / 24.0;
    if (t > 40.5) t = 40.5;
    Frame fr;
    unsigned threads = std::min(8u, std::thread::hardware_concurrency());
    if (threads <= 1) {
        renderFrame(t, W, H, fr);
    } else {
        // renderFrame is not reentrant (global tri list) -> single threaded is intentional;
        // threads variable kept for parity with upstream examples.
        renderFrame(t, W, H, fr);
    }
    std::printf("P6\n%d %d\n255\n", W, H);
    std::fwrite(fr.rgb.data(), 1, fr.rgb.size(), stdout);
    return 0;
}
