// Open World 64 - libdragon (N64) ile yazilmis, sonsuz prosedurel acik dunya
// Stick: yuru | B: kos | A: zipla | C-sol/sag veya L/R: kamera | C-yukari/asagi: egim
// Z: kamerayi arkaya al | Start: yildizlari sifirla
// 10 altin yildizi bul! (Ekranin ustundeki ok en yakin yildizi gosterir)

#include <libdragon.h>
#include <GL/gl.h>
#include <GL/gl_integration.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#define CELL     6.0f
#define R        14
#define N        (2 * R + 1)
#define WATER_Y  (-6.0f)
#define FADE0    (0.55f * R * CELL)
#define FADE1    (0.98f * R * CELL)
#define TCELL    12.0f
#define TR       6
#define NSTAR    10
#define PI_F     3.14159265f
#define RAD2DEG  57.2957795f
#define HC       64
#define MAXTREE  220

static float sky_r = 0.50f, sky_g = 0.72f, sky_b = 1.0f;

/* ---------------------------------------------------------------- */
/* Gurultu ve arazi                                                  */
/* ---------------------------------------------------------------- */
static float hash2(int x, int z)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFF) / 65535.0f;
}

static float vnoise(float x, float z)
{
    int xi = (int)floorf(x), zi = (int)floorf(z);
    float fx = x - xi, fz = z - zi;
    float u = fx * fx * (3.0f - 2.0f * fx);
    float v = fz * fz * (3.0f - 2.0f * fz);
    float a = hash2(xi, zi), b = hash2(xi + 1, zi);
    float c = hash2(xi, zi + 1), d = hash2(xi + 1, zi + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

static float height(float x, float z)
{
    float h = vnoise(x * 0.012f, z * 0.012f) * 60.0f
            + vnoise(x * 0.040f, z * 0.040f) * 14.0f
            + vnoise(x * 0.110f, z * 0.110f) * 3.0f;
    return h - 26.0f;
}

static float hcache[HC][HC];
static int   htx[HC][HC], htz[HC][HC];

static void cache_init(void)
{
    for (int i = 0; i < HC; i++)
        for (int j = 0; j < HC; j++) { htx[i][j] = 0x7fffffff; htz[i][j] = 0x7fffffff; }
}

static float gh(int gx, int gz)
{
    int ix = gx & (HC - 1), iz = gz & (HC - 1);
    if (htx[ix][iz] != gx || htz[ix][iz] != gz) {
        htx[ix][iz] = gx; htz[ix][iz] = gz;
        hcache[ix][iz] = height(gx * CELL, gz * CELL);
    }
    return hcache[ix][iz];
}

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static float mx(float a, float b, float t) { return a + (b - a) * t; }

static float fade_at(float dx, float dz)
{
    float d = sqrtf(dx * dx + dz * dz);
    return clamp01((d - FADE0) / (FADE1 - FADE0));
}

/* ---------------------------------------------------------------- */
/* Cizim yardimcilari (cagiran glBegin/glEnd yapar)                  */
/* ---------------------------------------------------------------- */
static inline void vtx(float x, float y, float z, float r, float g, float b)
{
    glColor3f(r, g, b);
    glVertex3f(x, y, z);
}

static void quad(float ax, float ay, float az, float bx, float by, float bz,
                 float cx, float cy, float cz, float dx, float dy, float dz,
                 float r, float g, float b)
{
    vtx(ax, ay, az, r, g, b); vtx(bx, by, bz, r, g, b);
    vtx(cx, cy, cz, r, g, b); vtx(dx, dy, dz, r, g, b);
}

// GL_QUADS icinde kullan
static void box_q(float x, float y, float z, float hx, float hy, float hz,
                  float r, float g, float b)
{
    float x0 = x - hx, x1 = x + hx, y0 = y - hy, y1 = y + hy, z0 = z - hz, z1 = z + hz;
    quad(x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1, r, g, b);                         // ust
    quad(x0, y0, z0, x1, y0, z0, x1, y1, z0, x0, y1, z0, r * .85f, g * .85f, b * .85f);    // on
    quad(x1, y0, z0, x1, y0, z1, x1, y1, z1, x1, y1, z0, r * .65f, g * .65f, b * .65f);    // sag
    quad(x1, y0, z1, x0, y0, z1, x0, y1, z1, x1, y1, z1, r * .75f, g * .75f, b * .75f);    // arka
    quad(x0, y0, z1, x0, y0, z0, x0, y1, z0, x0, y1, z1, r * .95f, g * .95f, b * .95f);    // sol
}

// GL_TRIANGLES icinde kullan
static void pyramid_t(float x, float y, float z, float rad, float h,
                      float r, float g, float b)
{
    float ax = x, ay = y + h, az = z;
    float x0 = x - rad, x1 = x + rad, z0 = z - rad, z1 = z + rad;
    vtx(x0, y, z0, r * .85f, g * .85f, b * .85f); vtx(x1, y, z0, r * .85f, g * .85f, b * .85f); vtx(ax, ay, az, r, g, b);
    vtx(x1, y, z0, r * .65f, g * .65f, b * .65f); vtx(x1, y, z1, r * .65f, g * .65f, b * .65f); vtx(ax, ay, az, r, g, b);
    vtx(x1, y, z1, r * .75f, g * .75f, b * .75f); vtx(x0, y, z1, r * .75f, g * .75f, b * .75f); vtx(ax, ay, az, r, g, b);
    vtx(x0, y, z1, r * .95f, g * .95f, b * .95f); vtx(x0, y, z0, r * .95f, g * .95f, b * .95f); vtx(ax, ay, az, r, g, b);
}

// GL_TRIANGLES icinde kullan
static void star_t(float x, float y, float z, float s, float ang)
{
    float cx[4], cz[4];
    for (int k = 0; k < 4; k++) {
        cx[k] = x + cosf(ang + k * 1.5708f) * s;
        cz[k] = z + sinf(ang + k * 1.5708f) * s;
    }
    float top = y + s * 1.4f, bot = y - s * 1.4f;
    for (int k = 0; k < 4; k++) {
        int n = (k + 1) & 3;
        float sh = 0.65f + 0.1f * k;
        vtx(x, top, z, 1.0f * sh, 0.85f * sh, 0.1f * sh);
        vtx(cx[k], y, cz[k], 1.0f * sh, 0.85f * sh, 0.1f * sh);
        vtx(cx[n], y, cz[n], 1.0f * sh, 0.85f * sh, 0.1f * sh);
        vtx(x, bot, z, 0.8f * sh, 0.65f * sh, 0.05f);
        vtx(cx[n], y, cz[n], 0.8f * sh, 0.65f * sh, 0.05f);
        vtx(cx[k], y, cz[k], 0.8f * sh, 0.65f * sh, 0.05f);
    }
}

/* ---------------------------------------------------------------- */
/* Arazi                                                             */
/* ---------------------------------------------------------------- */
static float VH[N][N];
static float VC[N][N][3];

static void build_terrain(int cx, int cz, float px, float pz)
{
    for (int j = 0; j < N; j++) {
        for (int i = 0; i < N; i++) {
            int gx = cx - R + i, gz = cz - R + j;
            float h  = gh(gx, gz);
            float hl = gh(gx - 1, gz), hr = gh(gx + 1, gz);
            float hd = gh(gx, gz - 1), hu = gh(gx, gz + 1);
            float nx = hl - hr, ny = 2.0f * CELL, nz = hd - hu;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            float shade = 0.45f + 0.65f * fmaxf(0.0f, (nx * 0.458f + ny * 0.814f + nz * 0.356f) / len);
            float steep = ny / len;
            float v = hash2(gx, gz) * 0.12f;
            float r, g, b;

            if (h < WATER_Y - 0.5f)       { r = 0.25f; g = 0.40f; b = 0.45f; }
            else if (h < WATER_Y + 1.5f)  { r = 0.85f; g = 0.78f; b = 0.50f; }
            else if (h >= 32.0f)          { if (steep < 0.6f) { r = .5f; g = .45f; b = .4f; } else { r = .95f; g = .95f; b = 1.0f; } }
            else if (steep < 0.72f || h >= 18.0f) { r = 0.50f + v; g = 0.45f + v; b = 0.40f + v; }
            else                          { r = 0.22f + v; g = 0.58f + v; b = 0.18f; }

            r = clamp01(r * shade); g = clamp01(g * shade); b = clamp01(b * shade);

            float f = fade_at(gx * CELL - px, gz * CELL - pz);
            VH[i][j] = h;
            VC[i][j][0] = mx(r, sky_r, f);
            VC[i][j][1] = mx(g, sky_g, f);
            VC[i][j][2] = mx(b, sky_b, f);
        }
    }
}

static void draw_terrain(int cx, int cz)
{
    for (int j = 0; j < N - 1; j++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i < N; i++) {
            float x = (cx - R + i) * CELL;
            float z0 = (cz - R + j) * CELL;
            float z1 = z0 + CELL;
            vtx(x, VH[i][j],     z0, VC[i][j][0],     VC[i][j][1],     VC[i][j][2]);
            vtx(x, VH[i][j + 1], z1, VC[i][j + 1][0], VC[i][j + 1][1], VC[i][j + 1][2]);
        }
        glEnd();
    }
}

static void draw_water(float px, float pz, float t)
{
    const int WN = 8;
    float ext = R * CELL;
    float step = 2.0f * ext / WN;
    for (int j = 0; j < WN; j++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= WN; i++) {
            float x = px - ext + i * step;
            for (int k = 0; k < 2; k++) {
                float z = pz - ext + (j + k) * step;
                float f = fade_at(x - px, z - pz);
                float w = sinf(t * 1.5f + x * 0.15f + z * 0.1f) * 0.04f;
                vtx(x, WATER_Y, z, mx(0.12f + w, sky_r, f), mx(0.38f + w, sky_g, f), mx(0.80f, sky_b, f));
            }
        }
        glEnd();
    }
}

/* ---------------------------------------------------------------- */
/* Agaclar                                                           */
/* ---------------------------------------------------------------- */
static int tree_at(int cx, int cz, float *tx, float *tz, float *ty, float *sc)
{
    if (hash2(cx * 7 + 13, cz * 13 + 5) > 0.45f) return 0;
    float ox = hash2(cx + 101, cz + 7), oz = hash2(cx + 55, cz + 201);
    *tx = (cx + 0.15f + 0.7f * ox) * TCELL;
    *tz = (cz + 0.15f + 0.7f * oz) * TCELL;
    float h = height(*tx, *tz);
    if (h < WATER_Y + 2.5f || h > 24.0f) return 0;
    *ty = h;
    *sc = 0.8f + hash2(cx + 9, cz + 31) * 0.8f;
    return 1;
}

typedef struct { float x, y, z, sc, f; } TreeI;
static TreeI trees[MAXTREE];

static void draw_trees(float px, float pz)
{
    int cx = (int)floorf(px / TCELL), cz = (int)floorf(pz / TCELL);
    int n = 0;
    for (int j = -TR; j <= TR && n < MAXTREE; j++) {
        for (int i = -TR; i <= TR && n < MAXTREE; i++) {
            float tx, tz, ty, sc;
            if (!tree_at(cx + i, cz + j, &tx, &tz, &ty, &sc)) continue;
            float f = fade_at(tx - px, tz - pz);
            if (f >= 1.0f) continue;
            trees[n++] = (TreeI){ tx, ty, tz, sc, f };
        }
    }
    glBegin(GL_QUADS);
    for (int k = 0; k < n; k++) {
        TreeI *t = &trees[k];
        box_q(t->x, t->y + 1.2f * t->sc, t->z, 0.35f * t->sc, 1.2f * t->sc, 0.35f * t->sc,
              mx(0.45f, sky_r, t->f), mx(0.28f, sky_g, t->f), mx(0.12f, sky_b, t->f));
    }
    glEnd();
    glBegin(GL_TRIANGLES);
    for (int k = 0; k < n; k++) {
        TreeI *t = &trees[k];
        float r = mx(0.10f, sky_r, t->f), g = mx(0.45f, sky_g, t->f), b = mx(0.15f, sky_b, t->f);
        pyramid_t(t->x, t->y + 2.0f * t->sc, t->z, 2.2f * t->sc, 4.0f * t->sc, r, g, b);
        pyramid_t(t->x, t->y + 4.2f * t->sc, t->z, 1.6f * t->sc, 3.6f * t->sc, r * 1.1f, g * 1.1f, b * 1.1f);
    }
    glEnd();
}

/* ---------------------------------------------------------------- */
/* Oyun durumu                                                       */
/* ---------------------------------------------------------------- */
typedef struct { float x, y, z, vy, yaw, phase, swing; int grounded; } Player;

static Player P;
static float cam_yaw = 0.0f, cam_pitch = 0.42f, cam_dist = 15.0f, cam_ty = 0.0f;
static float starx[NSTAR], stary[NSTAR], starz[NSTAR];
static int   got[NSTAR];
static float tsec = 0.0f;

static void init_stars(float sx, float sz)
{
    for (int i = 0; i < NSTAR; i++) {
        float range = (i == 0) ? 120.0f : 700.0f;
        for (int k = 0; k < 60; k++) {
            float x = sx + (hash2(i * 31 + k, 77) - 0.5f) * range;
            float z = sz + (hash2(i * 57 + k, 133) - 0.5f) * range;
            float h = height(x, z);
            if (h > WATER_Y + 3.0f && h < 30.0f) {
                starx[i] = x; starz[i] = z; stary[i] = h + 3.0f;
                break;
            }
            starx[i] = x; starz[i] = z; stary[i] = h + 3.0f;
        }
        got[i] = 0;
    }
}

static void game_init(void)
{
    float sx = 0.0f;
    for (int k = 0; k < 200; k++) {
        if (height(sx, 0.0f) > WATER_Y + 3.0f) break;
        sx += 6.0f;
    }
    P.x = sx; P.z = 0.0f; P.y = height(P.x, P.z); P.vy = 0; P.yaw = 0; P.phase = 0; P.swing = 0; P.grounded = 1;
    cam_ty = P.y + 2.0f;
    init_stars(P.x, P.z);
}

static void collide_trees(void)
{
    int cx = (int)floorf(P.x / TCELL), cz = (int)floorf(P.z / TCELL);
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            float tx, tz, ty, sc;
            if (!tree_at(cx + i, cz + j, &tx, &tz, &ty, &sc)) continue;
            float dx = P.x - tx, dz = P.z - tz;
            float d = sqrtf(dx * dx + dz * dz);
            float minD = 0.5f * sc + 0.9f;
            if (d < minD && d > 0.0001f) {
                P.x = tx + dx / d * minD;
                P.z = tz + dz / d * minD;
            }
        }
    }
}

static void update(float dt)
{
    joypad_poll();
    joypad_inputs_t in = joypad_get_inputs(JOYPAD_PORT_1);
    joypad_buttons_t held = joypad_get_buttons_held(JOYPAD_PORT_1);
    joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);

    // Kamera
    if (held.c_left  || held.l) cam_yaw -= 2.2f * dt;
    if (held.c_right || held.r) cam_yaw += 2.2f * dt;
    if (held.c_up)   cam_pitch += 1.2f * dt;
    if (held.c_down) cam_pitch -= 1.2f * dt;
    if (cam_pitch < 0.10f) cam_pitch = 0.10f;
    if (cam_pitch > 1.20f) cam_pitch = 1.20f;
    if (pressed.z) {
        float d = P.yaw - cam_yaw;
        while (d > PI_F) d -= 2 * PI_F;
        while (d < -PI_F) d += 2 * PI_F;
        cam_yaw = P.yaw;
    }

    // Hareket (kameraya gore)
    float sx = (float)in.stick_x, sy = (float)in.stick_y;
    float mag = sqrtf(sx * sx + sy * sy);
    float inten = (mag < 10.0f) ? 0.0f : fminf(mag / 70.0f, 1.0f);
    float fx = -sinf(cam_yaw), fz = -cosf(cam_yaw);
    float rx = cosf(cam_yaw),  rz = -sinf(cam_yaw);
    float dx = fx * sy + rx * sx, dz = fz * sy + rz * sx;
    float dl = sqrtf(dx * dx + dz * dz);
    if (dl > 0.001f) { dx /= dl; dz /= dl; }

    float gy = height(P.x, P.z);
    int swimming = gy < WATER_Y - 0.6f;
    float speed = (held.b ? 30.0f : 14.0f) * inten;
    if (swimming) speed *= 0.55f;

    P.x += dx * speed * dt;
    P.z += dz * speed * dt;
    collide_trees();

    if (inten > 0.0f) {
        float target = atan2f(-dx, -dz);
        float d = target - P.yaw;
        while (d > PI_F) d -= 2 * PI_F;
        while (d < -PI_F) d += 2 * PI_F;
        float k = 12.0f * dt; if (k > 1.0f) k = 1.0f;
        P.yaw += d * k;
    }
    P.phase += speed * dt * 0.5f;
    P.swing = mx(P.swing, inten * (held.b ? 1.0f : 0.8f), fminf(1.0f, 10.0f * dt));

    // Dikey hareket
    gy = height(P.x, P.z);
    float floor_y = fmaxf(gy, WATER_Y - 0.6f);
    if (pressed.a && P.grounded) { P.vy = 15.0f; P.grounded = 0; }
    P.vy -= 45.0f * dt;
    P.y += P.vy * dt;
    if (P.y <= floor_y + (P.grounded ? 0.6f : 0.0f) && P.vy <= 0.0f) {
        P.y = floor_y; P.vy = 0.0f; P.grounded = 1;
    } else {
        P.grounded = 0;
    }

    // Yildiz toplama
    for (int i = 0; i < NSTAR; i++) {
        if (got[i]) continue;
        float ax = P.x - starx[i], ay = (P.y + 2.0f) - stary[i], az = P.z - starz[i];
        if (ax * ax + ay * ay + az * az < 12.0f) got[i] = 1;
    }
    if (pressed.start) {
        for (int i = 0; i < NSTAR; i++) got[i] = 0;
    }

    cam_ty = mx(cam_ty, P.y + 2.0f, fminf(1.0f, 6.0f * dt));
}

/* ---------------------------------------------------------------- */
/* Oyuncu                                                            */
/* ---------------------------------------------------------------- */
static void draw_player(void)
{
    // Golge
    float gy = height(P.x, P.z);
    float sy = fmaxf(gy, WATER_Y) + 0.35f;
    glBegin(GL_QUADS);
    quad(P.x - 1.2f, sy, P.z - 1.2f, P.x + 1.2f, sy, P.z - 1.2f,
         P.x + 1.2f, sy, P.z + 1.2f, P.x - 1.2f, sy, P.z + 1.2f, 0.08f, 0.15f, 0.08f);
    glEnd();

    glPushMatrix();
    glTranslatef(P.x, P.y, P.z);
    glRotatef(P.yaw * RAD2DEG, 0, 1, 0);

    float sw = sinf(P.phase) * 0.7f * P.swing;
    if (!P.grounded) sw = 0.5f;

    glBegin(GL_QUADS);
    box_q(-0.35f, 0.7f,  sw, 0.30f, 0.70f, 0.30f, 0.20f, 0.25f, 0.75f);   // bacaklar
    box_q( 0.35f, 0.7f, -sw, 0.30f, 0.70f, 0.30f, 0.20f, 0.25f, 0.75f);
    box_q(0.0f, 2.1f, 0.0f, 0.70f, 0.80f, 0.45f, 0.85f, 0.15f, 0.15f);    // govde
    box_q(-0.95f, 2.1f, -sw, 0.22f, 0.65f, 0.22f, 0.95f, 0.75f, 0.55f);   // kollar
    box_q( 0.95f, 2.1f,  sw, 0.22f, 0.65f, 0.22f, 0.95f, 0.75f, 0.55f);
    box_q(0.0f, 3.4f, 0.0f, 0.50f, 0.50f, 0.50f, 0.95f, 0.75f, 0.55f);    // kafa
    box_q(0.0f, 3.95f, 0.0f, 0.55f, 0.20f, 0.55f, 0.85f, 0.15f, 0.15f);   // sapka
    box_q(0.0f, 3.75f, -0.60f, 0.40f, 0.06f, 0.30f, 0.85f, 0.15f, 0.15f); // siper
    box_q(0.0f, 3.30f, -0.55f, 0.10f, 0.10f, 0.12f, 0.90f, 0.60f, 0.45f); // burun
    box_q(-0.20f, 3.5f, -0.51f, 0.07f, 0.10f, 0.02f, 0.05f, 0.05f, 0.05f); // gozler
    box_q( 0.20f, 3.5f, -0.51f, 0.07f, 0.10f, 0.02f, 0.05f, 0.05f, 0.05f);
    glEnd();

    glPopMatrix();
}

/* ---------------------------------------------------------------- */
/* HUD                                                               */
/* ---------------------------------------------------------------- */
static void draw_hud(void)
{
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 320, 240, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glBegin(GL_QUADS);
    for (int i = 0; i < NSTAR; i++) {
        float x = 10.0f + i * 13.0f;
        if (got[i]) glColor3f(1.0f, 0.85f, 0.1f); else glColor3f(0.2f, 0.2f, 0.25f);
        glVertex2f(x, 10); glVertex2f(x + 10, 10); glVertex2f(x + 10, 20); glVertex2f(x, 20);
    }
    glEnd();

    // En yakin yildiza ok
    int best = -1; float bd = 1e30f;
    for (int i = 0; i < NSTAR; i++) {
        if (got[i]) continue;
        float dx = starx[i] - P.x, dz = starz[i] - P.z;
        float d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) {
        float dx = starx[best] - P.x, dz = starz[best] - P.z;
        float fwd = dx * (-sinf(cam_yaw)) + dz * (-cosf(cam_yaw));
        float rgt = dx * cosf(cam_yaw) + dz * (-sinf(cam_yaw));
        float ux = rgt, uy = -fwd;
        float l = sqrtf(ux * ux + uy * uy);
        if (l > 0.001f) { ux /= l; uy /= l; }
        float cx = 160.0f, cy = 28.0f;
        float tipx = cx + ux * 14.0f, tipy = cy + uy * 14.0f;
        float bx = cx - ux * 8.0f, by = cy - uy * 8.0f;
        float px = -uy * 7.0f, py = ux * 7.0f;
        glBegin(GL_TRIANGLES);
        glColor3f(1.0f, 1.0f, 0.4f); glVertex2f(tipx, tipy);
        glColor3f(0.9f, 0.6f, 0.1f); glVertex2f(bx + px, by + py);
        glColor3f(0.9f, 0.6f, 0.1f); glVertex2f(bx - px, by - py);
        glEnd();
    }
}

/* ---------------------------------------------------------------- */
/* Render                                                            */
/* ---------------------------------------------------------------- */
static void render(float aspect)
{
    int win = 1;
    for (int i = 0; i < NSTAR; i++) if (!got[i]) win = 0;
    if (win) {
        sky_r = 0.6f + 0.3f * sinf(tsec * 4.0f);
        sky_g = 0.6f + 0.3f * sinf(tsec * 4.0f + 2.0f);
        sky_b = 0.6f + 0.3f * sinf(tsec * 4.0f + 4.0f);
    } else {
        sky_r = 0.50f; sky_g = 0.72f; sky_b = 1.0f;
    }

    glClearColor(sky_r, sky_g, sky_b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    float nearp = 2.0f, farp = 220.0f;
    float hh = nearp * 0.7f, hw = hh * aspect;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-hw, hw, -hh, hh, nearp, farp);

    // Kamera
    float fx = -sinf(cam_yaw), fz = -cosf(cam_yaw);
    float camx = P.x - fx * cam_dist * cosf(cam_pitch);
    float camz = P.z - fz * cam_dist * cosf(cam_pitch);
    float camy = cam_ty + cam_dist * sinf(cam_pitch);
    float cg = height(camx, camz) + 1.5f;
    if (camy < cg) camy = cg;

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(cam_pitch * RAD2DEG, 1, 0, 0);
    glRotatef(-cam_yaw * RAD2DEG, 0, 1, 0);
    glTranslatef(-camx, -camy, -camz);

    int cx = (int)floorf(P.x / CELL), cz = (int)floorf(P.z / CELL);
    build_terrain(cx, cz, P.x, P.z);
    draw_terrain(cx, cz);
    draw_water(P.x, P.z, tsec);
    draw_trees(P.x, P.z);

    // Yildizlar ve isik huzmeleri
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < NSTAR; i++) {
        if (got[i]) continue;
        star_t(starx[i], stary[i] + sinf(tsec * 2.0f + i) * 0.5f, starz[i], 1.2f, tsec * 2.5f);
    }
    glEnd();
    glBegin(GL_QUADS);
    for (int i = 0; i < NSTAR; i++) {
        if (got[i]) continue;
        box_q(starx[i], stary[i] + 20.0f, starz[i], 0.3f, 20.0f, 0.3f, 1.0f, 0.9f, 0.3f);
    }
    glEnd();

    draw_player();
    draw_hud();
}

int main(void)
{
    debug_init_isviewer();
    debug_init_usblog();

    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE_ANTIALIAS_DEDITHER);
    rdpq_init();
    gl_init();
    joypad_init();

    surface_t zbuf = surface_alloc(FMT_RGBA16, display_get_width(), display_get_height());
    float aspect = (float)display_get_width() / (float)display_get_height();

    cache_init();
    game_init();

    long long last = (long long)get_ticks_ms();

    while (1) {
        long long now = (long long)get_ticks_ms();
        float dt = (float)(now - last) / 1000.0f;
        last = now;
        if (dt > 0.1f) dt = 0.1f;
        if (dt < 0.001f) dt = 0.001f;
        tsec += dt;

        update(dt);

        surface_t *disp = display_get();
        rdpq_attach(disp, &zbuf);
        gl_context_begin();
        render(aspect);
        gl_context_end();
        rdpq_detach_show();
    }
    return 0;
}
