// Schwarzschild geodesic renderer.
// Each camera ray is integrated; deflection depends on the viewing angle
// and impact parameter. Units: G = c = 1, Schwarzschild radius rs = 1.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _OPENMP
#include <omp.h>
#endif

struct Vec3 {
    double x, y, z;
    Vec3() : x(0), y(0), z(0) {}
    Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(double s) const { return {x / s, y / s, z / s}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
};

static inline Vec3 operator*(double s, const Vec3& v) { return v * s; }
static inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static inline double len(const Vec3& v) { return std::sqrt(dot(v, v)); }
static inline Vec3 norm(const Vec3& v) {
    double l = len(v);
    return l > 1e-12 ? v / l : Vec3(0, 0, 1);
}
static inline Vec3 mix(const Vec3& a, const Vec3& b, double t) { return a * (1 - t) + b * t; }
static inline double mix(double a, double b, double t) { return a * (1 - t) + b * t; }
static inline Vec3 mul(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
static inline double clamp(double x, double a, double b) { return std::max(a, std::min(b, x)); }
static inline double saturate(double x) { return clamp(x, 0, 1); }
static inline double smoothstep(double a, double b, double x) {
    double t = saturate((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}

static inline uint32_t hash_u32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
static inline double hash3(int x, int y, int z) {
    uint32_t h = hash_u32(uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 1274126177u);
    return (h & 0xffffff) / double(0x1000000);
}
static inline double noise3(double x, double y, double z) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y), iz = (int)std::floor(z);
    double fx = x - ix, fy = y - iy, fz = z - iz;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    double n000 = hash3(ix, iy, iz), n100 = hash3(ix + 1, iy, iz);
    double n010 = hash3(ix, iy + 1, iz), n110 = hash3(ix + 1, iy + 1, iz);
    double n001 = hash3(ix, iy, iz + 1), n101 = hash3(ix + 1, iy, iz + 1);
    double n011 = hash3(ix, iy + 1, iz + 1), n111 = hash3(ix + 1, iy + 1, iz + 1);
    double nx00 = n000 + (n100 - n000) * fx, nx10 = n010 + (n110 - n010) * fx;
    double nx01 = n001 + (n101 - n001) * fx, nx11 = n011 + (n111 - n011) * fx;
    double nxy0 = nx00 + (nx10 - nx00) * fy, nxy1 = nx01 + (nx11 - nx01) * fy;
    return nxy0 + (nxy1 - nxy0) * fz;
}
static inline double fbm(double x, double y, double z) {
    double a = 0.5, s = 0, n = 0;
    for (int i = 0; i < 5; ++i) {
        s += a * noise3(x, y, z);
        n += a;
        x = x * 2.03 + 17.1;
        y = y * 2.03 + 9.2;
        z = z * 2.03 + 3.7;
        a *= 0.5;
    }
    return s / n;
}

struct Tri {
    Vec3 a, b, c;
    Vec3 n;
    Vec3 albedo;
    double emit;
};

struct Scene {
    std::vector<Tri> tris;
    Vec3 sun;
    Vec3 ship_center;
    double ship_radius = 0;
};

static void add_tri(Scene& s, Vec3 a, Vec3 b, Vec3 c, Vec3 albedo, double emit) {
    Tri t;
    t.a = a;
    t.b = b;
    t.c = c;
    t.n = norm(cross(b - a, c - a));
    t.albedo = albedo;
    t.emit = emit;
    s.tris.push_back(t);
}

static void add_box(Scene& s, Vec3 center, Vec3 axis_x, Vec3 axis_y, Vec3 axis_z, Vec3 half, Vec3 albedo, double emit) {
    Vec3 p[8];
    int i = 0;
    for (int z = -1; z <= 1; z += 2)
        for (int y = -1; y <= 1; y += 2)
            for (int x = -1; x <= 1; x += 2)
                p[i++] = center + axis_x * (half.x * x) + axis_y * (half.y * y) + axis_z * (half.z * z);
    auto quad = [&](int i0, int i1, int i2, int i3) {
        add_tri(s, p[i0], p[i1], p[i2], albedo, emit);
        add_tri(s, p[i0], p[i2], p[i3], albedo, emit);
    };
    // indices: x + 2*y + 4*z, with -1 -> 0, +1 -> 1
    quad(0, 2, 3, 1); // z-
    quad(4, 5, 7, 6); // z+
    quad(0, 1, 5, 4); // y-
    quad(2, 6, 7, 3); // y+
    quad(0, 4, 6, 2); // x-
    quad(1, 3, 7, 5); // x+
}

// Original ring survey vessel: twelve modules, not a film asset.
static void build_ship(Scene& s, double time) {
    const int modules = 12;
    const double ring_r = 0.78;
    const double spin = time * 0.35;
    Vec3 ship_pos(10.8, -7.4, 1.55);
    // Drift slowly along the orbit.
    double orbit = -0.18 + time * 0.012;
    ship_pos.x = 12.4 * std::cos(orbit) - 2.2;
    ship_pos.y = 12.4 * std::sin(orbit) - 6.2;
    ship_pos.z = 1.35 + 0.15 * std::sin(time * 0.2);

    Vec3 radial_hint = norm(Vec3(-ship_pos.y, ship_pos.x, 0.15));
    Vec3 up(0.15, 0.05, 1.0);
    Vec3 axis_z = norm(cross(radial_hint, up));
    Vec3 axis_x = norm(cross(axis_z, Vec3(0, 0, 1)));
    // Rebuild a stable frame.
    axis_z = norm(cross(axis_x, Vec3(0.05, 0.0, 1.0)));
    Vec3 axis_y = norm(cross(axis_z, axis_x));

    Vec3 hull(0.78, 0.80, 0.84);
    Vec3 hull_dark(0.42, 0.45, 0.50);
    Vec3 warm(1.0, 0.72, 0.38);

    for (int i = 0; i < modules; ++i) {
        double a = spin + i * (2.0 * M_PI / modules);
        double ca = std::cos(a), sa = std::sin(a);
        Vec3 radial = axis_x * ca + axis_y * sa;
        Vec3 tangent = axis_y * ca - axis_x * sa;
        Vec3 center = ship_pos + radial * ring_r;
        add_box(s, center, tangent, radial, axis_z, Vec3(0.145, 0.055, 0.048), hull, 0.0);
        // Window strip
        add_box(s, center + axis_z * 0.050, tangent, radial, axis_z, Vec3(0.09, 0.028, 0.006), warm, 2.4);
        // Docking node
        if (i % 3 == 0) {
            add_box(s, ship_pos + radial * (ring_r - 0.16), tangent, radial, axis_z, Vec3(0.03, 0.12, 0.03), hull_dark, 0.0);
        }
    }
    // Hub and spine
    add_box(s, ship_pos, axis_x, axis_y, axis_z, Vec3(0.07, 0.07, 0.16), hull_dark, 0.0);
    add_box(s, ship_pos + axis_z * 0.22, axis_x, axis_y, axis_z, Vec3(0.035, 0.035, 0.08), hull, 0.0);
    // Running lights
    add_box(s, ship_pos + axis_z * 0.31, axis_x, axis_y, axis_z, Vec3(0.012, 0.012, 0.012), Vec3(0.4, 0.75, 1.0), 6.0);

    s.ship_center = ship_pos;
    s.ship_radius = ring_r + 0.28;
}

static bool segment_hits_sphere(const Vec3& orig, const Vec3& dir, double tmax, const Vec3& center, double radius) {
    Vec3 oc = orig - center;
    double b = dot(oc, dir);
    double c = dot(oc, oc) - radius * radius;
    if (c > 0 && b > 0) return false;
    double disc = b * b - c;
    if (disc < 0) return false;
    double t = -b - std::sqrt(disc);
    if (t < 0) t = -b + std::sqrt(disc);
    return t >= -radius && t <= tmax + radius;
}

static bool hit_tri(const Tri& t, const Vec3& orig, const Vec3& dir, double tmin, double tmax, double& t_hit, Vec3& n_hit) {
    Vec3 e1 = t.b - t.a;
    Vec3 e2 = t.c - t.a;
    Vec3 p = cross(dir, e2);
    double det = dot(e1, p);
    if (std::fabs(det) < 1e-10) return false;
    double inv = 1.0 / det;
    Vec3 tv = orig - t.a;
    double u = dot(tv, p) * inv;
    if (u < 0 || u > 1) return false;
    Vec3 q = cross(tv, e1);
    double v = dot(dir, q) * inv;
    if (v < 0 || u + v > 1) return false;
    double tt = dot(e2, q) * inv;
    if (tt < tmin || tt > tmax) return false;
    t_hit = tt;
    n_hit = t.n;
    if (dot(n_hit, dir) > 0) n_hit = -n_hit;
    return true;
}

static bool hit_ship(const Scene& sc, const Vec3& orig, const Vec3& dir, double tmax, double& t_hit, const Tri*& tri, Vec3& n_hit) {
    bool hit = false;
    double best = tmax;
    for (const Tri& t : sc.tris) {
        double th;
        Vec3 nh;
        if (hit_tri(t, orig, dir, 1e-4, best, th, nh)) {
            best = th;
            t_hit = th;
            tri = &t;
            n_hit = nh;
            hit = true;
        }
    }
    return hit;
}

static Vec3 blackbody(double t) {
    // t in 0..1, cool orange to white-gold.
    t = saturate(t);
    Vec3 cool(0.85, 0.22, 0.04);
    Vec3 mid(1.0, 0.55, 0.16);
    Vec3 hot(1.0, 0.86, 0.62);
    Vec3 white(1.0, 0.96, 0.90);
    if (t < 0.35) return mix(cool, mid, t / 0.35);
    if (t < 0.7) return mix(mid, hot, (t - 0.35) / 0.35);
    return mix(hot, white, (t - 0.7) / 0.3);
}

static Vec3 starfield(const Vec3& dir) {
    Vec3 d = norm(dir);
    double band = std::exp(-std::pow(d.z * 2.4, 2.0));
    double neb = fbm(d.x * 3.0, d.y * 3.0, d.z * 3.0);
    Vec3 col = Vec3(0.004, 0.005, 0.012) + Vec3(0.03, 0.025, 0.05) * band * (0.35 + 0.65 * neb);
    col = col + Vec3(0.04, 0.02, 0.015) * band * std::pow(neb, 3.0);

    // Cube-face cells keep stars round in every direction. Lensing then
    // stretches only the stars whose rays pass close to the hole.
    Vec3 ad(std::fabs(d.x), std::fabs(d.y), std::fabs(d.z));
    int face;
    double fu, fv, axis;
    if (ad.x >= ad.y && ad.x >= ad.z) {
        face = d.x > 0 ? 0 : 1;
        axis = ad.x;
        fu = d.y / axis;
        fv = d.z / axis;
    } else if (ad.y >= ad.z) {
        face = d.y > 0 ? 2 : 3;
        axis = ad.y;
        fu = d.x / axis;
        fv = d.z / axis;
    } else {
        face = d.z > 0 ? 4 : 5;
        axis = ad.z;
        fu = d.x / axis;
        fv = d.y / axis;
    }
    const double dens = 36.0;
    int su = (int)std::floor((fu * 0.5 + 0.5) * dens);
    int sv = (int)std::floor((fv * 0.5 + 0.5) * dens);
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            int cx = su + ox, cy = sv + oy;
            if (cx < 0 || cy < 0 || cx >= (int)dens || cy >= (int)dens) continue;
            double h = hash3(cx, cy, face * 17 + 5);
            if (h < 0.935) continue;
            double jx = hash3(cx, cy, face * 17 + 1);
            double jy = hash3(cx, cy, face * 17 + 2);
            double pu = ((cx + jx) / dens) * 2.0 - 1.0;
            double pv = ((cy + jy) / dens) * 2.0 - 1.0;
            Vec3 sd;
            if (face == 0) sd = norm(Vec3(1, pu, pv));
            else if (face == 1) sd = norm(Vec3(-1, pu, pv));
            else if (face == 2) sd = norm(Vec3(pu, 1, pv));
            else if (face == 3) sd = norm(Vec3(pu, -1, pv));
            else if (face == 4) sd = norm(Vec3(pu, pv, 1));
            else sd = norm(Vec3(pu, pv, -1));
            double cosang = clamp(dot(d, sd), -1, 1);
            double ang = std::acos(cosang);
            double bright = std::pow((h - 0.935) / 0.065, 3.2);
            double radius = 0.00085 + 0.0021 * bright;
            double glow = std::exp(-ang * ang / (radius * radius));
            if (glow < 0.008) continue;
            double temp = hash3(cx, cy, face * 17 + 9);
            Vec3 scol = mix(Vec3(0.70, 0.80, 1.0), Vec3(1.0, 0.88, 0.68), temp);
            col = col + scol * glow * (1.1 + 5.2 * bright);
        }
    }
    return col;
}

struct Camera {
    Vec3 pos, target, up;
    double fov_deg;
};

static Camera camera_at(double t) {
    // Continuous path. Viewing angle changes every shot, and the ring ship
    // stays in frame so its silhouette can cross the lensed disk.
    struct Key {
        double t;
        Vec3 pos, look;
        double fov;
    };
    static const Key keys[] = {
        {0.0, Vec3(1.2, -33.0, 7.2), Vec3(2.0, -2.4, 0.5), 36.0},
        {6.0, Vec3(7.5, -26.5, 5.4), Vec3(2.6, -2.2, 0.4), 34.0},
        {12.0, Vec3(14.0, -19.5, 3.4), Vec3(3.4, -2.6, 0.35), 33.0},
        {18.0, Vec3(16.5, -14.0, 1.7), Vec3(2.4, -1.8, 0.2), 31.0},
        {24.0, Vec3(11.5, -15.5, 3.0), Vec3(1.6, -1.4, 0.25), 32.0},
        {30.0, Vec3(3.5, -29.0, 8.2), Vec3(1.8, -2.2, 0.55), 35.0},
    };
    const int n = int(sizeof(keys) / sizeof(keys[0]));
    Camera c;
    c.up = Vec3(0, 0, 1);
    if (t <= keys[0].t) {
        c.pos = keys[0].pos;
        c.target = keys[0].look;
        c.fov_deg = keys[0].fov;
        return c;
    }
    if (t >= keys[n - 1].t) {
        c.pos = keys[n - 1].pos;
        c.target = keys[n - 1].look;
        c.fov_deg = keys[n - 1].fov;
        return c;
    }
    int i = 0;
    while (i + 1 < n && keys[i + 1].t < t) ++i;
    double u = smoothstep(keys[i].t, keys[i + 1].t, t);
    c.pos = mix(keys[i].pos, keys[i + 1].pos, u);
    c.target = mix(keys[i].look, keys[i + 1].look, u);
    c.fov_deg = mix(keys[i].fov, keys[i + 1].fov, u);
    return c;
}

static Vec3 shade_ship(const Tri& tri, const Vec3& n, const Vec3& p, const Vec3& view, const Scene& sc) {
    Vec3 l = norm(sc.sun);
    double ndl = saturate(dot(n, l));
    double ndv = saturate(dot(n, -view));
    Vec3 h = norm(l - view);
    double spec = std::pow(saturate(dot(n, h)), 48.0);
    // Warm bounce from the disk.
    double disk = saturate(-p.z * 0.05 + 0.35) * saturate(0.4 - n.z * 0.2 + 0.4);
    Vec3 col = tri.albedo * (0.08 + 0.92 * ndl) + Vec3(1.0, 0.55, 0.22) * disk * 0.35;
    col = col + Vec3(1, 1, 1) * spec * 0.35;
    col = col + tri.albedo * tri.emit;
    // Mild rim
    col = col + Vec3(0.4, 0.55, 0.8) * std::pow(1.0 - ndv, 3.0) * 0.15;
    return col;
}

static Vec3 disk_emit(const Vec3& hit, const Vec3& ray_dir, double time) {
    double r = std::sqrt(hit.x * hit.x + hit.y * hit.y);
    const double r_in = 2.35;
    const double r_out = 13.5;
    if (r < r_in || r > r_out) return Vec3(0, 0, 0);

    double ang = std::atan2(hit.y, hit.x);
    // Differential rotation: inner disk orbits faster.
    double omega = 0.55 / std::pow(r, 1.5);
    double spun = ang - time * omega * 2.4;
    double turb = fbm(std::cos(spun) * r * 0.55, std::sin(spun) * r * 0.55, time * 0.15 + r * 0.08);
    double fil = fbm(std::cos(spun * 2.0) * r * 1.3, std::sin(spun * 2.0) * r * 1.3, 4.0 + time * 0.2);
    double dens = smoothstep(r_in, r_in + 0.55, r) * (1.0 - smoothstep(r_out - 2.6, r_out, r));
    dens *= 0.62 + 0.48 * turb;
    dens *= 0.82 + 0.28 * fil;

    // Temperature falls with radius. Inner edge is hotter.
    double temp = std::pow(r_in / r, 0.75);
    temp *= 0.75 + 0.45 * turb;

    // Keplerian speed, M = rs/2 = 0.5
    double beta = std::sqrt(0.5 / r);
    beta = std::min(beta, 0.72);
    Vec3 vel = norm(Vec3(-hit.y, hit.x, 0)) * beta;
    Vec3 to_obs = norm(-ray_dir);
    double gamma = 1.0 / std::sqrt(std::max(1e-4, 1.0 - beta * beta));
    double doppler = 1.0 / (gamma * (1.0 - dot(vel, to_obs)));
    double grav = std::sqrt(std::max(0.05, 1.0 - 1.0 / r));
    double shift = doppler * grav;

    Vec3 col = blackbody(temp);
    // Relativistic beaming and redshift recolor.
    double boost = std::pow(clamp(shift, 0.15, 3.5), 3.0);
    col = col * dens * boost * 2.8;
    if (shift > 1.05) col = mix(col, mul(col, Vec3(0.75, 0.85, 1.15)), saturate((shift - 1.05) * 1.4));
    if (shift < 0.95) col = mix(col, mul(col, Vec3(1.2, 0.7, 0.4)), saturate((0.95 - shift) * 1.6));
    return col;
}

static Vec3 trace(const Scene& sc, Vec3 pos, Vec3 dir, double time) {
    dir = norm(dir);
    Vec3 radiance(0, 0, 0);
    double throughput = 1.0;
    const double r_escape = 80.0;
    const int max_steps = 900;
    int disk_hits = 0;

    for (int step = 0; step < max_steps; ++step) {
        double r = len(pos);
        if (r < 1.02) {
            return radiance; // captured
        }
        if (r > r_escape && dot(pos, dir) > 0) {
            radiance = radiance + starfield(norm(dir)) * throughput;
            return radiance;
        }

        // Adaptive step: fine near the photon sphere, coarser far away.
        double dt = clamp(0.08 * r, 0.02, 0.9);
        if (r < 6.0) dt = clamp(0.03 * r, 0.01, 0.12);
        if (r < 2.2) dt = 0.018;

        Vec3 prev = pos;
        Vec3 prev_dir = dir;
        // Cartesian null geodesic. Velocity is not renormalized: the
        // conserved angular momentum is what bends the path.
        Vec3 h = cross(pos, dir);
        double h2 = dot(h, h);
        double r2 = dot(pos, pos);
        double rr = std::sqrt(r2);
        double r5 = r2 * r2 * rr;
        Vec3 acc = pos * (-1.5 * h2 / std::max(r5, 1e-8));
        dir = dir + acc * dt;
        pos = pos + dir * dt;

        Vec3 step_vec = pos - prev;
        double step_len = len(step_vec);
        Vec3 step_dir = step_len > 1e-12 ? step_vec / step_len : norm(prev_dir);

        // Ship intersection along this short segment. Curvature inside one step is tiny.
        double t_hit;
        const Tri* tri = nullptr;
        Vec3 n_hit;
        if (segment_hits_sphere(prev, step_dir, step_len, sc.ship_center, sc.ship_radius) &&
            hit_ship(sc, prev, step_dir, step_len, t_hit, tri, n_hit)) {
            Vec3 p = prev + step_dir * t_hit;
            radiance = radiance + shade_ship(*tri, n_hit, p, step_dir, sc) * throughput;
            return radiance;
        }

        // Equatorial disk crossing.
        if ((prev.z > 0 && pos.z <= 0) || (prev.z < 0 && pos.z >= 0)) {
            double dz = pos.z - prev.z;
            double u = std::fabs(dz) > 1e-9 ? (-prev.z / dz) : 0;
            u = saturate(u);
            Vec3 hit = mix(prev, pos, u);
            Vec3 emit = disk_emit(hit, step_dir, time);
            double lum = emit.x + emit.y + emit.z;
            if (lum > 1e-4) {
                double alpha = clamp(0.72 + 0.22 * saturate(lum * 0.35), 0.55, 0.96);
                radiance = radiance + emit * throughput * alpha;
                throughput *= (1.0 - alpha);
                disk_hits++;
                if (throughput < 0.03 || disk_hits >= 3) return radiance;
            }
        }
    }
    radiance = radiance + starfield(norm(dir)) * throughput;
    return radiance;
}

static Vec3 tonemap(Vec3 c) {
    // Filmic curve
    auto f = [](double x) {
        x = std::max(0.0, x);
        double a = 2.51, b = 0.03, cc = 2.43, d = 0.59, e = 0.14;
        return saturate((x * (a * x + b)) / (x * (cc * x + d) + e));
    };
    c.x = f(c.x);
    c.y = f(c.y);
    c.z = f(c.z);
    // slight contrast
    c.x = std::pow(c.x, 0.95);
    c.y = std::pow(c.y, 0.95);
    c.z = std::pow(c.z, 0.95);
    return c;
}

int main(int argc, char** argv) {
    int w = 1280, h = 720;
    int frame = 0;
    int frames = 1;
    double fps = 24.0;
    const char* out_path = "/tmp/gargantua/frame.ppm";
    bool raw = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "-w") && i + 1 < argc) w = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-h") && i + 1 < argc) h = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-f") && i + 1 < argc) frame = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-n") && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-o") && i + 1 < argc) out_path = argv[++i];
        else if (!std::strcmp(argv[i], "--raw")) raw = true;
    }

    double time = frame / fps;
    Scene sc;
    sc.sun = norm(Vec3(-0.45, -0.7, 0.55));
    build_ship(sc, time);
    Camera cam = camera_at(time);

    Vec3 forward = norm(cam.target - cam.pos);
    Vec3 right = norm(cross(forward, cam.up));
    Vec3 up = norm(cross(right, forward));
    double aspect = double(w) / double(h);
    double tan_half = std::tan(cam.fov_deg * M_PI / 180.0 * 0.5);

    std::vector<Vec3> hdr(size_t(w) * h);
#ifdef _OPENMP
#pragma omp parallel for schedule(dynamic, 4)
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            // 2x2 rotated grid supersample for star stability.
            Vec3 acc(0, 0, 0);
            const double ox[2] = {0.25, 0.75};
            const double oy[2] = {0.25, 0.75};
            int samples = 1;
            if (samples == 1) {
                double u = (2.0 * (x + 0.5) / w - 1.0) * aspect * tan_half;
                double v = (1.0 - 2.0 * (y + 0.5) / h) * tan_half;
                Vec3 dir = norm(forward + right * u + up * v);
                acc = trace(sc, cam.pos, dir, time);
            } else {
                for (int sy = 0; sy < 2; ++sy) {
                    for (int sx = 0; sx < 2; ++sx) {
                        double u = (2.0 * (x + ox[sx]) / w - 1.0) * aspect * tan_half;
                        double v = (1.0 - 2.0 * (y + oy[sy]) / h) * tan_half;
                        Vec3 dir = norm(forward + right * u + up * v);
                        acc = acc + trace(sc, cam.pos, dir, time);
                    }
                }
                acc = acc * 0.25;
            }
            hdr[size_t(y) * w + x] = acc;
        }
    }

    // Cheap bloom from bright disk pixels.
    std::vector<Vec3> bloom(hdr.size(), Vec3());
    const int radius = std::max(2, w / 480);
    // Separable box blur on a thresholded copy, downsampled by reading neighbors sparsely.
#ifdef _OPENMP
#pragma omp parallel for
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Vec3 sum(0, 0, 0);
            double wsum = 0;
            for (int ky = -radius; ky <= radius; ky += std::max(1, radius / 2)) {
                int yy = y + ky;
                if (yy < 0 || yy >= h) continue;
                for (int kx = -radius; kx <= radius; kx += std::max(1, radius / 2)) {
                    int xx = x + kx;
                    if (xx < 0 || xx >= w) continue;
                    Vec3 c = hdr[size_t(yy) * w + xx];
                    double lum = c.x * 0.3 + c.y * 0.5 + c.z * 0.2;
                    if (lum > 1.1) {
                        double wt = 1.0 / (1.0 + kx * kx + ky * ky);
                        sum = sum + c * wt;
                        wsum += wt;
                    }
                }
            }
            if (wsum > 0) bloom[size_t(y) * w + x] = sum / wsum;
        }
    }

    std::vector<uint8_t> img(size_t(w) * h * 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Vec3 c = hdr[size_t(y) * w + x] + bloom[size_t(y) * w + x] * 0.18;
            // vignette
            double nx = (x + 0.5) / w * 2 - 1;
            double ny = (y + 0.5) / h * 2 - 1;
            double vig = 1.0 - 0.28 * saturate(nx * nx * 0.7 + ny * ny);
            c = tonemap(c * vig);
            size_t i = (size_t(y) * w + x) * 3;
            img[i] = (uint8_t)std::lround(saturate(c.x) * 255);
            img[i + 1] = (uint8_t)std::lround(saturate(c.y) * 255);
            img[i + 2] = (uint8_t)std::lround(saturate(c.z) * 255);
        }
    }

    if (raw) {
        FILE* fp = std::fopen(out_path, "wb");
        if (!fp) return 1;
        std::fwrite(img.data(), 1, img.size(), fp);
        std::fclose(fp);
    } else {
        FILE* fp = std::fopen(out_path, "wb");
        if (!fp) return 1;
        std::fprintf(fp, "P6\n%d %d\n255\n", w, h);
        std::fwrite(img.data(), 1, img.size(), fp);
        std::fclose(fp);
    }
    std::fprintf(stderr, "wrote %s frame %d t=%.3f\n", out_path, frame, time);
    (void)frames;
    return 0;
}
