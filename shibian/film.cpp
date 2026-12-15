#include "film.hpp"

// 《聊斋志异·尸变》偏房灰盒。米，Y 朝上。
// 房间 X[-3,3] Z[0,4.5] Y[0,3.2]。三段各 360 帧 / 24fps / 1280×720。
// 分镜表里的机位若会穿进人体或背对木门，会沿原方向退到房间内仍能看清动作的位置。
// 画面右方向是世界上方向 × 视线前方向。朝 +Z 看时，纸帘（X=-2.2）在画面左侧，木门（X=+2.8）在画面右侧。
namespace {

constexpr C WALL = 0xEAE6DF;
constexpr C FLOOR = 0xE4E0D8;
constexpr C BRICK = 0x8C4A38;
constexpr C BRICK_TOP = 0xA45A42;
constexpr C CURTAIN = 0xF3EFE6;
constexpr C LAMP = 0xF4A524;
constexpr C GOLD = 0xD9B45B;
constexpr C GOWN = 0x6E2434;
constexpr C SOCK = 0xF7F7F4;
constexpr C BAND = 0xFBFBF8;
constexpr C HERO = 0x4A6B82;
constexpr C MARK = 0x2F74FF;
constexpr C SKIN = 0xE6C4A6;
constexpr C FOOT = 0xE8BC98;
constexpr C HAIR = 0x3A2C24;
constexpr C FACE = 0xD2B090;
constexpr C DEAD = 0x8AA0A6;
constexpr C QUILT = 0x1A6A72;
constexpr C QUILT_DIM = 0x4E625C;
constexpr C SHOE = 0x241C18;
constexpr C DOORC = 0x6B4228;
constexpr C FRAMEC = 0x4A2E1C;
constexpr C BOLT = 0xFFE14A;
constexpr C BUNDLE = 0x6E5438;
constexpr C MOON = 0x3A5A78;

constexpr C ink(C paint) { return 0x1000000u | paint; }
constexpr double SLEEP_X[4] = {-0.8, -0.1, 0.6, 1.3};
constexpr double DEATH_T[3] = {11.0, 14.4, 18.2};

struct Key { double t, x, y, z, yaw, lean, recline, head; };

Key lerpKey(const Key* k, int n, double t) {
    if (t <= k[0].t) return k[0];
    if (t >= k[n - 1].t) return k[n - 1];
    int i = 0;
    while (i + 1 < n && k[i + 1].t < t) ++i;
    double u = (t - k[i].t) / (k[i + 1].t - k[i].t);
    double e = u * u * (3 - 2 * u);
    const Key &a = k[i], &b = k[i + 1];
    return {t, mix(a.x, b.x, e), mix(a.y, b.y, e), mix(a.z, b.z, e),
            mix(a.yaw, b.yaw, e), mix(a.lean, b.lean, e),
            mix(a.recline, b.recline, e), mix(a.head, b.head, e)};
}

double pulse(double t, double c, double w = 0.30) {
    double a = std::abs(t - c) / w;
    return a >= 1 ? 0 : 1 - a;
}

double curtainOpen(double t) {
    double emerge = smooth(3.30, 4.55, t) * (1.0 - smooth(6.55, 7.6, t));
    double back = smooth(27.7, 28.55, t) * (1.0 - smooth(29.3, 30.05, t));
    return std::min(1.0, emerge + back);
}

void humanoid(Scene& s, V hip, double yaw, double lean, double recline, double headPitch,
              double swing, double strafe, double scale, double kick,
              C cloth, C skin, C footCol, bool hero, bool eyesOpen, double look,
              bool bundle, double armRaise, bool corpse) {
    Frame root{{hip}, ry(yaw) * rx(recline)};
    Frame upper = root.at({0, 0.02 * scale, 0}, rx(lean));
    s.box(upper, {0, 0.22 * scale, 0}, {0.28 * scale, 0.42 * scale, 0.16 * scale}, cloth);
    Frame head = upper.at({0, 0.46 * scale, 0.02 * scale}, rx(headPitch));
    s.box(head, {0, 0.10 * scale, 0}, {0.16 * scale, 0.18 * scale, 0.15 * scale}, corpse ? GOLD : HAIR);
    s.box(head, {0, 0.04 * scale, 0.06 * scale}, {0.13 * scale, 0.11 * scale, 0.05 * scale}, corpse ? GOLD : skin);
    if (hero)
        s.box(head, {0, 0.20 * scale, 0}, {0.10 * scale, 0.045 * scale, 0.10 * scale}, MARK);
    if (corpse) {
        s.box(head, {0, 0.12 * scale, 0.01 * scale}, {0.18 * scale, 0.04 * scale, 0.16 * scale}, BAND);
        s.box(head, {0, 0.05 * scale, 0.075 * scale}, {0.15 * scale, 0.035 * scale, 0.035 * scale}, BAND);
    }
    if (eyesOpen) {
        s.box(head, {-0.035 * scale, 0.045 * scale, 0.085 * scale}, {0.038 * scale, 0.026 * scale, 0.016 * scale}, 0xF7F7F4);
        s.box(head, {0.035 * scale, 0.045 * scale, 0.085 * scale}, {0.038 * scale, 0.026 * scale, 0.016 * scale}, 0xF7F7F4);
        double px = look * 0.012 * scale;
        s.box(head, {-0.035 * scale + px, 0.045 * scale, 0.094 * scale}, {0.016 * scale, 0.016 * scale, 0.01 * scale}, 0x161616);
        s.box(head, {0.035 * scale + px, 0.045 * scale, 0.094 * scale}, {0.016 * scale, 0.016 * scale, 0.01 * scale}, 0x161616);
    } else {
        s.box(head, {0, 0.04 * scale, 0.085 * scale}, {0.11 * scale, 0.012 * scale, 0.012 * scale}, 0x2A221C);
    }
    for (int side : {-1, 1}) {
        double raise = armRaise;
        if (bundle && side < 0) raise = 0.72;
        Frame arm = upper.at({side * 0.16 * scale, 0.36 * scale, 0}, rx(-raise));
        s.box(arm, {0, -0.14 * scale, 0}, {0.06 * scale, 0.26 * scale, 0.06 * scale}, cloth);
        s.box(arm, {0, -0.32 * scale, 0}, {0.055 * scale, 0.22 * scale, 0.055 * scale}, cloth);
        s.box(arm, {0, -0.45 * scale, 0}, {0.055 * scale, 0.07 * scale, 0.06 * scale}, skin);
        if (bundle && side < 0)
            s.box(arm, {-0.05 * scale, -0.30 * scale, 0.10 * scale}, {0.16 * scale, 0.13 * scale, 0.18 * scale}, BUNDLE);
    }
    for (int side : {-1, 1}) {
        double roll = strafe * side;
        if (side < 0) roll -= kick;
        Frame thigh = root.at({side * 0.07 * scale, -0.02 * scale, 0}, rz(roll) * rx(swing * side));
        s.box(thigh, {0, -0.20 * scale, 0}, {0.09 * scale, 0.40 * scale, 0.10 * scale}, cloth);
        s.box(thigh, {0, -0.44 * scale, 0}, {0.08 * scale, 0.40 * scale, 0.09 * scale}, cloth);
        s.box(thigh, {0, -0.66 * scale, 0.04 * scale}, {0.08 * scale, 0.055 * scale, 0.18 * scale}, footCol);
    }
}

V mouthOf(const Key& k) {
    Frame root{{k.x, k.y, k.z}, ry(k.yaw) * rx(k.recline)};
    Frame upper = root.at({0, 0.02, 0}, rx(k.lean));
    Frame head = upper.at({0, 0.46, 0.02}, rx(k.head));
    return head({0, 0.0, 0.10});
}

void puff(Scene& s, V mouth, V target, double amount) {
    if (amount <= 0.04) return;
    s.group = FX;
    for (int i = 1; i <= 5; ++i) {
        double u = i / 5.0;
        V p = mix(mouth, target, u);
        double w = (0.03 + 0.06 * u) * amount;
        s.ball({}, p, {w, w * 0.55, w}, 0xD5DDE3, {}, 5);
    }
}

Key corpseAt(double t) {
    static const Key keys[] = {
        {0.0,  -2.70, 0.70, 2.00, 0.00, 0.00, -1.5708, 0.0},
        {3.35, -2.70, 0.70, 2.02, 0.00, 0.00, -1.5708, 0.0},
        {4.50, -2.42, 0.78, 2.02, 0.50, 0.00, -0.95, 0.0},
        {5.65, -2.05, 0.90, 2.04, 1.05, 0.00, -0.20, 0.0},
        {6.50, -1.82, 0.94, 2.08, 1.10, 0.00, 0.00, 0.0},
        {9.45, -0.80, 0.94, 2.22, 0.10, 0.00, 0.00, 0.15},
        {10.20,-0.80, 0.94, 2.24, 0.00, 0.785, 0.00, 0.95},
        {11.90,-0.80, 0.94, 2.24, 0.00, 0.785, 0.00, 0.95},
        {12.50,-0.80, 0.94, 2.22, 0.00, 0.10, 0.00, 0.1},
        {13.70,-0.10, 0.94, 2.22, 0.00, 0.08, 0.00, 0.1},
        {14.15,-0.10, 0.94, 2.24, 0.00, 0.785, 0.00, 0.95},
        {15.20,-0.10, 0.94, 2.24, 0.00, 0.785, 0.00, 0.95},
        {15.90,-0.10, 0.94, 2.22, 0.00, 0.10, 0.00, 0.05},
        {16.70, 0.60, 0.94, 2.22, 0.00, 0.12, 0.00, 0.2},
        {17.15, 0.60, 0.94, 2.24, 0.00, 0.785, 0.00, 0.95},
        {18.40, 0.60, 0.94, 2.24, 0.00, 0.785, 0.00, 0.95},
        {19.05, 0.60, 0.94, 2.22, 0.00, 0.18, 0.00, 0.35},
        {21.05, 1.30, 0.94, 2.22, 0.00, 0.25, 0.00, 0.55},
        {22.50, 1.30, 0.94, 2.24, 0.00, 0.30, 0.00, 0.6},
        {23.05, 1.30, 0.94, 2.30, 0.00, 0.785, 0.00, 1.0},
        {26.15, 1.30, 0.94, 2.30, 0.00, 0.785, 0.00, 1.0},
        {26.70, 1.30, 0.94, 2.22, 0.00, 0.05, 0.00, 0.0},
        {28.45,-1.70, 0.94, 2.02, -2.20, 0.00, 0.00, 0.0},
        {29.10,-2.30, 0.82, 2.00, -2.50, 0.00, -0.6, 0.0},
        {30.00,-2.70, 0.70, 2.00, 0.00, 0.00, -1.5708, 0.0},
        {45.00,-2.70, 0.70, 2.00, 0.00, 0.00, -1.5708, 0.0},
    };
    return lerpKey(keys, int(sizeof keys / sizeof keys[0]), t);
}

Key heroAt(double t) {
    static const Key keys[] = {
        {36.00, 1.30, 0.78, 2.85, 0.40, 0.20, -0.9, 0.2},
        {36.55, 1.38, 0.96, 2.35, 0.55, 0.05, -0.15, 0.0},
        {37.20, 1.55, 0.98, 2.02, 0.85, 0.00, 0.00, 0.0},
        {38.40, 2.00, 0.98, 1.88, 1.25, 0.00, 0.00, 0.0},
        {39.20, 2.20, 0.98, 1.58, 1.5708, 0.05, 0.00, 0.05},
        {43.50, 2.20, 0.98, 1.58, 1.5708, 0.06, 0.00, 0.1},
        {44.15, 2.60, 0.98, 1.62, 1.5708, 0.08, 0.00, 0.0},
        {45.00, 4.35, 0.98, 1.85, 1.35, 0.12, 0.00, 0.0},
    };
    return lerpKey(keys, int(sizeof keys / sizeof keys[0]), std::max(36.0, t));
}

void drawRoom(Scene& s, double t) {
    s.group = GROUND;
    s.box({}, {0, -0.05, 2.25}, {6.3, 0.10, 4.8}, FLOOR);
    s.box({}, {5.6, -0.05, 2.1}, {5.6, 0.10, 6.8}, 0x243246);
    s.group = SET;
    s.box({}, {0, 3.26, 2.25}, {6.3, 0.12, 4.8}, 0xD4CFC5);
    s.box({}, {-3.06, 1.6, 2.25}, {0.12, 3.2, 4.5}, WALL);
    s.box({}, {0, 1.6, -0.06}, {6.0, 3.2, 0.12}, WALL);
    s.box({}, {0, 1.6, 4.56}, {6.0, 3.2, 0.12}, WALL);
    s.box({}, {3.06, 1.6, 0.525}, {0.12, 3.2, 1.05}, WALL);
    s.box({}, {3.06, 1.6, 3.325}, {0.12, 3.2, 2.35}, WALL);
    s.box({}, {3.06, 2.65, 1.60}, {0.12, 1.10, 1.10}, WALL);
    s.box({}, {7.2, 1.7, 2.2}, {0.14, 3.4, 6.4}, 0x2C3844);

    s.box({}, {0.2, 1.72, 4.46}, {1.35, 0.62, 0.05}, ink(MOON));
    V arch{0.2, 2.02, 4.46};
    for (int i = 0; i < 9; ++i) {
        double a0 = pi * i / 9.0, a1 = pi * (i + 1) / 9.0;
        s.tri(arch,
              {arch.x + std::cos(a0) * 0.68, arch.y + std::sin(a0) * 0.58, arch.z},
              {arch.x + std::cos(a1) * 0.68, arch.y + std::sin(a1) * 0.58, arch.z},
              ink(MOON));
    }
    s.box({}, {0.2, 1.95, 4.43}, {0.04, 1.15, 0.03}, 0x2A1C14);
    s.box({}, {-0.18, 1.85, 4.43}, {0.035, 0.85, 0.03}, 0x2A1C14);
    s.box({}, {0.58, 1.85, 4.43}, {0.035, 0.85, 0.03}, 0x2A1C14);
    s.box({}, {0.2, 1.85, 4.43}, {1.25, 0.035, 0.03}, 0x2A1C14);
    s.box({}, {0.2, 2.25, 4.43}, {0.85, 0.035, 0.03}, 0x2A1C14);

    s.box({}, {0.2, 0.26, 3.4}, {3.2, 0.52, 1.8}, BRICK);
    s.box({}, {0.2, 0.535, 3.4}, {3.2, 0.05, 1.8}, BRICK_TOP);
    s.box({}, {-2.70, 0.26, 2.0}, {0.62, 0.52, 1.90}, 0x6A5038);
    s.box({}, {-2.70, 0.54, 2.0}, {0.66, 0.06, 1.94}, 0x7A5C40);

    s.group = PROP;
    double open = curtainOpen(t);
    for (int i = 0; i < 5; ++i) {
        double z = 1.28 + i * 0.36;
        double weight = std::max(0.0, 1.0 - std::abs(z - 2.02) / 0.85);
        Frame hem{{-2.20, 2.15, z}, rz(open * weight * 1.45)};
        s.box(hem, {0, -1.05, 0}, {0.03, 2.10, 0.22}, CURTAIN);
    }
    s.box({}, {-1.58, 0.22, 1.05}, {0.36, 0.44, 0.34}, 0x6A4A30);
    s.box({}, {-1.58, 0.50, 1.05}, {0.10, 0.16, 0.10}, ink(LAMP));
    double flick = 1 + 0.16 * std::sin(t * 23);
    s.ball({}, {-1.58, 0.64, 1.05}, {0.05 * flick, 0.09 * flick, 0.05 * flick}, ink(0xFFC44A), {}, 6);

    for (int i = 0; i < 4; ++i) {
        s.box({}, {SLEEP_X[i] - 0.10, 0.03, 2.22}, {0.12, 0.055, 0.26}, SHOE);
        s.box({}, {SLEEP_X[i] + 0.10, 0.03, 2.22}, {0.12, 0.055, 0.26}, SHOE);
    }
    s.box({}, {2.40, 0.11, 2.55}, {0.32, 0.18, 0.26}, BUNDLE);
    s.box({}, {2.58, 0.13, 2.78}, {0.26, 0.20, 0.24}, 0x7A5A42);
    s.box({}, {2.15, 0.10, 2.72}, {0.24, 0.16, 0.22}, 0x5A4638);
    s.box({}, {2.55, 0.12, 2.32}, {0.28, 0.18, 0.22}, 0x6A5040);

    s.group = SET;
    for (V trunk : {V{4.4, 0, 0.55}, V{5.3, 0, 2.55}, V{4.6, 0, 3.7}}) {
        s.box({}, trunk + Y * 2.2, {0.14, 4.4, 0.14}, 0x24302C);
        s.box({}, trunk + Y * 4.0, {0.45, 1.1, 0.45}, 0x1C332C);
    }
    s.ball({}, {6.5, 3.2, 0.2}, {0.38, 0.38, 0.06}, ink(0xE8E4D2), {}, 8);
}

void drawSleeper(Scene& s, int i, double t) {
    s.group = CROWD;
    double x = SLEEP_X[i];
    double breath = t < DEATH_T[i] ? std::sin(t * 3.2 + i * 1.7) * 0.015 : 0;
    double dead = smooth(DEATH_T[i], DEATH_T[i] + 0.4, t);
    C face = C(mix(FACE, DEAD, dead));
    s.box({}, {x, 0.76 + breath, 2.58}, {0.18, 0.07, 0.16}, HAIR);
    s.box({}, {x, 0.67 + breath, 2.54}, {0.16, 0.13, 0.14}, face);
    s.box({}, {x, 0.69, 2.46}, {0.11, 0.012, 0.012}, 0x2A221C);
    s.box({}, {x, 0.64 + breath, 3.45}, {0.36, 0.12, 1.35}, 0x5C5148);
    s.group = PROP;
    s.box({}, {x, 0.74 + breath, 3.55}, {0.62, 0.07, 1.45}, QUILT_DIM);
}

double heroPull(double t) { return std::clamp((t - 15.0) / 4.0, 0.0, 1.0); }

void drawHeroLying(Scene& s, double t) {
    s.group = SECOND;
    bool covered = t >= 18.95 && t < 30.05;
    double breath = 0;
    if (!covered) {
        s.box({}, {1.30, 0.78, 2.58}, {0.16, 0.06, 0.14}, HAIR);
        s.box({}, {1.30, 0.68, 2.54}, {0.16, 0.13, 0.14}, SKIN);
        s.box({}, {1.30, 0.80, 2.56}, {0.08, 0.035, 0.08}, MARK);
        s.box({}, {-0.045 + 1.30, 0.71, 2.455}, {0.035, 0.022, 0.012}, 0xF7F7F4);
        s.box({}, {0.045 + 1.30, 0.71, 2.455}, {0.035, 0.022, 0.012}, 0xF7F7F4);
        double shrink = (t >= 12.5 && t <= 15.0) ? mix(1.0, 0.4, (t - 12.5) / 2.5) : 1;
        double look = (t >= 12.5 && t <= 15.0) ? -0.01 : 0;
        s.box({}, {1.30 - 0.045 + look, 0.71, 2.448}, {0.014 * shrink, 0.014 * shrink, 0.01}, 0x161616);
        s.box({}, {1.30 + 0.045 + look, 0.71, 2.448}, {0.014 * shrink, 0.014 * shrink, 0.01}, 0x161616);
        if (t >= 12.5 && t < 16.5)
            s.box({}, {1.34, 0.78, 2.50}, {0.025, 0.018, 0.012}, ink(0xF4FBFF));
    }
    s.box({}, {1.30, 0.64 + breath, 3.50}, {0.34, 0.12, 1.40}, HERO);

    s.group = PROP;
    if (t < 15.0) {
        s.box({}, {1.30, 0.74, 3.60}, {0.66, 0.07, 1.35}, QUILT);
    } else if (t < 19.05) {
        double u = heroPull(t);
        double nearZ = mix(3.20, 2.05, u);
        double farZ = 4.18;
        Frame q{{1.30, 0.76 + u * 0.04, (nearZ + farZ) * 0.5}, rx(-0.55 * u)};
        s.box(q, {}, {0.66, 0.06, farZ - nearZ}, QUILT);
        if (u > 0.45) {
            double k = (u - 0.45) / 0.55;
            s.box({}, {1.30, mix(0.82, 1.02, k), mix(2.55, 2.20, k)},
                  {0.78, 0.045, mix(0.35, 1.05, k)}, QUILT);
        }
        s.group = SECOND;
        s.box(q, {-0.12, 0.03, -(farZ - nearZ) * 0.48}, {0.07, 0.04, 0.07}, SKIN);
        s.box(q, {0.14, 0.03, -(farZ - nearZ) * 0.46}, {0.07, 0.04, 0.07}, SKIN);
    } else if (t < 30.05) {
        double dent = std::min(1.0, pulse(t, 23.2) + pulse(t, 24.4) + pulse(t, 25.6));
        s.box({}, {1.30, 0.80 - dent * 0.07, 3.30}, {0.70, 0.22 - dent * 0.06, 1.70}, QUILT);
    } else if (t < 36.2) {
        double slit = smooth(30.05, 31.05, t);
        s.box({}, {1.42, 0.78, 3.45}, {0.55, 0.16, 1.45}, QUILT);
        Frame flap{{1.12, 0.86, 2.58}, rz(-1.15 * slit) * rx(-0.4 * slit)};
        s.box(flap, {0.10, 0, 0}, {0.28, 0.045, 0.34}, QUILT);
        if (slit > 0.35) {
            s.group = SECOND;
            s.box({}, {1.30, 0.70, 2.56}, {0.18, 0.15, 0.20}, HAIR);
            s.box({}, {1.30, 0.68, 2.50}, {0.15, 0.11, 0.07}, SKIN);
            s.box({}, {1.30, 0.79, 2.52}, {0.08, 0.035, 0.08}, MARK);
            double px = -0.012 * slit;
            s.box({}, {1.265 + px, 0.70, 2.46}, {0.032, 0.022, 0.012}, 0xF7F7F4);
            s.box({}, {1.335 + px, 0.70, 2.46}, {0.032, 0.022, 0.012}, 0xF7F7F4);
            s.box({}, {1.262 + px, 0.70, 2.452}, {0.012, 0.012, 0.01}, 0x161616);
            s.box({}, {1.332 + px, 0.70, 2.452}, {0.012, 0.012, 0.01}, 0x161616);
            s.box({}, {1.31, 0.715, 2.448}, {0.012, 0.012, 0.01}, ink(LAMP));
            s.box({}, {1.20, 0.74, 2.50}, {0.05, 0.035, 0.05}, SKIN);
        }
    } else {
        double flop = smooth(36.15, 36.85, t);
        Frame tossed{{mix(1.30, 1.02, flop), 0.70, mix(3.3, 3.6, flop)}, rz(flop * 0.7)};
        s.box(tossed, {}, {0.62, 0.08, 1.2}, QUILT);
    }

    if (t >= 33.2 && t < 35.7) {
        double kick = std::min(1.0, pulse(t, 33.85, 0.28) + pulse(t, 34.85, 0.28));
        s.group = SECOND;
        double x = mix(1.12, 0.68, kick);
        s.box({}, {x, 0.92, 3.55}, {0.20, 0.07, 0.28}, FOOT);
        s.box({}, {mix(1.22, 0.88, kick), 0.88, 3.35}, {0.12, 0.08, 0.36}, HERO);
    }
}

void drawHeroStanding(Scene& s, double t) {
    Key h = heroAt(t);
    Key a = heroAt(t - 0.04), b = heroAt(t + 0.04);
    double vx = (b.x - a.x) / 0.08, vz = (b.z - a.z) / 0.08;
    double speed = std::sqrt(vx * vx + vz * vz);
    double side = vx * std::cos(h.yaw) - vz * std::sin(h.yaw);
    double amp = std::min(0.5, speed * 0.26);
    double swing = std::sin(t * (8 + speed)) * amp;
    double strafe = std::cos(t * 8) * std::min(0.28, std::abs(side) * 0.2) * (side >= 0 ? 1 : -1);
    double raise = (t >= 39.05 && t < 44.2) ? 1.05 : 0.15;
    s.group = SECOND;
    humanoid(s, {h.x, h.y, h.z}, h.yaw, h.lean, h.recline, h.head, swing, strafe, 1.05, 0,
             HERO, SKIN, FOOT, true, true, 0, t >= 36.4, raise, false);
}

void drawLeadFoot(Scene& s, double t) {
    if (t < 3.5 || t > 6.05) return;
    double u = smooth(3.5, 5.05, t);
    V p = mix(V{-2.35, 0.55, 1.85}, V{-1.45, 0.04, 1.72}, u);
    s.group = LEAD;
    Frame foot{{p}, rx(-0.15 * (1 - u))};
    s.box(foot, {}, {0.09, 0.055, 0.20}, SOCK);
}

void drawCorpse(Scene& s, double t) {
    Key k = corpseAt(t);
    Key a = corpseAt(t - 0.04), b = corpseAt(t + 0.04);
    double vx = (b.x - a.x) / 0.08, vz = (b.z - a.z) / 0.08;
    double speed = std::sqrt(vx * vx + vz * vz);
    double sideV = vx * std::cos(k.yaw) - vz * std::sin(k.yaw);
    double amp = (k.lean > 0.35 || k.recline < -0.35) ? 0 : std::min(0.40, speed * 0.28);
    double swing = std::sin(t * 6.6) * amp;
    double strafe = std::cos(t * 6.6) * std::min(0.28, std::abs(sideV) * 0.2) * (sideV >= 0 ? 1 : -1);
    s.group = LEAD;
    humanoid(s, {k.x, k.y, k.z}, k.yaw, k.lean, k.recline, k.head, swing, strafe, 1,
             0, GOWN, GOLD, SOCK, false, false, 0, false, 0.12, true);
    V mouth = mouthOf(k);
    V faces[4] = {{-0.8, 0.70, 2.50}, {-0.1, 0.70, 2.50}, {0.6, 0.70, 2.50}, {1.30, 0.86, 2.70}};
    double amt[4] = {pulse(t, 10.9), pulse(t, 14.5), pulse(t, 17.6),
                     std::min(1.0, pulse(t, 23.2) + pulse(t, 24.4) + pulse(t, 25.6))};
    for (int i = 0; i < 4; ++i) puff(s, mouth, faces[i], amt[i]);
}

double boltShift(double t) { return -0.32 * smooth(42.05, 43.40, t); }
double doorOpen(double t) { return smooth(43.48, 44.40, t) * 1.35; }

void drawDoor(Scene& s, double t) {
    s.group = PROP;
    double open = doorOpen(t);
    double shift = boltShift(t);
    Frame left{{2.93, 0, 1.05}, ry(open)};
    Frame right{{2.93, 0, 2.15}, ry(3.1416 - open)};
    s.box(left, {0, 1.05, 0.275}, {0.055, 2.10, 0.55}, DOORC);
    s.box(right, {0, 1.05, 0.275}, {0.055, 2.10, 0.55}, DOORC);
    s.box({}, {2.98, 1.05, 1.00}, {0.08, 2.18, 0.08}, FRAMEC);
    s.box({}, {2.98, 1.05, 2.20}, {0.08, 2.18, 0.08}, FRAMEC);
    s.box({}, {2.98, 2.16, 1.60}, {0.08, 0.08, 1.28}, FRAMEC);
    s.box(left, {-0.07, 1.15, 0.33}, {0.06, 0.09, 0.07}, 0xC6A15A);
    s.box(right, {0.07, 1.15, 0.31}, {0.06, 0.09, 0.07}, 0xC6A15A);
    // 抽栓沿世界 Z。抽完后栓在左扇上（铰链 Z=1.05），局部 Z = 0.55+shift，随 ry(open) 向外摆。
    if (open < 0.001)
        s.box({}, {2.84, 1.15, 1.60 + shift}, {0.055, 0.065, 0.45}, BOLT);
    else
        s.box(left, {-0.09, 1.15, 0.55 + shift}, {0.055, 0.065, 0.45}, BOLT);
    if (t >= 39.1 && t < 43.55) {
        s.group = SECOND;
        s.box({}, {2.72, 1.15, 1.48 + shift}, {0.08, 0.07, 0.10}, SKIN);
        s.box({}, {2.74, 1.32, 1.28}, {0.07, 0.06, 0.08}, SKIN);
    }
}

void aim(Scene& s, Beat& t) {
    double u = t.u, sec = t.seconds;
    auto cam = [&](V c, V l, double mm) {
        if ((l - c).cross(Y).len() < 0.2) l = l + V{0.4, 0, 0.15};
        s.camera(c, l, mm);
    };
    switch (t.shot) {
    case 0: {
        // 门与纸帘在房内夹角超过 110°，24mm 装不下。改为 16mm 高角，前推同时从木门摇向纸帘。
        V c = mix(V{0.05, 2.28, 0.52}, V{0.12, 2.02, 0.98}, u);
        V look = mix(V{1.65, 1.00, 1.85}, V{-1.25, 0.95, 2.20}, smooth(0.12, 0.88, u));
        cam(c, look, 16);
        break;
    }
    case 1: {
        // 原机位贴在帘布上。改到帘外低位，看见白袜落地和探出的头。
        V look = mix(V{-1.50, 0.22, 1.72}, V{-1.70, 1.35, 1.95}, u);
        cam({-0.72, 0.72, 0.68}, look, 35);
        break;
    }
    case 2: {
        Key k = corpseAt(sec);
        V c = mix(V{0.85, 1.25, 1.15}, V{1.35, 1.22, 1.35}, u);
        cam(c, {k.x * 0.65 + 0.4, 1.15, k.z}, 35);
        break;
    }
    case 3:
        // 原机位距躯干约 0.6m，50mm 下整幅是寿衣。退到炕外，看见 45° 前倾和第一人的脸。
        cam({-1.95, 1.42, 1.25}, {-0.45, 1.05, 2.35}, 35);
        break;
    case 4: {
        V look = mix(V{0.35, 1.05, 2.35}, V{-0.15, 0.95, 2.45}, u);
        cam({1.72, 1.15, 1.55}, look, 40);
        break;
    }
    case 5:
        cam({1.55, 1.08, 1.72}, {1.30, 0.72, 2.70}, 40);
        break;
    case 6: {
        V c = mix(V{0.15, 1.45, 1.35}, V{0.45, 1.42, 1.50}, u);
        cam(c, {1.05, 1.05, 2.40}, 35);
        break;
    }
    case 7: {
        // 原机位在女尸中线上，下压时穿进躯干。改到炕外侧上方，仍朝被面下压。
        V c = mix(V{2.15, 1.72, 1.62}, V{1.95, 1.38, 1.85}, u);
        cam(c, {1.20, 0.95, 2.45}, 35);
        break;
    }
    case 8:
        cam({1.55, 1.75, 2.55}, {-1.6, 1.05, 2.05}, 28);
        break;
    case 9:
        cam({0.95, 0.92, 2.15}, {1.30, 0.72, 2.52}, 70);
        break;
    case 10:
        cam({1.95, 1.25, 2.85}, {0.9, 0.9, 3.5}, 35);
        break;
    case 11: {
        Key h = heroAt(sec);
        cam({h.x - 0.15, 0.42, h.z - 0.85}, {h.x, 0.05, h.z + 0.35}, 28);
        break;
    }
    case 12: {
        V c = mix(V{1.15, 1.35, 1.05}, V{1.55, 1.28, 1.15}, u);
        cam(c, {2.70, 1.20, 1.55}, 32);
        break;
    }
    default: {
        double o = doorOpen(sec);
        V c = mix(V{1.95, 1.20, 1.05}, V{1.55, 1.35, 0.85}, smooth(0.35, 1, u));
        V look = mix(V{2.84, 1.15, 1.52 + boltShift(sec)}, V{4.2, 1.25, 1.75}, o);
        cam(c, look, 35);
        break;
    }
    }
}

void stage(Scene& s, Beat& t) {
    s.sun = {-0.48, 0.80, 0.28};
    s.low = rgb(0x1E3246);
    s.high = rgb(0x141A22);
    s.farFog = 30;
    aim(s, t);
    drawRoom(s, t.seconds);
    if (s.empty) return;
    for (int i = 0; i < 3; ++i) drawSleeper(s, i, t.seconds);
    if (t.seconds < 36.05) drawHeroLying(s, t.seconds);
    else drawHeroStanding(s, t.seconds);
    drawLeadFoot(s, t.seconds);
    drawCorpse(s, t.seconds);
    drawDoor(s, t.seconds);
}

}  // namespace

const Film film{24, {
    {"S01 establish", 84, stage},
    {"S02 curtain foot", 72, stage},
    {"S03 stiff walk", 72, stage},
    {"S04 blow one", 72, stage},
    {"S05 blow two", 60, stage},
    {"S06 pull quilt", 96, stage},
    {"S07 bedside", 84, stage},
    {"S08 three breaths", 96, stage},
    {"S09 return bier", 84, stage},
    {"S10 peek", 72, stage},
    {"S11 kick", 72, stage},
    {"S12 bare feet", 72, stage},
    {"S13 reach bolt", 72, stage},
    {"S14 unbolt escape", 72, stage},
}};
