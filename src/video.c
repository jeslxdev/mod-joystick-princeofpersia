/* Prince of Persia: The Sands of Time - imagem
 *
 * - icones do controle no lugar dos nomes de teclas nos textos do jogo;
 * - resolucao do monitor e campo de visao corrigido em tela larga;
 * - filtro anisotropico, suavizacao de serrilhado, nitidez e cor;
 * - trava de 60 quadros por segundo (acima disso a fisica do jogo falha).
 *
 * Tudo depende de enderecos do POP.EXE v181 da Steam: em outro executavel nada e instalado.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "mod.h"
#include "shaders/shaders.h"

#define PI 3.14159265358979
#define AT(t, a) (*(t *)(a))
#define SAFE_RELEASE(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)

/* POP.EXE v181 */
#define POP_SETTINGS   0x0080C0C4u   /* ponteiro; +0x90 largura, +0x94 altura */
#define POP_DISPLAY    0x009EC518u   /* ponteiro; +0xA4/+0xA8 tamanho, +0xCC camera */
#define POP_PROJ_X     0x00AEBFE0u   /* projecao em uso: elementos [0][0] e [1][1] */
#define POP_PROJ_Y     0x00AEBFF4u
#define POP_VIDEO_ON   0x00AF44D8u   /* filme tocando */
#define POP_TOKEN_TEXT 0x0041A510u
#define POP_WORD_LEN   0x00426F00u
#define POP_WORD       0x00426F20u
#define POP_GLYPH      0x0043E7A0u
#define POP_TAN        0x00729824u
#define POP_FRUSTUM    0x004381E0u
#define POP_D3DCREATE  0x0073CAC6u

static struct {
    int icons, iconSize, width, height, autoRes, fov, aniso, aa, sharp, vivid, contrast, fps, capture, subSize, subBox;
} cfg;

/* ------------------------------------------------------- icones no texto */

/* Os icones viajam no texto do jogo como codigos de controle, que a fonte desenha como
 * espaco. O jogo mede e posiciona o "caractere"; aqui so se guarda o lugar e desenha-se
 * o icone por cima no fim do quadro. */
#define CH_ICON  0x0E                         /* 0x0E..0x1B */
#define CH_BLANK 0x1F                         /* no lugar dos colchetes em volta do icone */
#define isIcon(c) ((BYTE)(c) >= CH_ICON && (BYTE)(c) < CH_ICON + IC_COUNT)

typedef struct { float x0, y0, x1, y1; BYTE icon, alpha; } IconDraw;     /* 0..1 da tela */
static IconDraw g_draw[64];
static int g_drawn, g_iconsOn, g_iconTotal;

static BOOL wideIcon(int i) { return i == IC_LB || i == IC_RB || i == IC_LT || i == IC_RT; }
static double iconSide(int i) { return (wideIcon(i) ? 1.45 : 1.25) * cfg.iconSize / 100.0; }

static const char *iconText(int icon)
{
    static char s[IC_COUNT][2];
    s[icon][0] = (char)(CH_ICON + icon);
    return s[icon];
}

static const char *__cdecl H_tokenText(int token)
{
    static const struct { char c; BYTE action; } T[] = {
        {'A',0},{'B',1},{'C',2},{'D',3},{'L',6},{'R',7},{'l',4},{'r',5} };
    size_t i; int ic = -1;
    if (g_iconsOn) {
        if ((char)token == 'M') ic = actionIcon(0x25) >= 0 ? IC_MOVE : -1;
        for (i = 0; i < ARRAYSIZE(T); i++) if (T[i].c == (char)token) ic = actionIcon(T[i].action);
        if (ic >= 0) return iconText(ic);
    }
    return ((const char *(__cdecl *)(int))POP_TOKEN_TEXT)(token);
}
/* Palavra 3 = "controle da camera" (o mouse, nas instrucoes do jogo). */
static BOOL camWord(int n) { return n == 3 && g_iconsOn && actionIcon(0x29) >= 0; }
static const char *__cdecl H_word(int n)
{
    return camWord(n) ? iconText(IC_CAM) : gameText(((const char *(__cdecl *)(int))POP_WORD)(n));
}
static int __cdecl H_wordLen(int n) { return lstrlenA(H_word(n)); }

/* Pixel do texto do jogo -> 0..1 da tela, pela mesma conta que o jogo faz: desprojeta com a
 * camera e projeta com a matriz enviada ao Direct3D (em tela larga as duas diferem). */
static BOOL toScreen(double x, double y, float *sx, float *sy)
{
    BYTE *cam = AT(BYTE *, POP_DISPLAY);
    double fx, fy, vx, vy;
    if (!cam) return FALSE;
    cam += 0xCC;
    fx = AT(float, cam + 0x14); fy = AT(float, cam + 0x18);
    if (!fx || !fy) return FALSE;
    if (cam[0] & 1) { x += AT(int, cam + 0x3C); y += AT(int, cam + 0x40); }
    vx = (x - AT(float, cam + 0x1C)) / fx;
    vy = (AT(float, cam + 0x20) - y) / fy;
    *sx = (float)((1 + vx * AT(float, POP_PROJ_X)) / 2);
    *sy = (float)((1 - vy * AT(float, POP_PROJ_Y)) / 2);
    return TRUE;
}

/* Quanto a mais o eixo vertical e ampliado em relacao ao horizontal, em pixels da tela. */
static double yStretch(void)
{
    float x0, y0, x1, y1; BYTE *set = AT(BYTE *, POP_SETTINGS); double r;
    if (!set || !AT(int, set + 0x90) || !toScreen(0, 0, &x0, &y0) || !toScreen(100, 100, &x1, &y1) || x1 == x0) return 1;
    r = fabs((y1 - y0) * AT(int, set + 0x94)) / fabs((x1 - x0) * AT(int, set + 0x90));
    return r > 0.3 && r < 3 ? r : 1;
}

/* Letra ja medida pelo jogo: +0 caractere, +8 largura, +10 altura (16 bytes cada). */
static void __cdecl onMeasure(BYTE *e, BYTE *end)
{
    static BYTE *last; int h = AT(short, e + 10);
    BYTE *prev = last; last = NULL;
    if (h <= 0) return;
    if (isIcon(e[0])) {
        AT(short, e + 8) = (short)(h * (iconSide(e[0] - CH_ICON) + 0.12) * yStretch() + 0.5);
        last = e;
    } else if ((e[0] == '[' && e + 16 < end && isIcon(e[16])) || (e[0] == ']' && prev && prev == e - 16) || e[0] == CH_BLANK) {
        e[0] = CH_BLANK; AT(short, e + 8) = (short)(h * 0.08 + 0.5);
    }
}

/* Argumentos de 0x43E7A0: indice, x1, y1, x2, y2, z, cor, uv, material. */
static void __cdecl onGlyph(const BYTE *e, const int *a)
{
    IconDraw *d; float x0, y0, x1, y1, t; double cx, cy, hw, hh, side; int icon; BYTE *set;
    if (!isIcon(e[0]) || g_drawn >= (int)ARRAYSIZE(g_draw)) return;
    if (!toScreen((short)a[1], (short)a[2], &x0, &y0) || !toScreen((short)a[3], (short)a[4], &x1, &y1)) return;
    if (x1 < x0) { t = x0; x0 = x1; x1 = t; }
    if (y1 < y0) { t = y0; y0 = y1; y1 = t; }
    icon = e[0] - CH_ICON; side = iconSide(icon); set = AT(BYTE *, POP_SETTINGS);
    cx = (x0 + x1) / 2; cy = (y0 + y1) / 2;
    hh = (y1 - y0) * side / 2;
    hw = hh * AT(int, set + 0x94) / AT(int, set + 0x90);          /* quadrado na tela */
    d = &g_draw[g_drawn++];
    d->x0 = (float)(cx - hw); d->x1 = (float)(cx + hw);
    d->y0 = (float)(cy - hh); d->y1 = (float)(cy + hh);
    d->icon = (BYTE)icon; d->alpha = (BYTE)((DWORD)a[6] >> 24);
    if (g_iconTotal++ < 16) logf_("icone %d em %.3f,%.3f-%.3f,%.3f cor %08x", icon, d->x0, d->y0, d->x1, d->y1, a[6]);
}

/* ------------------------------------------------------ campo de visao */

/* O jogo mantem fixo o angulo horizontal e, em tela larga, corta em cima e embaixo. Alargar
 * o angulo devolve a altura original e mostra mais dos lados. */
static double fovScale(void)
{
    BYTE *set = AT(BYTE *, POP_SETTINGS); int w, h;
    if (!cfg.fov || !set) return 1;
    w = AT(int, set + 0x90); h = AT(int, set + 0x94);
    return w > 0 && h > 0 && h * 4 < w * 3 ? 0.75 * w / h : 1;
}
static double __cdecl H_tan(double x) { return ((double (__cdecl *)(double))POP_TAN)(x) * fovScale(); }

/* O volume de corte dos objetos sai do mesmo angulo: sem isto eles sumiriam nas laterais. */
static void __cdecl H_frustum(BYTE *cam)
{
    float fov = AT(float, cam + 0x0C); double k = fovScale();
    if ((cam[0] & 1) && k > 1 && fov > 0 && fov < 3.1f) AT(float, cam + 0x0C) = (float)(2 * atan(k * tan(fov / 2)));
    ((void (__cdecl *)(BYTE *))POP_FRUSTUM)(cam);
    AT(float, cam + 0x0C) = fov;
}

/* ----------------------------------------------------- 60 quadros/segundo */

static double now(void)
{
    static LARGE_INTEGER f; LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
}

/* Espera ate "until": dorme no temporizador de alta resolucao e termina girando, porque o
 * Windows acorda com ate meio milissegundo de atraso. */
static void waitUntil(double until)
{
    typedef HANDLE (WINAPI *Create)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
    static HANDLE timer; static BOOL tried; double left;
    if (!tried) {
        Create f = (Create)(void *)GetProcAddress(GetModuleHandleA("kernel32"), "CreateWaitableTimerExW");
        tried = TRUE;
        if (f) timer = f(NULL, NULL, 2 /* HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
        logf_("temporizador de alta resolucao: %s", timer ? "sim" : "nao");
    }
    while ((left = until - now()) > 0) {
        if (timer && left > 0.0012) {
            LARGE_INTEGER due; due.QuadPart = -(LONGLONG)((left - 0.0008) * 1e7);
            if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) { WaitForSingleObject(timer, 50); continue; }
        }
        YieldProcessor();
    }
}

static BOOL g_vsyncPaces;       /* o proprio monitor ja da o ritmo de cfg.fps */

static void limiter(void)
{
    static double next, start, last, worst; static int frames; double t, step;
    if (cfg.fps) {
        /* Com o monitor ditando o ritmo, a trava fica um pouco acima: serve so para quando o
         * driver desliga a sincronia vertical, sem perder um quadro por diferenca de relogio. */
        step = 1.0 / (g_vsyncPaces ? cfg.fps * 1.02 : cfg.fps);
        t = now();
        /* Atrasou: recomecar a contagem daqui em vez de apressar os proximos quadros. */
        if (t > next + 0.0015 || next > t + 1) next = t; else waitUntil(next);
        next += step;
    }
    t = now();
    if (last && t - last > worst) worst = t - last;
    last = t; frames++;
    if (!start || t - start > 60) { start = t; frames = 0; worst = 0; }
    else if (t - start >= 10) {
        logf_("fps %.2f, quadro mais longo %.1f ms, icones %d", frames / (t - start), worst * 1000, g_iconTotal);
        start = t; frames = 0; worst = 0;
    }
}

/* ------------------------------------------------------------- desenho */

typedef struct { float x, y, z; D3DCOLOR c; float u, v; } Vtx;
#define FVF (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)

static IDirect3DDevice9 *g_dev;
static IDirect3DTexture9 *g_copy, *g_atlas;
static IDirect3DStateBlock9 *g_state;
static IDirect3DVertexShader9 *g_vs;
static IDirect3DPixelShader9 *g_psPost, *g_psIcon;
static BOOL g_postBad;
static DWORD g_maxAniso;

typedef HRESULT (WINAPI *PresentFn)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
typedef HRESULT (WINAPI *ResetFn)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);
typedef HRESULT (WINAPI *SamplerFn)(IDirect3DDevice9 *, DWORD, D3DSAMPLERSTATETYPE, DWORD);
typedef HRESULT (WINAPI *CreateFn)(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *, IDirect3DDevice9 **);
static PresentFn o_Present; static ResetFn o_Reset; static SamplerFn o_Sampler; static CreateFn o_Create;

#define CELL  128
#define GRID  4
#define ATLAS (CELL * GRID)

static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static double sdBox(double x, double y, double w, double h, double r)
{
    double ax = fabs(x) - w + r, ay = fabs(y) - h + r, mx = ax > 0 ? ax : 0, my = ay > 0 ? ay : 0;
    return sqrt(mx * mx + my * my) + (ax > ay ? (ax < 0 ? ax : 0) : (ay < 0 ? ay : 0)) - r;
}
/* Triangulo apontando para fora do centro, a "at" de distancia, na direcao (dx,dy). */
static double sdArrow(double x, double y, double dx, double dy, double at)
{
    double a = x * dx + y * dy - at, b = fabs(x * dy - y * dx);
    double e = (a + b * 0.9) / 1.35 - 0.09, base = -a - 0.02;
    return e > base ? e : base;
}

/* Cobertura (0..255) de um texto no centro de uma celula; "size" = altura relativa. */
static void drawText(BYTE *out, const char *s, double size)
{
    BITMAPINFO bi; DWORD *bits; HDC dc; HBITMAP bmp; HFONT font; int n = CELL * 4, x, y, i, j; SIZE sz; TEXTMETRICA tm;
    memset(out, 0, CELL * CELL); memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = n; bi.bmiHeader.biHeight = -n;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    dc = CreateCompatibleDC(NULL);
    if (!dc) return;
    bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    font = CreateFontA(-(int)(n * size), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
    if (bmp && font) {
        SelectObject(dc, bmp); SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
        GetTextExtentPoint32A(dc, s, lstrlenA(s), &sz); GetTextMetricsA(dc, &tm);
        /* centraliza pela altura das maiusculas, ~0,7 do tamanho da fonte */
        TextOutA(dc, (n - sz.cx) / 2, (int)(n / 2 + n * size * 0.35 - tm.tmAscent), s, lstrlenA(s));
        GdiFlush();
        for (y = 0; y < CELL; y++) for (x = 0; x < CELL; x++) {
            int sum = 0;
            for (j = 0; j < 4; j++) for (i = 0; i < 4; i++) sum += bits[(y * 4 + j) * n + x * 4 + i] & 0xFF;
            out[y * CELL + x] = (BYTE)(sum / 16);
        }
    }
    DeleteDC(dc);
    if (font) DeleteObject(font);
    if (bmp) DeleteObject(bmp);
}

typedef struct { double r, g, b, a; } Px;
static void over(Px *p, DWORD rgb, double cov)
{
    cov = clamp01(cov);
    p->r = p->r * (1 - cov) + (rgb >> 16 & 255) / 255.0 * cov;
    p->g = p->g * (1 - cov) + (rgb >> 8 & 255) / 255.0 * cov;
    p->b = p->b * (1 - cov) + (rgb & 255) / 255.0 * cov;
    p->a = p->a * (1 - cov) + cov;
}

static void drawIcon(DWORD *dst, int icon)
{
    static const struct { const char *t; double size; DWORD color; } S[IC_COUNT] = {
        {"A",0.62,0x7BD14F},{"B",0.62,0xF0524B},{"X",0.62,0x4CA0F5},{"Y",0.62,0xF7C933},
        {"LT",0.42,0},{"RT",0.42,0},{"LB",0.42,0},{"RB",0.42,0},{"",0,0},{"",0,0},
        {"LS",0.40,0},{"RS",0.40,0},{"L",0.42,0},{"R",0.42,0} };
    const DWORD DARK = 0x17191D, LIGHT = 0xF1F3F5;
    BYTE *txt = HeapAlloc(GetProcessHeap(), 0, CELL * CELL); int px, py;
    if (!txt) return;
    if (S[icon].t[0]) drawText(txt, S[icon].t, S[icon].size); else memset(txt, 0, CELL * CELL);
    for (py = 0; py < CELL; py++) for (px = 0; px < CELL; px++) {
        double x = (px + 0.5) / CELL * 2 - 1, y = (py + 0.5) / CELL * 2 - 1, k = CELL / 2.0, d, e; Px p = {0,0,0,0};
        double r = sqrt(x * x + y * y);
        #define COV(sd) (0.5 - (sd) * k)
        if (icon <= IC_Y) {
            d = r - 0.94;
            over(&p, DARK, COV(d)); over(&p, S[icon].color, COV(fabs(d + 0.09) - 0.055));
            over(&p, S[icon].color, txt[py * CELL + px] / 255.0);
        } else if (wideIcon(icon)) {
            BOOL trig = icon == IC_LT || icon == IC_RT, left = icon == IC_LT || icon == IC_LB;
            double sx = left ? x : -x;
            /* gatilho: canto de fora bem arredondado; botao de ombro: retangulo baixo */
            if (trig) d = sx < 0 && y < 0 ? sdBox(x, y, 0.94, 0.74, 0.62) : sdBox(x, y, 0.94, 0.74, 0.22);
            else      d = sx < 0 && y < 0 ? sdBox(x, y, 0.94, 0.56, 0.46) : sdBox(x, y, 0.94, 0.56, 0.22);
            over(&p, DARK, COV(d)); over(&p, LIGHT, COV(d + 0.07));
            over(&p, DARK, txt[py * CELL + px] / 255.0);
        } else if (icon == IC_START || icon == IC_BACK) {
            d = r - 0.94;
            over(&p, DARK, COV(d)); over(&p, LIGHT, COV(fabs(d + 0.08) - 0.04));
            if (icon == IC_START) {
                e = sdBox(x, y, 0.42, 0.055, 0.05); d = sdBox(x, y - 0.27, 0.42, 0.055, 0.05); if (d < e) e = d;
                d = sdBox(x, y + 0.27, 0.42, 0.055, 0.05); if (d < e) e = d;
                over(&p, LIGHT, COV(e));
            } else {
                over(&p, LIGHT, COV(fabs(sdBox(x + 0.13, y + 0.13, 0.32, 0.26, 0.04)) - 0.045));
                d = sdBox(x - 0.13, y - 0.13, 0.32, 0.26, 0.04);
                over(&p, DARK, COV(d)); over(&p, LIGHT, COV(fabs(d) - 0.045));
            }
        } else {
            BOOL move = icon == IC_MOVE || icon == IC_CAM;
            d = r - 0.94; over(&p, DARK, COV(d));
            if (move) {
                e = sdArrow(x, y, 1, 0, 0.70); d = sdArrow(x, y, -1, 0, 0.70); if (d < e) e = d;
                d = sdArrow(x, y, 0, 1, 0.70); if (d < e) e = d;
                d = sdArrow(x, y, 0, -1, 0.70); if (d < e) e = d;
                over(&p, LIGHT, COV(e)); over(&p, LIGHT, COV(r - 0.52));
            } else over(&p, LIGHT, COV(r - 0.74));
            over(&p, DARK, txt[py * CELL + px] / 255.0);
        }
        #undef COV
        dst[py * CELL + px] = (DWORD)(p.a * 255 + 0.5) << 24 | (DWORD)(p.r * 255 + 0.5) << 16
                            | (DWORD)(p.g * 255 + 0.5) << 8 | (DWORD)(p.b * 255 + 0.5);
    }
    HeapFree(GetProcessHeap(), 0, txt);
}

static void makeAtlas(void)
{
    DWORD *px, *cell; int i, y, level, n = ATLAS, x, c; D3DLOCKED_RECT lr;
    if (FAILED(IDirect3DDevice9_CreateTexture(g_dev, ATLAS, ATLAS, 5, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_atlas, NULL))) return;
    px = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ATLAS * ATLAS * 4);
    cell = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, CELL * CELL * 4);
    if (px && cell) {
        for (i = 0; i < IC_COUNT; i++) {
            drawIcon(cell, i);
            for (y = 0; y < CELL; y++)
                memcpy(px + (i / GRID * CELL + y) * ATLAS + i % GRID * CELL, cell + y * CELL, CELL * 4);
        }
        for (level = 0; level < 5; level++, n /= 2) {
            if (level)      /* metade do tamanho pela media de cada 4 pixels */
                for (y = 0; y < n; y++) for (x = 0; x < n; x++) {
                    DWORD *s = px + y * 2 * n * 2 + x * 2, v = 0;
                    for (c = 0; c < 32; c += 8)
                        v |= (((s[0] >> c & 255) + (s[1] >> c & 255) + (s[n*2] >> c & 255) + (s[n*2+1] >> c & 255) + 2) / 4) << c;
                    px[y * n + x] = v;
                }
            if (FAILED(IDirect3DTexture9_LockRect(g_atlas, level, &lr, NULL, 0))) break;
            for (y = 0; y < n; y++) memcpy((BYTE *)lr.pBits + y * lr.Pitch, px + y * n, n * 4);
            IDirect3DTexture9_UnlockRect(g_atlas, level);
        }
    }
    if (px) HeapFree(GetProcessHeap(), 0, px);
    if (cell) HeapFree(GetProcessHeap(), 0, cell);
}

static void quad(Vtx *v, double x0, double y0, double x1, double y1, double u0, double v0, double u1, double v1, BYTE a)
{
    static const BYTE K[6][2] = {{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}}; int i;
    for (i = 0; i < 6; i++) {
        v[i].x = (float)((K[i][0] ? x1 : x0) * 2 - 1); v[i].y = (float)(1 - (K[i][1] ? y1 : y0) * 2); v[i].z = 0;
        v[i].u = (float)(K[i][0] ? u1 : u0); v[i].v = (float)(K[i][1] ? v1 : v0);
        v[i].c = (DWORD)a << 24 | 0xFFFFFF;
    }
}

/* Legenda: texto branco com contorno preto, sobre uma faixa escura. A textura so e refeita
 * quando o texto muda. */
static IDirect3DTexture9 *g_sub;
static char g_subText[600];
static int g_subW, g_subH, g_subScreen;

static BOOL makeSub(const char *s, int sw, int sh)
{
    BITMAPINFO bi; DWORD *bits = NULL; HDC dc; HBITMAP bmp; HFONT font; RECT rc; WCHAR w[600]; D3DLOCKED_RECT lr;
    int px = (int)(sh * 0.042 * cfg.subSize / 100 + 0.5), r, pad, x, y, i, j, n, W, H; BOOL ok = FALSE; BYTE *cov = NULL;
    if (px < 12) px = 12;
    r = px / 14 + 1; pad = px / 2;
    SAFE_RELEASE(g_sub); g_subScreen = sh; lstrcpynA(g_subText, s, sizeof g_subText);
    for (n = 0; s[n] && n < 599; n++) w[n] = (BYTE)s[n];        /* Latin-1 = primeiros 256 do Unicode */
    dc = CreateCompatibleDC(NULL);
    if (!dc) return FALSE;
    font = CreateFontA(-px, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
    SelectObject(dc, font);
    SetRect(&rc, 0, 0, (int)(sh * 1.15 < sw * 0.86 ? sh * 1.15 : sw * 0.86), 0);
    DrawTextW(dc, w, n, &rc, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
    W = rc.right + pad * 2; H = rc.bottom + pad;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (bmp && (cov = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, W * H))) {
        SelectObject(dc, bmp); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
        OffsetRect(&rc, pad, pad / 2);
        DrawTextW(dc, w, n, &rc, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        GdiFlush();
        for (y = 0; y < H; y++) for (x = 0; x < W; x++) {       /* contorno: maior cobertura em volta */
            int c = bits[y * W + x] & 255;
            if (!c) continue;
            for (j = -r; j <= r; j++) for (i = -r; i <= r; i++)
                if (i * i + j * j <= r * r + 1 && x + i >= 0 && x + i < W && y + j >= 0 && y + j < H && cov[(y + j) * W + x + i] < c)
                    cov[(y + j) * W + x + i] = (BYTE)c;
        }
        if (SUCCEEDED(IDirect3DDevice9_CreateTexture(g_dev, W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_sub, NULL))
            && SUCCEEDED(IDirect3DTexture9_LockRect(g_sub, 0, &lr, NULL, 0))) {
            for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
                double box = cfg.subBox ? clamp01(0.5 - sdBox(x + 0.5 - W / 2.0, y + 0.5 - H / 2.0, W / 2.0, H / 2.0, pad * 0.6)) * 0.45 : 0;
                double a = box + (1 - box) * cov[y * W + x] / 255.0; DWORD c = bits[y * W + x] & 255;
                ((DWORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x] = (DWORD)(a * 255 + 0.5) << 24 | c << 16 | c << 8 | c;
            }
            IDirect3DTexture9_UnlockRect(g_sub, 0);
            g_subW = W; g_subH = H; ok = TRUE;
        }
    }
    if (cov) HeapFree(GetProcessHeap(), 0, cov);
    DeleteDC(dc);
    if (font) DeleteObject(font);
    if (bmp) DeleteObject(bmp);
    return ok;
}

static void saveFrame(IDirect3DSurface9 *bb, const D3DSURFACE_DESC *sd)
{
    static double last; static int num; double t = now(); IDirect3DSurface9 *sys = NULL; D3DLOCKED_RECT lr;
    if (!cfg.capture || t - last < cfg.capture) return;
    last = t;
    if (FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(g_dev, sd->Width, sd->Height, sd->Format, D3DPOOL_SYSTEMMEM, &sys, NULL))) return;
    if (SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(g_dev, bb, sys)) && SUCCEEDED(IDirect3DSurface9_LockRect(sys, &lr, NULL, D3DLOCK_READONLY))) {
        char path[MAX_PATH], *p; BITMAPFILEHEADER fh = {0x4D42}; BITMAPINFOHEADER ih = {sizeof ih}; DWORD wr, y; HANDLE f;
        HMODULE self = NULL;
        GetModuleHandleExA(6, (LPCSTR)(void *)saveFrame, &self);
        GetModuleFileNameA(self, path, MAX_PATH - 32);
        if ((p = strrchr(path, '\\'))) wsprintfA(p + 1, "PopXboxPad_%03d.bmp", num++ % 200);
        ih.biWidth = sd->Width; ih.biHeight = -(LONG)sd->Height; ih.biPlanes = 1; ih.biBitCount = 32;
        fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + sd->Width * sd->Height * 4;
        f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) {
            WriteFile(f, &fh, sizeof fh, &wr, NULL); WriteFile(f, &ih, sizeof ih, &wr, NULL);
            for (y = 0; y < sd->Height; y++) WriteFile(f, (BYTE *)lr.pBits + y * lr.Pitch, sd->Width * 4, &wr, NULL);
            CloseHandle(f);
        }
        IDirect3DSurface9_UnlockRect(sys);
    }
    IDirect3DSurface9_Release(sys);
}

static void releaseAll(BOOL lost)
{
    SAFE_RELEASE(g_copy); SAFE_RELEASE(g_state);
    if (lost) return;       /* no Reset so o que esta na memoria de video precisa sair */
    SAFE_RELEASE(g_atlas); SAFE_RELEASE(g_sub); SAFE_RELEASE(g_vs); SAFE_RELEASE(g_psPost); SAFE_RELEASE(g_psIcon);
}

static BOOL prepare(const D3DSURFACE_DESC *sd)
{
    HRESULT hr;
    if (g_postBad) return FALSE;
    if (!g_vs) {
        hr = IDirect3DDevice9_CreateVertexShader(g_dev, quad_vs, &g_vs);
        if (SUCCEEDED(hr)) hr = IDirect3DDevice9_CreatePixelShader(g_dev, icon_ps, &g_psIcon);
        if (SUCCEEDED(hr)) hr = IDirect3DDevice9_CreatePixelShader(g_dev, post_ps, &g_psPost);
        if (FAILED(hr)) { logf_("shaders recusados: %08lx", hr); releaseAll(FALSE); g_postBad = TRUE; return FALSE; }
    }
    if (!g_atlas) makeAtlas();
    if (!g_copy && FAILED(hr = IDirect3DDevice9_CreateTexture(g_dev, sd->Width, sd->Height, 1, D3DUSAGE_RENDERTARGET, sd->Format, D3DPOOL_DEFAULT, &g_copy, NULL))) {
        logf_("textura de copia recusada: %08lx", hr); g_postBad = TRUE; return FALSE;
    }
    if (!g_state && FAILED(IDirect3DDevice9_CreateStateBlock(g_dev, D3DSBT_ALL, &g_state))) return FALSE;
    return TRUE;
}

/* Tudo o que o mod desenha, logo antes de o quadro ir para a tela. */
static void drawFrame(void)
{
    static const struct { D3DRENDERSTATETYPE s; DWORD v; } RS[] = {
        {D3DRS_ZENABLE,0},{D3DRS_ZWRITEENABLE,0},{D3DRS_ALPHATESTENABLE,0},{D3DRS_CULLMODE,D3DCULL_NONE},
        {D3DRS_FILLMODE,D3DFILL_SOLID},{D3DRS_STENCILENABLE,0},{D3DRS_SCISSORTESTENABLE,0},{D3DRS_FOGENABLE,0},
        {D3DRS_COLORWRITEENABLE,15},{D3DRS_SRGBWRITEENABLE,0},{D3DRS_CLIPPLANEENABLE,0},{D3DRS_SEPARATEALPHABLENDENABLE,0},
        {D3DRS_BLENDOP,D3DBLENDOP_ADD},{D3DRS_SRCBLEND,D3DBLEND_ONE},{D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA},{D3DRS_ALPHABLENDENABLE,0} };
    IDirect3DSurface9 *bb = NULL, *rt = NULL, *top = NULL, *ds = NULL; D3DSURFACE_DESC sd; D3DVIEWPORT9 vp;
    Vtx v[6 * ARRAYSIZE(g_draw)]; BOOL video = AT(int, POP_VIDEO_ON) != 0, post, began; int i, n = g_drawn;
    float c0[4], c1[4]; const char *sub = subtitleNow(now());

    g_drawn = 0;
    post = !video && (cfg.aa || cfg.sharp || cfg.vivid || cfg.contrast);
    if (!post && !n && !cfg.capture && !*sub) return;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(g_dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) return;
    IDirect3DSurface9_GetDesc(bb, &sd);
    if (!prepare(&sd) || FAILED(IDirect3DDevice9_GetRenderTarget(g_dev, 0, &rt))) goto fim;
    IDirect3DStateBlock9_Capture(g_state);
    IDirect3DDevice9_GetDepthStencilSurface(g_dev, &ds);
    if (post) {
        IDirect3DTexture9_GetSurfaceLevel(g_copy, 0, &top);
        if (FAILED(IDirect3DDevice9_StretchRect(g_dev, bb, NULL, top, NULL, D3DTEXF_NONE))) post = FALSE;
        SAFE_RELEASE(top);
    }
    began = SUCCEEDED(IDirect3DDevice9_BeginScene(g_dev));
    IDirect3DDevice9_SetRenderTarget(g_dev, 0, bb);
    IDirect3DDevice9_SetDepthStencilSurface(g_dev, NULL);
    vp.X = vp.Y = 0; vp.Width = sd.Width; vp.Height = sd.Height; vp.MinZ = 0; vp.MaxZ = 1;
    IDirect3DDevice9_SetViewport(g_dev, &vp);
    for (i = 0; i < (int)ARRAYSIZE(RS); i++) IDirect3DDevice9_SetRenderState(g_dev, RS[i].s, RS[i].v);
    IDirect3DDevice9_SetFVF(g_dev, FVF);
    IDirect3DDevice9_SetVertexShader(g_dev, g_vs);
    IDirect3DDevice9_SetStreamSourceFreq(g_dev, 0, 1);
    o_Sampler(g_dev, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); o_Sampler(g_dev, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    o_Sampler(g_dev, 0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);   o_Sampler(g_dev, 0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    o_Sampler(g_dev, 0, D3DSAMP_MIPMAPLODBIAS, 0); o_Sampler(g_dev, 0, D3DSAMP_MAXMIPLEVEL, 0); o_Sampler(g_dev, 0, D3DSAMP_SRGBTEXTURE, 0);

    if (post) {
        float hx = 0.5f / sd.Width, hy = 0.5f / sd.Height;      /* centro do pixel no Direct3D 9 */
        c0[0] = 1.0f / sd.Width; c0[1] = 1.0f / sd.Height; c0[2] = (float)cfg.aa; c0[3] = cfg.sharp / 100.0f;
        c1[0] = cfg.vivid / 100.0f; c1[1] = cfg.contrast / 100.0f; c1[2] = c1[3] = 0;
        quad(v, 0, 0, 1, 1, hx, hy, 1 + hx, 1 + hy, 255);
        o_Sampler(g_dev, 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_copy);
        IDirect3DDevice9_SetPixelShader(g_dev, g_psPost);
        IDirect3DDevice9_SetPixelShaderConstantF(g_dev, 0, c0, 1);
        IDirect3DDevice9_SetPixelShaderConstantF(g_dev, 1, c1, 1);
        IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_TRIANGLELIST, 2, v, sizeof *v);
    }
    if (n && g_atlas) {
        for (i = 0; i < n; i++) {
            IconDraw *d = &g_draw[i]; double e = 1.0 / GRID, u = d->icon % GRID * e, w = d->icon / GRID * e;
            quad(v + i * 6, d->x0, d->y0, d->x1, d->y1, u, w, u + e, w + e, d->alpha);
        }
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHABLENDENABLE, 1);
        o_Sampler(g_dev, 0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_atlas);
        IDirect3DDevice9_SetPixelShader(g_dev, g_psIcon);
        IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_TRIANGLELIST, n * 2, v, sizeof *v);
    }
    if (*sub && ((g_sub && g_subScreen == (int)sd.Height && !lstrcmpA(sub, g_subText)) || makeSub(sub, sd.Width, sd.Height))) {
        /* encostada em baixo, alinhada aos pixels da tela */
        double x0 = (int)(sd.Width - g_subW) / 2, y0 = (int)(sd.Height * 0.955) - g_subH;
        quad(v, x0 / sd.Width, y0 / sd.Height, (x0 + g_subW) / sd.Width, (y0 + g_subH) / sd.Height,
             0.5 / g_subW, 0.5 / g_subH, 1 + 0.5 / g_subW, 1 + 0.5 / g_subH, 255);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHABLENDENABLE, 1);
        o_Sampler(g_dev, 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_sub);
        IDirect3DDevice9_SetPixelShader(g_dev, g_psIcon);
        IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_TRIANGLELIST, 2, v, sizeof *v);
    }
    if (began) IDirect3DDevice9_EndScene(g_dev);
    IDirect3DDevice9_SetRenderTarget(g_dev, 0, rt);
    IDirect3DDevice9_SetDepthStencilSurface(g_dev, ds);
    IDirect3DStateBlock9_Apply(g_state);
    saveFrame(bb, &sd);
fim:
    SAFE_RELEASE(ds); SAFE_RELEASE(rt); SAFE_RELEASE(bb);
}

/* ------------------------------------------------------------ Direct3D 9 */

static BOOL poke(void *at, const void *data, SIZE_T n)
{
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    memcpy(at, data, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return TRUE;
}
static void hookSlot(void **vt, int i, void *mine, void **orig)
{
    if (vt[i] == mine) return;
    *orig = vt[i];
    if (!poke(&vt[i], &mine, sizeof mine)) logf_("vtable %d nao pode ser alterada", i);
}

/* Resolucao e sincronia vertical pedidas no ini. So em tela cheia; em janela fica como esta. */
static void adjust(D3DPRESENT_PARAMETERS *pp)
{
    DEVMODEA dm; BYTE *set = AT(BYTE *, POP_SETTINGS), *disp = AT(BYTE *, POP_DISPLAY);
    int w = cfg.width, h = cfg.height, ow = pp->BackBufferWidth, oh = pp->BackBufferHeight, hz = 0;
    if (pp->Windowed) { g_vsyncPaces = FALSE; return; }
    memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
    if (EnumDisplaySettingsA(NULL, ENUM_REGISTRY_SETTINGS, &dm)) {
        hz = dm.dmDisplayFrequency;
        if (cfg.autoRes) { w = dm.dmPelsWidth; h = dm.dmPelsHeight; }
    }
    if (w >= 640 && h >= 480 && (w != ow || h != oh)) {
        pp->BackBufferWidth = w; pp->BackBufferHeight = h;
        /* O jogo calcula posicoes e proporcao a partir destas copias. */
        if (set) { AT(int, set + 0x90) = w; AT(int, set + 0x94) = h; }
        if (disp && AT(int, disp + 0xA4) == ow && AT(int, disp + 0xA8) == oh) { AT(int, disp + 0xA4) = w; AT(int, disp + 0xA8) = h; }
    }
    g_vsyncPaces = FALSE;
    if (cfg.fps) {
        pp->PresentationInterval = D3DPRESENT_INTERVAL_ONE;
        g_vsyncPaces = hz >= cfg.fps - 1 && hz <= cfg.fps + 1;
    }
    logf_("tela %dx%d -> %ux%u, monitor %d Hz, ritmo %s", ow, oh, pp->BackBufferWidth, pp->BackBufferHeight, hz,
          g_vsyncPaces ? "pelo monitor" : cfg.fps ? "pela trava" : "livre");
}

static HRESULT WINAPI H_Sampler(IDirect3DDevice9 *d, DWORD s, D3DSAMPLERSTATETYPE t, DWORD v)
{
    if (d == g_dev && g_maxAniso > 1) {
        if (t == D3DSAMP_MINFILTER && v == D3DTEXF_LINEAR) {
            o_Sampler(d, s, D3DSAMP_MAXANISOTROPY, g_maxAniso); v = D3DTEXF_ANISOTROPIC;
        } else if (t == D3DSAMP_MIPFILTER && v == D3DTEXF_POINT) v = D3DTEXF_LINEAR;
    }
    return o_Sampler(d, s, t, v);
}

static void hookDevice(void);
static HRESULT WINAPI H_Present(IDirect3DDevice9 *d, const RECT *a, const RECT *b, HWND w, const RGNDATA *r)
{
    HRESULT hr;
    if (d != g_dev) return o_Present(d, a, b, w, r);
    drawFrame();
    hr = o_Present(d, a, b, w, r);
    limiter();
    g_iconsOn = cfg.icons == 2 || (cfg.icons && padInUse());
    hookDevice();       /* o runtime as vezes repoe a propria tabela */
    return hr;
}
static HRESULT WINAPI H_Reset(IDirect3DDevice9 *d, D3DPRESENT_PARAMETERS *pp)
{
    HRESULT hr;
    if (d != g_dev || !pp) return o_Reset(d, pp);
    releaseAll(TRUE); g_drawn = 0;
    adjust(pp);
    hr = o_Reset(d, pp);
    if (FAILED(hr)) logf_("Reset: %08lx", hr);
    return hr;
}
static void hookDevice(void)
{
    void **vt = *(void ***)g_dev;
    hookSlot(vt, 16, H_Reset, (void **)&o_Reset);
    hookSlot(vt, 17, H_Present, (void **)&o_Present);
    hookSlot(vt, 69, H_Sampler, (void **)&o_Sampler);
}
static HRESULT WINAPI H_CreateDevice(IDirect3D9 *d3d, UINT ad, D3DDEVTYPE type, HWND w, DWORD fl, D3DPRESENT_PARAMETERS *pp, IDirect3DDevice9 **out)
{
    D3DPRESENT_PARAMETERS before = *pp; HRESULT hr; D3DCAPS9 caps;
    adjust(pp);
    hr = o_Create(d3d, ad, type, w, fl, pp, out);
    if (FAILED(hr) && memcmp(&before, pp, sizeof before)) {
        BYTE *set = AT(BYTE *, POP_SETTINGS), *disp = AT(BYTE *, POP_DISPLAY);
        logf_("CreateDevice %08lx: voltando a configuracao do jogo", hr);
        *pp = before; cfg.autoRes = cfg.width = cfg.height = 0; g_vsyncPaces = FALSE;
        if (set) { AT(int, set + 0x90) = pp->BackBufferWidth; AT(int, set + 0x94) = pp->BackBufferHeight; }
        if (disp) { AT(int, disp + 0xA4) = pp->BackBufferWidth; AT(int, disp + 0xA8) = pp->BackBufferHeight; }
        hr = o_Create(d3d, ad, type, w, fl, pp, out);
    }
    logf_("CreateDevice: %08lx", hr);
    if (FAILED(hr)) return hr;
    g_dev = *out; g_postBad = FALSE; g_maxAniso = 0;
    if (cfg.aniso > 1 && SUCCEEDED(IDirect3DDevice9_GetDeviceCaps(g_dev, &caps)) && (caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC))
        g_maxAniso = caps.MaxAnisotropy < (DWORD)cfg.aniso ? caps.MaxAnisotropy : (DWORD)cfg.aniso;
    hookDevice();
    return hr;
}
static IDirect3D9 *WINAPI H_Create9(UINT v)
{
    IDirect3D9 *d = ((IDirect3D9 *(WINAPI *)(UINT))POP_D3DCREATE)(v);
    if (d) hookSlot(*(void ***)d, 16, H_CreateDevice, (void **)&o_Create);
    return d;
}

/* ------------------------------------------------------------ instalacao */

static BOOL isCall(DWORD at, DWORD target) { return AT(BYTE, at) == 0xE8 && at + 5 + AT(DWORD, at + 1) == target; }

BOOL redirect(const DWORD *at, int n, DWORD target, void *to)
{
    int i; DWORD rel;
    for (i = 0; i < n; i++) if (!isCall(at[i], target)) { logf_("codigo inesperado em %08lx", at[i]); return FALSE; }
    for (i = 0; i < n; i++) { rel = (DWORD)to - at[i] - 5; if (!poke((void *)(at[i] + 1), &rel, 4)) return FALSE; }
    return TRUE;
}

static BYTE *emit(BYTE *p, const void *b, int n) { memcpy(p, b, n); return p + n; }
static BYTE *emitRel(BYTE *p, BYTE op, DWORD to) { *p = op; AT(DWORD, p + 1) = to - (DWORD)p - 5; return p + 5; }

static void installIcons(void)
{
    static const BYTE LOOP[5] = {0x83,0xC6,0x10,0x3B,0xF3};      /* add esi,10h; cmp esi,ebx */
    BYTE *m, *g, *p, jmp[5];
    if (memcmp((void *)0x43D63B, LOOP, 5) || !isCall(0x43F054, POP_GLYPH)) { logf_("textos: codigo inesperado"); return; }
    if (!(m = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))) return;
    p = emit(m, "\x60\x53\x56", 3);                              /* pushad; push ebx; push esi */
    p = emitRel(p, 0xE8, (DWORD)onMeasure);
    p = emit(p, "\x83\xC4\x08\x61", 4);                          /* add esp,8; popad */
    p = emit(p, LOOP, 5);
    p = emitRel(p, 0xE9, 0x43D640);
    g = p;
    p = emit(p, "\x60\x8D\x44\x24\x24\x50\x57", 7);              /* pushad; lea eax,[esp+24h]; push eax; push edi */
    p = emitRel(p, 0xE8, (DWORD)onGlyph);
    p = emit(p, "\x83\xC4\x08\x61", 4);
    p = emitRel(p, 0xE9, POP_GLYPH);
    if (!REDIRECT(POP_TOKEN_TEXT, H_tokenText, 0x43DEFE, 0x43DF36, 0x43E084, 0x43E09C)
        || !REDIRECT(POP_GLYPH, g, 0x43F054)) return;
    jmp[0] = 0xE9; AT(DWORD, jmp + 1) = (DWORD)m - 0x43D63B - 5;
    poke((void *)0x43D63B, jmp, 5);
    logf_("icones do controle nos textos: ligado");
}

void videoInstall(void)
{
    char res[32]; extern char g_ini[]; BOOL on;
    if (!knownExe()) return;
    on = iniInt("Imagem", "Ativo", 1, 0, 1);
    cfg.subSize = iniInt("Idioma", "TamanhoLegendas", 100, 50, 200);
    cfg.subBox  = iniInt("Idioma", "FundoLegendas", 1, 0, 1);
    if (on) {
        cfg.icons    = iniInt("Imagem", "Icones", 1, 0, 2);
        cfg.iconSize = iniInt("Imagem", "TamanhoIcones", 100, 50, 200);
        GetPrivateProfileStringA("Imagem", "Resolucao", "auto", res, sizeof res, g_ini);
        if (res[0] == 'a' || res[0] == 'A') cfg.autoRes = 1;
        else { char *x = strpbrk(res, "xX"); if (x) { cfg.width = atoi(res); cfg.height = atoi(x + 1); } }
        cfg.fov      = iniInt("Imagem", "CampoDeVisao", 1, 0, 1);
        cfg.aniso    = iniInt("Imagem", "Anisotropico", 16, 0, 16);
        cfg.aa       = iniInt("Imagem", "SuavizarSerrilhado", 1, 0, 1);
        cfg.sharp    = iniInt("Imagem", "Nitidez", 40, 0, 100);
        cfg.vivid    = iniInt("Imagem", "Vivacidade", 15, 0, 100);
        cfg.contrast = iniInt("Imagem", "Contraste", 10, 0, 100);
        cfg.fps      = iniInt("Imagem", "TravaFPS", 60, 0, 60);
        if (cfg.fps && cfg.fps < 30) cfg.fps = 30;
        cfg.capture  = iniInt("Imagem", "CapturarCada", 0, 0, 3600);
    }
    if (on || textTranslated())     /* palavras dentro dos textos: icone da camera e traducao */
        if (!REDIRECT(POP_WORD_LEN, H_wordLen, 0x43DEE4) || !REDIRECT(POP_WORD, H_word, 0x43E12A)) cfg.icons = 0;
    if (!on && !textSubtitles()) return;

    if (!REDIRECT(POP_D3DCREATE, H_Create9, 0x663A44)) return;
    if (cfg.icons) installIcons();
    if (cfg.fov) {
        if (!REDIRECT(POP_TAN, H_tan, 0x4386A7, 0x4386CF, 0x4386E8, 0x438710, 0x66083A)
            || !REDIRECT(POP_FRUSTUM, H_frustum, 0x4384A8, 0x47B438, 0x48485E, 0x6D7459)) cfg.fov = 0;
    }
    logf_("imagem: instalado%s", on ? "" : " (so legendas)");
}
