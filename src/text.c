/* Prince of Persia: The Sands of Time - textos
 *
 * - traducao dos textos do jogo e dos menus, na hora em que o jogo os le;
 * - legendas das falas, seguindo o que o motor de som e o de video estao tocando.
 *
 * O jogo nao tem legendas nem tempo delas: a lista de vozes do motor de som diz qual gravacao
 * toca em cada momento, e cada gravacao tem suas legendas em legendas.h.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "mod.h"
#include "traducao.h"
#include "legendas.h"

#define AT(t, a) (*(t *)(a))
#define POP_COUNT      0x0043DEA0u   /* conta as letras de um texto */
#define POP_EXPAND     0x0043DF90u   /* copia o texto, letra a letra, para a tela */
#define POP_STR_ASSIGN 0x00403CD0u   /* std::string::assign(outra, posicao, quantos) */
#define POP_STR_SET    0x00403DC0u   /* std::string::assign(letras, quantas) */
#define POP_VOICES     0x00B15D80u   /* 256 vozes de 32 bytes */
#define POP_BINK       0x00AF44C8u   /* filme aberto */
#define POP_BINK_NAME  0x00AF44F0u
#define POP_VIDEO_ON   0x00AF44D8u

static int g_trad, g_subs;

/* ------------------------------------------------------------- traducao */

static const char *find(const char *s, DWORD seed)
{
    DWORD h = 0x811C9DC5u ^ seed; const BYTE *p; int lo = 0, hi = (int)ARRAYSIZE(TRAD) - 1;
    for (p = (const BYTE *)s; *p; p++) h = (h ^ *p) * 0x01000193u;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (TRAD[m].h == h) return TRAD[m].t;
        if (TRAD[m].h < h) lo = m + 1; else hi = m - 1;
    }
    return NULL;
}
const char *gameText(const char *s)
{
    const char *t = g_trad && s && *s ? find(s, 0) : NULL;
    return t ? t : s;
}

static int __cdecl H_count(const char *s) { return ((int (__cdecl *)(const char *))POP_COUNT)(gameText(s)); }
static int __cdecl H_expand(void *obj, void *dst, const char *s, int n, int sx, int sy, int color)
{
    return ((int (__cdecl *)(void *, void *, const char *, int, int, int, int))POP_EXPAND)(obj, dst, gameText(s), n, sx, sy, color);
}

/* Valor de uma linha do arquivo de textos dos menus, ao ser guardado. std::string do MSVC 7:
 * +4 letras (ou ponteiro, se a capacidade em +0x18 for 16 ou mais), +0x14 tamanho. */
static void *__fastcall H_menuValue(void *dst, void *edx, const BYTE *src, DWORD pos, DWORD n)
{
    const char *s = AT(DWORD, src + 0x18) >= 16 ? AT(const char *, src + 4) : (const char *)src + 4, *t = find(s, 1);
    (void)edx;
    if (t) return ((void *(__thiscall *)(void *, const char *, DWORD))POP_STR_SET)(dst, t, lstrlenA(t));
    return ((void *(__thiscall *)(void *, const BYTE *, DWORD, DWORD))POP_STR_ASSIGN)(dst, src, pos, n);
}

/* ------------------------------------------------------------- legendas */

typedef struct { DWORD ended, used, x08, x0C, serial, handle; const DWORD *res; DWORD paused; } Voice;
/* first: indice em FALAS, -1 = sem legenda; cur: a que esta na tela, -1 = nenhuma */
typedef struct { const DWORD *res; DWORD handle, id; double t, start; int first, cur; } Track;
#define HOLD 1.3    /* segundos: o quanto uma legenda pode passar do fim da voz */

/* A lista e de outra linha de execucao: le por copia, que nao falha se a memoria ja saiu. */
static BOOL copyFrom(const void *at, void *to, SIZE_T n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), at, to, n, &got) && got == n;
}

static int firstLine(DWORD id)
{
    int lo = 0, hi = N_FALAS;
    while (lo < hi) { int m = (lo + hi) / 2; if (FALAS[m].id < id) lo = m + 1; else hi = m; }
    return lo < N_FALAS && FALAS[lo].id == id ? lo : -1;
}

static const char *movieLine(void)
{
    static char last[16]; char path[260], *p, *q; const BYTE *b = AT(const BYTE *, POP_BINK); int i; double t; DWORD rate;
    if (!b || !AT(int, POP_VIDEO_ON) || !(rate = AT(DWORD, b + 0x14))) { last[0] = 0; return NULL; }
    lstrcpynA(path, (const char *)POP_BINK_NAME, sizeof path);
    for (p = q = path; *p; p++) if (*p == '\\' || *p == '/') q = p + 1;
    if ((p = strrchr(q, '.'))) *p = 0;
    if (lstrcmpiA(q, last)) { lstrcpynA(last, q, sizeof last); logf_("filme: %s", last); }
    t = 100.0 * (AT(DWORD, b + 0x0C) - 1) * AT(DWORD, b + 0x18) / rate;
    for (i = 0; i < N_FILMES; i++)
        if (!lstrcmpiA(FILMES[i].file, q) && t >= FILMES[i].from && t < FILMES[i].to) return FILMES[i].t;
    return NULL;
}

/* Texto a mostrar neste quadro ("" = nenhum); "now" em segundos. */
const char *subtitleNow(double now)
{
    static Track tr[256]; static double last; static char out[600]; static int logged;
    Voice v[256]; const char *m; double dt = now - last; int i, k, a = -1, b = -1;
    const char *line[256]; static const char *held; static double heldUntil;
    out[0] = 0;
    if (!g_subs) return out;
    if (dt < 0 || dt > 0.25) dt = 0.25;       /* carregamento: a voz tambem parou ou quase */
    last = now;
    if (AT(int, POP_VIDEO_ON)) held = NULL;
    if ((m = movieLine())) { lstrcpynA(out, m, sizeof out); return out; }
    if (AT(int, POP_VIDEO_ON) || !copyFrom((void *)POP_VOICES, v, sizeof v)) return out;
    for (i = 0; i < 256; i++) {
        Track *c = &tr[i]; line[i] = NULL;
        if (c->res && c->cur >= 0 && (v[i].ended || c->res != v[i].res || c->handle != v[i].handle)) {
            /* a voz acabou: os gritos curtos ficam na tela o bastante para ler */
            double rest = FALAS[c->cur].to / 100.0 - c->t;
            if (rest > 0 && rest <= HOLD) { held = FALAS[c->cur].t; heldUntil = now + rest; }
            c->cur = -1;
        }
        if (v[i].ended || !v[i].used || !v[i].res || v[i].handle == (DWORD)-1) { c->res = NULL; continue; }
        if (c->res != v[i].res || c->handle != v[i].handle) {
            DWORD id;
            if (!copyFrom(v[i].res, &id, 4)) { c->res = NULL; continue; }
            c->res = v[i].res; c->handle = v[i].handle; c->id = id; c->t = 0; c->start = now; c->first = firstLine(id); c->cur = -1;
            if (c->first >= 0 && logged < 200) { logged++; logf_("fala %08lx", id); }
        } else if (!v[i].paused) c->t += dt;
        if (c->first < 0) continue;
        for (k = c->first; k < N_FALAS && FALAS[k].id == c->id; k++)
            if (c->t * 100 >= FALAS[k].from && c->t * 100 < FALAS[k].to) { line[i] = FALAS[k].t; c->cur = k; }
        if (!line[i]) { c->cur = -1; continue; }
        /* as duas falas mais recentes, a mais antiga em cima */
        if (a < 0 || c->start >= tr[a].start) { b = a; a = i; } else if (b < 0 || c->start >= tr[b].start) b = i;
    }
    if (held && now >= heldUntil) held = NULL;
    if (a < 0) { if (held) lstrcpynA(out, held, sizeof out); return out; }
    if (b < 0 && held && held != line[a]) { lstrcpynA(out, held, 298); lstrcatA(out, "\n"); }
    if (b >= 0 && line[a] != line[b]) { lstrcpynA(out, line[b], 298); lstrcatA(out, "\n"); }
    lstrcpynA(out + lstrlenA(out), line[a], 298);
    return out;
}

/* ----------------------------------------------------------- instalacao */

BOOL textTranslated(void) { return g_trad; }
BOOL textSubtitles(void) { return g_subs; }

void textInstall(void)
{
    if (!knownExe()) return;
    g_subs = iniInt("Idioma", "Legendas", 1, 0, 1);
    if (!iniInt("Idioma", "Traducao", 1, 0, 1)) return;
    if (!REDIRECT(POP_COUNT, H_count, 0x427642, 0x427709, 0x427AEB) || !REDIRECT(POP_EXPAND, H_expand, 0x42766F, 0x4277BD, 0x427B33)) return;
    g_trad = 1;
    REDIRECT(POP_STR_ASSIGN, H_menuValue, 0x419923);
    logf_("traducao: %d textos; legendas: %d falas, %d de filmes", (int)ARRAYSIZE(TRAD), N_FALAS, N_FILMES);
}
