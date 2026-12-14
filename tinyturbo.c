// TINY TURBO 4K - top-down toy car racer in 4096 bytes.
// Everything (tracks, textures, cars, props, sound) is generated at runtime.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <intrin.h>
#include <stdlib.h>
#include <math.h>
#include <objbase.h>
#pragma warning(disable:4244 4305 4146 4018 4554 4047 4024 4100 4996 4706 4133)

#define W 2048          // world size (pixels)
#define SW 480          // internal screen width (height follows the monitor aspect)
#define NC 4            // cars in a race
#define FARV 0x7F7F7F7F // "far from the track" marker in the distance map
#define AB 32768        // audio ring buffer (samples)
#define SIN(a) si[(a) & 4095]
#define COS(a) si[((a) & 4095) + 1024]
#define SPF_ASYNC_PURGE 3   // SPF_ASYNC | SPF_PURGEBEFORESPEAK

int _fltused;
__declspec(naked) void _ftol2(void) { __asm {
    push eax
    push eax
    fistp qword ptr [esp]
    pop eax
    pop edx
    ret
} }
__declspec(naked) void _ftol2_sse(void) { __asm jmp _ftol2 }

// car type: sizes in 1/16 pixel, stats 15..90, physics constants (fixed point)
typedef struct { int hl, hw, wu, wv, c0, c1, col, col2, open, sp, ac, gr; } CT;
// car: position / velocity in 1/256 pixel, angle in 1/4096 turn
typedef struct { int x, y, vx, vy, vs, lane, a, prog, t, place; } Car;

static CT ct[64];
static Car car[NC];
static int world[W * W];    // colour map
static int map[W * W];      // (dist^2 << 16 | track index), negative = solid
static int si[5120], sq[32768], px[2048], py[2048];
static int *fb, SH, sx, sy, RH, th, track, carsel, state, cd, rtime, nfin, cv, lp;
static unsigned seed, tseed, aw, eph, sph;
#ifndef SLIM
// speech via the Windows speech API (SAPI 5): ISpVoice::Speak is vtable slot 20.
// SpVoice hands out its ISpVoice pointer as its IUnknown, and IID_IUnknown (mostly zeros) packs far smaller than IID_ISpVoice.
typedef long (__stdcall *SPEAK)(void *, const wchar_t *, unsigned long, void *);
static void ***voice;
static const GUID clsid_spvoice = { 0x96749377, 0x3391, 0x11D2, { 0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96 } };
static const GUID iid_iunknown = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const wchar_t words[] = L"go!\0\0\0one\0\0\0two\0\0\0three\0finish";   // 6 wide chars per word
static void say(const wchar_t *w) { if (voice) ((SPEAK)(*voice)[20])(voice, w, SPF_ASYNC_PURGE, 0); }
#endif
static int camx, camy;
static HDC wdc, mdc;
static HFONT big, sfont;
static char kp[256], sbuf[64];
static MSG msg;
static HWAVEOUT hwo;
static short abuf[AB];
static WAVEFORMATEX wfx = { 1, 1, 32000, 64000, 2, 16, 0 };
static WAVEHDR whdr = { (LPSTR)abuf, AB * 2, 0, 0, WHDR_BEGINLOOP | WHDR_ENDLOOP, -1 };
static MMTIME mmt = { TIME_BYTES };
static BITMAPINFOHEADER bmi = { 40, SW, 0, 1, 32 };
static const float k2pi = 651.8986f, k2pi_inv = 1.f / 651.8986f, k256 = 256;

static const int pal[8] = { 0xe82020, 0x2058f0, 0xf8c818, 0x20b848, 0xf87818, 0xa838e0, 0x20d0e0, 0xf0f0f0 };
// theme colours: background A, background B, road, prop colour (0 = random colours)
static const int thc[8][4] = {
    { 0x2a6a20, 0x5aa838, 0x8c6c4c, 0x1e5a18 },  // garden
    { 0x5a3018, 0xa06434, 0x50545c, 0xf08020 },  // wood table
    { 0xe8e8e0, 0x4868a8, 0x383838, 0xd02020 },  // kitchen tiles
    { 0xc8a868, 0xf0dca0, 0x9a7c5c, 0 },         // beach
    { 0xa8bce0, 0xffffff, 0x7890b8, 0xe8f0ff },  // snow
    { 0x084820, 0x14783c, 0x303030, 0 },         // pool table
    { 0x1c1410, 0xff6010, 0x403838, 0x4a3a30 },  // lava
    { 0x501848, 0x88306c, 0x585858, 0 },         // carpet
};
// theme texture: l = (noise * A + checker * B) / 16 + C * 4
static const signed char tp[8][3] = {
    { 32, 0, -30 }, { 24, 0, -20 }, { 4, 64, 0 }, { 24, 0, -20 }, { 32, 0, -15 }, { 16, 0, 0 }, { 48, 0, -90 }, { 24, 0, -8 },
};
static const char names[] = "GARDEN\0\0TABLE\0\0\0KITCHEN\0BEACH\0\0\0SNOW\0\0\0\0POOL\0\0\0\0LAVA\0\0\0\0CARPET";

#ifdef TEST
#define PLAYER 0
static int tkey, tf;
static HANDLE tlog;
static void shot(const char *nm) {
    static BITMAPFILEHEADER bf = { 0x4d42 };
    DWORD w; HANDLE h = CreateFileA(nm, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    bf.bfSize = 54 + SW * SH * 4; bf.bfOffBits = 54;
    WriteFile(h, &bf, 14, &w, 0); WriteFile(h, &bmi, 40, &w, 0);
    WriteFile(h, fb, SW * SH * 4, &w, 0); CloseHandle(h);
}
static void logs(const char *f, int a, int b, int c, int d) {
    char t[128]; DWORD w; int n = wsprintfA(t, f, a, b, c, d); WriteFile(tlog, t, n, &w, 0);
}
static void wav(const char *nm) {   // dump the last second of audio (oldest sample first)
    static int hd[11] = { 0x46464952, 36 + AB * 2, 0x45564157, 0x20746d66, 16, 0x10001, 32000, 64000, 0x100002, 0x61746164, AB * 2 };
    static short o[AB]; DWORD w; int i; HANDLE h = CreateFileA(nm, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    for (i = 0; i < AB; i++) o[i] = abuf[aw + i & AB - 1];
    WriteFile(h, hd, 44, &w, 0); WriteFile(h, o, AB * 2, &w, 0); CloseHandle(h);
}
#else
#define PLAYER (!i && !c->place)
#endif

static int rnd(void) { seed = seed * 0x343FD + 0x269EC3; return seed >> 17; }

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int shade(int c, int k) {   // scale colour by k/256, clamped
    int r = 0, s;
    for (s = 0; s < 24; s += 8) r |= clampi(((c >> s) & 255) * k >> 8, 0, 255) << s;
    return r;
}


static int ang(float y, float x) {   // atan2 in 1/4096 turns
    int r;
    __asm fld y
    __asm fld x
    __asm fpatan
    __asm fmul k2pi
    __asm fistp r
    return r;
}

static void gen(void) {
    int i, j, x, y, dx, dy, p, m, n, d, t, col, r, kind, l, f8, ys, a[4], ph[4];
    const signed char *q;
    seed = tseed = track * 0x9E3779B1 + 99;
    th = track & 7; q = tp[th];
    for (i = 0; i < 4; i++) { a[i] = rnd() % 62; ph[i] = rnd(); }
    ys = 154 + rnd() % 102;
    f8 = !(rnd() & 3);
    RH = 20 + rnd() % 9;
    __stosd((unsigned long *)map, FARV, W * W);
    for (i = 0; i < 2048; i++) {   // track centre line, stamped into the distance map
        r = 158720;
        for (j = 0; j < 4; j++) r += a[j] * SIN(i * 2 * (j + 2) + ph[j]);
        r >>= 8;
        px[i] = x = 1024 + (COS(i * 2) * r >> 8);
        py[i] = y = 1024 + (((f8 ? SIN(i * 4) * 3 >> 2 : SIN(i * 2)) * r >> 8) * ys >> 8);
        for (dy = -60; dy <= 60; dy++) for (dx = -60; dx <= 60; dx++) {
            p = (y + dy) * W + x + dx;
            m = (dx * dx + dy * dy) << 16 | i;
            if (m < map[p]) map[p] = m;
        }
    }
    for (p = 0; p < W * W; p++) {
        x = p & (W - 1); y = p >> 11;
        m = map[p]; t = m & 0xffff; d = sq[m >> 16];
        n = 128 + (SIN(x * 11 + SIN(y * 9 + tseed) * 2) + SIN(y * 13 + SIN(x * 7) * 2) >> 2)
#ifndef SLIM
            + (SIN(x * 53 + SIN(y * 47) * 3) >> 4)   // fine texture detail
#endif
            ;
        l = (n * q[0] + ((x ^ y) & 64) * q[1]) / 16 + q[2] * 4;
        l = clampi(l, 0, 256);
        col = shade(thc[th][0], 256 - l) + shade(thc[th][1], l);
        if (d < RH + 10) col = shade(col, 128 + (d - RH) * 12);
        if (d < RH + 4) col = t & 4 ? 0xe02818 : 0xf0f0f0;
        if (d < RH) {
            col = shade(thc[th][2], 200 + n / 3);
            if (d < 2 && t & 8) col = 0xd8d8d0;
            if (t < 6) col = (x ^ y) & 4 ? 0xffffff : 0x181818;
        }
        world[p] = m == FARV ? shade(col, 160) : col;
    }
    for (i = 0; i < 400; i++) {   // scenery: shaded balls with shadows, outside the fence
        x = 40 + rnd() % 1968; y = 40 + rnd() % 1968; r = 7 + (rnd() & 15);
        col = thc[th][3]; if (!col) col = pal[rnd() & 7];
        kind = rnd() & 1;
        if (map[y * W + x] == FARV)
            for (dy = -r; dy <= r; dy++) for (dx = -r; dx <= r; dx++) {
                d = dx * dx + dy * dy; p = (y + dy) * W + x + dx;
                if (d < r * r) {
                    m = p + r / 2 * W + r / 3;
                    world[m] = shade(world[m], 140);
                    l = (sq[r * r - d] * 180 - dx * 128 - dy * 154) / r;
                    world[p] = l > 250 ? -1 : shade(kind ? 0x606060 : col, l + 40);
                }
            }
    }
}

static int carpix(CT *k, int u, int v) {   // car shape in car space (1/16 px), -1 = transparent
    int au = abs(u), av = abs(v), c;
    if (abs(au - k->wu) < 29 && abs(av - k->wv) < 19) return 0x1a1a1a;
    if (au >= k->hl || av >= k->hw || au + av > k->hl + k->hw - 35) return -1;
    c = av < 14 ? k->col2 : k->col;
    if (u > k->c0 && u < k->c1 && av < k->hw - 14) c = 0x1c2838;
    if (av > k->hw - 29 && au > k->hl - 22) c = u > 0 ? 0xffffa0 : 0xff2010;
    return shade(c, 320 - av * 160 / k->hw);
}

static void drawcar(CT *k, int cx, int cy, int a, int pass) {
    int c = COS(a), s = SIN(a), dx, dy, X, Y, col, *p;
    if (!pass) { cx += 2; cy += 3; }
    for (dy = -11; dy <= 11; dy++) for (dx = -11; dx <= 11; dx++) {
        X = cx + dx; Y = cy + dy;
        if ((unsigned)X < SW && (unsigned)Y < (unsigned)SH && (col = carpix(k, (dx * c + dy * s) >> 4, (dy * c - dx * s) >> 4)) >= 0) {
            p = fb + Y * SW + X; *p = pass ? col : shade(*p, 128);
        }
    }
}


static void txt(int x, int y, int col, const char *fmt, ...) {   // col bit 24 = big font
    int n = wvsprintfA(sbuf, fmt, (va_list)(&fmt + 1));
    SelectObject(mdc, col >> 24 ? big : sfont);
    SetTextColor(mdc, 0); TextOutA(mdc, x + 2, y + 2, sbuf, n);
    SetTextColor(mdc, col & 0xffffff); TextOutA(mdc, x, y, sbuf, n);
}

static int key(int k) {
#ifdef TEST
    return k == tkey;
#else
    return GetAsyncKeyState(k) < 0;
#endif
}
static int hit(int k) { int d = key(k), r = d > kp[k]; kp[k] = d; return r; }

static void tick(void) {
    int i, j, q, m, d, ix, iy, fx, fy, vf, vs, s, g, ex, ey, e;
    Car *c, *o; CT *k;
    camx += car->x + car->vx * 24 - camx >> 4;   // smooth follow camera (also pans to a new grid)
    camy += car->y + car->vy * 24 - camy >> 4;
    if (!state) {   // on the grid: pick track and car, Enter starts the countdown
        if (hit(VK_ESCAPE)) ExitProcess(0);
        if (i = hit(VK_RIGHT) - hit(VK_LEFT)) { track = track + i & 255; gen(); }
        carsel = carsel + hit(VK_UP) - hit(VK_DOWN) & 63;
        cd = 256; rtime = nfin = 0;
        for (i = 0; i < NC; i++) {   // 4 cars on the grid just past the line, player last
            c = car + i; j = 8 + i * 10;
            c->x = px[j] + (i & 1) * 16 - 8 << 8; c->y = py[j] << 8;
            c->a = ang(py[j + 4] - py[j], px[j + 4] - px[j]);
            c->vx = c->vy = 0; c->prog = j; c->place = 0;
            c->t = i ? track * 7 + i * 13 & 63 : carsel;
            c->lane = i * 2 - 3;
        }
#ifdef AUTOSTART
        state = 1;   // automated check: start the race immediately
#else
        state = hit(VK_RETURN);
#endif
        return;
    }
    if (hit(VK_ESCAPE)) state = 0;
#ifdef SLIM
    if (cd) { if (!(cd & 63)) cv = 8000; cd--; }   // countdown ticks on the noise channel
#else
    if (cd) { if (!(cd & 63)) say(words + (cd >> 6) * 6 - 6); cd--; }   // "three, two, one, go!"
#endif
    if (cd < 64 && !car->place) rtime++;
    for (i = 0; i < NC; i++) {
        c = car + i; k = ct + c->t;
        fx = COS(c->a); fy = SIN(c->a);
        vf = c->vx * fx + c->vy * fy >> 8;
        vs = c->vy * fx - c->vx * fy >> 8;
        ix = c->x >> 8; iy = c->y >> 8;
        if (PLAYER) { s = (key(VK_RIGHT) - key(VK_LEFT)) * 64; g = (key(VK_UP) - key(VK_DOWN)) * 4; }
        else {   // AI: steer to a point ahead on its own racing line
            q = c->prog + 8 + (vf >> 6) & 2047; j = q + 4 & 2047;
            ex = px[q] - (py[j] - py[q]) * c->lane / 4 - ix;
            ey = py[q] + (px[j] - px[q]) * c->lane / 4 - iy;
            e = fx * ey - fy * ex >> 8;
            s = e * 16;
            g = (fx * ex + fy * ey >> 8) < abs(e) * 2 && vf > 640 ? -1 : 4;
            if (i && c->prog > car->prog + 40) g = 3;
        }
        if (cd > 64) s = g = 0;
        c->a += clampi(s, -64, 64) * clampi(vf, -512, 512) * (k->gr + 160) / 5 >> 15;
        m = map[iy * W + ix];
        e = 12 + k->ac / 4;
        vf = (vf + g * e / 4) * (4096 - e * 4096 / (900 + k->sp * 6) - ((m >> 16) > RH * RH) * 123) >> 12;
        e = 192 - k->gr;
        c->vs = vs = vs * (th == 4 ? e / 4 + 180 : e) >> 8;
        c->vx = fx * vf - fy * vs >> 8; c->vy = fy * vf + fx * vs >> 8;
        ex = c->x + c->vx; ey = c->y + c->vy;
        if ((unsigned)map[(ey >> 8) * W + (ex >> 8)] >= FARV && (unsigned)m < FARV) { c->vx = -c->vx / 2; c->vy = -c->vy / 2; if (!i) cv = 6000; }
        else { c->x = ex; c->y = ey; }
        if (abs(vs) > 192) for (j = -3; j < 4; j += 6) {   // skid marks
            q = (c->y - fy * 5 + fx * j >> 8) * W + (c->x - fx * 5 - fy * j >> 8);
            world[q] = shade(world[q], 200);
        }
        d = (m & 2047) - c->prog & 2047;   // progress: nearest centre-line index from the map
        if (d < 64) c->prog += d;
        if (c->prog >= 3 * 2048 && !c->place) {
            c->place = ++nfin;
#ifndef SLIM
            if (!i) say(words + 24);   // "finish"
#endif
        }
    }
    for (i = 0; i < NC; i++) for (j = i + 1; j < NC; j++) {   // soft car-car collisions
        c = car + i; o = car + j;
        ex = o->x - c->x >> 8; ey = o->y - c->y >> 8; e = ex * ex + ey * ey;
        if (e < 144) {
            e = 144 - e >> 1;
            c->vx -= ex * e; c->vy -= ey * e; o->vx += ex * e; o->vy += ey * e;
            if (!i) cv = 3000;
        }
    }
    if (car->place && hit(VK_RETURN)) { state = 0; if (car->place == 1) { track = track + 1 & 255; gen(); } }
}

static void render(void) {
    int i, x, y, ox, oy, pass;
    Car *c;
    ox = clampi((camx >> 8) - SW / 2, 0, W - SW); oy = clampi((camy >> 8) - SH / 2, 0, W - SH);
    for (y = 0; y < SH; y++) __movsd((unsigned long *)fb + y * SW, (unsigned long *)world + (oy + y) * W + ox, SW);
    for (pass = 0; pass < 2; pass++) for (i = NC - 1; i >= 0; i--) {
        c = car + i; drawcar(ct + c->t, (c->x >> 8) - ox, (c->y >> 8) - oy, c->a, pass);
    }
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {   // minimap
        oy = world[(y << 16) + (x << 5)];
        ox = (SH - 68 + y) * SW + SW - 68 + x;
        fb[ox] = (fb[ox] >> 1 & 0x7f7f7f) + (oy >> 1 & 0x7f7f7f);
    }
    if (state) {
        for (i = x = 0; i < NC; i++) {
            c = car + i;
            oy = (SH - 68 + (c->y >> 13)) * SW + SW - 68 + (c->x >> 13);
            fb[oy] = fb[oy + 1] = fb[oy + SW] = fb[oy + SW + 1] = i ? ct[c->t].col : -1;
            x += c->prog > car->prog;
        }
        if (car->place) x = car->place - 1;
        y = car->prog >> 11;
        txt(64, 4, 0xffffff, "LAP %d/3 %d.%d", (y > 2 ? 2 : y) + 1, rtime / 62, rtime * 10 / 62 % 10);
        txt(SW - 30, 0, 0x100ffff, "P%d", x + 1);
        if (cd) txt(SW / 2, SH / 2 - 40, 0x100ffff, cd > 64 ? "%d" : "GO!", cd - 1 >> 6);
        else if (car->place) txt(SW / 2, SH / 2 - 40, 0x100ffff, "FINISH");
    } else {
        x = SW / 2;
        txt(x, 4, 0x100ffff, "TINY TURBO");
        txt(x, 40, 0xffffff, "< TRACK %d: %s >", track + 1, names + th * 8);
        txt(x, 58, 0xffffff, "- CAR %d +", carsel + 1);
        txt(x, 76, 0xffffff, "SPEED %d ACCEL %d GRIP %d", ct[carsel].sp, ct[carsel].ac, ct[carsel].gr);
        txt(x, SH - 36, 0x100ffff, "ENTER");
    }
    StretchBlt(wdc, 0, 0, sx, sy, mdc, 0, 0, SW, SH, SRCCOPY);
    GdiFlush();
}

static void audio(void) {
    int s, n, ef = 0, sk = 0;
    waveOutGetPosition(hwo, &mmt, sizeof mmt);
    if (state) {
        ef = (abs(car->vx) + abs(car->vy)) * 20000 + 5000000;
        sk = clampi(abs(car->vs) * 24 - 3000, 0, 4000);
    }
    while (aw < mmt.u.cb / 2 + 2400) {
        n = rnd() - 16384;
        eph += ef;
        s = (int)(eph >> 19) - 4096;                                     // engine: saw
        sph += 120000000 + n * 2000;
        s += (int)sph < 0 ? sk : -sk;                                    // tyre screech
        s += n * cv >> 14; cv = cv * 2047 >> 11;                         // crash noise
        lp += s - lp >> 2;
        abuf[aw++ & (AB - 1)] = lp;
    }
}


void WinMainCRTStartup(void) {
    int i, a, b, g; unsigned t0; CT *k;
    sx = GetSystemMetrics(SM_CXSCREEN); sy = GetSystemMetrics(SM_CYSCREEN);
#ifdef TEST
    sx = 960; sy = 540;
    tlog = CreateFileA("log.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    wdc = GetDC(CreateWindowExA(0, "static", 0, WS_POPUP, 0, 0, sx, sy, 0, 0, 0, 0));
#else
    wdc = GetDC(CreateWindowExA(WS_EX_TOPMOST, "static", 0, WS_POPUP | WS_VISIBLE, 0, 0, sx, sy, 0, 0, 0, 0));
    ShowCursor(0);
#endif
    bmi.biHeight = -(SH = SW * sy / sx);
    SelectObject(mdc = CreateCompatibleDC(0), CreateDIBSection(0, (BITMAPINFO *)&bmi, 0, (void **)&fb, 0, 0));
    SetBkMode(mdc, TRANSPARENT);
    SetTextAlign(mdc, TA_CENTER);
    sfont = SelectObject(mdc, big = CreateFontA(32, 0, 0, 0, 900, 1, 0, 0, 0, 0, 0, NONANTIALIASED_QUALITY, 0, 0));
#if !defined(TEST) && !defined(AUTOSTART)
    waveOutOpen(&hwo, WAVE_MAPPER, &wfx, 0, 0, 0);
    waveOutPrepareHeader(hwo, &whdr, sizeof whdr);
    waveOutWrite(hwo, &whdr, sizeof whdr);
#endif
    timeBeginPeriod(1);
#if !defined(SLIM) && !defined(TEST)
    CoInitializeEx(0, COINIT_MULTITHREADED);
    CoCreateInstance(&clsid_spvoice, 0, CLSCTX_ALL, &iid_iunknown, (void **)&voice);
#ifdef AUTOSTART
    if (voice) ((long (__stdcall *)(void *, unsigned short))(*voice)[30])(voice, 0);   // SetVolume(0): silent check
#endif
#endif
    for (i = 0; i < 32768; i++) {   // integer sqrt and sine tables
        sq[i] = sqrt(i);
        __asm fild i
        __asm fmul k2pi_inv
        __asm fsin
        __asm fmul k256
        __asm fistp a
        if (i < 5120) si[i] = a;
    }
    for (i = 0; i < 64; i++) {   // 64 procedurally designed cars
        k = ct + i; seed = i * 0x2545F491 + 7;
        k->hl = 104 + (rnd() & 47);
        k->hw = 51 + (rnd() & 15);
        k->open = rnd() & 1;
        k->wv = k->hw + (k->open ? 19 : -10);
        k->wu = k->hl - 38;
        k->c0 = -24 - (rnd() & 31); k->c1 = k->c0 + 40 + (rnd() & 31);
        k->col = pal[rnd() & 7]; k->col2 = pal[rnd() & 7];
        k->sp = a = 20 + rnd() % 60;
        k->ac = b = 20 + rnd() % 60;
        k->gr = g = clampi(150 - a - b, 15, 90);
    }
#ifdef TEST
    track = TTRACK;
#endif
    gen();
    t0 = timeGetTime();
    for (;;) {
        PeekMessageA(&msg, 0, 0, 0, PM_REMOVE);
#ifdef TEST
        tf++; tkey = 0;
        mmt.u.cb = tf * 1024;   // fake audio clock: 512 samples per tick
        if (tf == 170) wav("s_beep1.wav");
        if (tf == 230) wav("s_beep2.wav");
        if (tf == 2) shot("s_menu.bmp");
        if (tf == 4) tkey = VK_RETURN;
        if (tf == 150) shot("s_count.bmp");
        if (tf == 600) shot("s_race1.bmp");
        if (tf == 1500) shot("s_race2.bmp");
        if (tf % 500 == 0) logs("tf=%d prog: %d %d %d", tf, car[0].prog, car[1].prog, car[2].prog), logs(" %d\r\n", car[3].prog, 0, 0, 0);
        if (nfin == NC || tf > 20000) {
            logs("RH=%d rtime=%d nfin=%d\r\n", RH, rtime, nfin, 0);
            for (i = 0; i < NC; i++) logs("car %d place %d prog %d type %d\r\n", i, car[i].place, car[i].prog, car[i].t);
            shot("s_end.bmp");
            ExitProcess(0);
        }
#else
        if (timeGetTime() - t0 < 16) { Sleep(1); continue; }
        t0 += 16;
#endif
        tick();
        render();
        audio();
        if (timeGetTime() - t0 > 200) t0 = timeGetTime();
    }
}
