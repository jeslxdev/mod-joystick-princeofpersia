/* Prince of Persia: The Sands of Time - controle de Xbox (XInput)
 *
 * Proxy de dinput8.dll. O jogo ja tem suporte analogico a joystick, mas so traz
 * mapeamento para um Thrustmaster (VID 044F, PID B303). Este proxy apresenta
 * esse controle ao jogo e preenche o estado dele com o XInput. O teclado passa
 * direto para o DirectInput original.
 *
 * Nos menus o jogo descarta as acoes do controle e so aceita mouse e teclado.
 * Por isso os dois tambem sao intermediados: com um menu aberto, o analogico e o
 * direcional movem o cursor do jogo, A clica e B/Start enviam Esc.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <xinput.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mod.h"

#define PAD_VIDPID MAKELONG(0x044F, 0xB303)

/* {7A1C0F52-3C0B-4E0E-9B57-504F50584258} instancia; produto no formato PIDVID */
static const GUID GUID_PadInstance = {0x7a1c0f52,0x3c0b,0x4e0e,{0x9b,0x57,0x50,0x4f,0x50,0x58,0x42,0x58}};
static const GUID GUID_PadProduct  = {0xB303044F,0,0,{0,0,'P','I','D','V','I','D'}};
static const GUID IID_DI8A = {0xBF798030,0x483A,0x4DA2,{0xAA,0x99,0x5D,0x64,0xED,0x36,0x97,0x00}};
static const GUID IID_DI8DevA = {0x54D41080,0xDC15,0x4833,{0xA4,0x1B,0x74,0x8F,0x73,0xA3,0x81,0x79}};
static const GUID GUID_Mouse = {0x6F1D2B60,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID GUID_Keyboard = {0x6F1D2B61,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID IID_Unk = {0,0,0,{0xC0,0,0,0,0,0,0,0x46}};

/* ---------------------------------------------------------------- config */

/* Botao do Thrustmaster que o perfil padrao do jogo liga a cada acao. */
static const struct { const char *name; int btn; } ACTIONS[] = {
    {"Pular",0},{"Espada",1},{"Cancelar",2},{"Adaga",3},{"Rebobinar",4},
    {"VisaoAlternativa",5},{"Especial",6},{"OlharCamera",7},{"Menu",8},
    {"Nada",-1},
};

enum { SRC_LT = 0x10000, SRC_RT = 0x20000 };
static struct { const char *key; DWORD src; const char *def; int btn; } g_map[] = {
    {"A",XINPUT_GAMEPAD_A,"Pular"},{"B",XINPUT_GAMEPAD_B,"Cancelar"},
    {"X",XINPUT_GAMEPAD_X,"Espada"},{"Y",XINPUT_GAMEPAD_Y,"Adaga"},
    {"LT",SRC_LT,"Rebobinar"},{"RT",SRC_RT,"Especial"},
    {"LB",XINPUT_GAMEPAD_LEFT_SHOULDER,"VisaoAlternativa"},
    {"RB",XINPUT_GAMEPAD_RIGHT_SHOULDER,"OlharCamera"},
    {"Start",XINPUT_GAMEPAD_START,"Menu"},{"Back",XINPUT_GAMEPAD_BACK,"Nada"},
    {"LS",XINPUT_GAMEPAD_LEFT_THUMB,"Nada"},{"RS",XINPUT_GAMEPAD_RIGHT_THUMB,"OlharCamera"},
};

static HMODULE g_self, g_real;
static char g_dir[MAX_PATH], g_xinputPath[MAX_PATH];
char g_ini[MAX_PATH];
static int g_active = 1, g_others, g_log, g_invX, g_invY, g_trigger;
static double g_dzL, g_dzR, g_sensMove, g_sensCam, g_cursorSpeed;

void logf_(const char *fmt, ...)
{
    char path[MAX_PATH + 32], line[512];
    va_list ap; FILE *f;
    if (!g_log) return;
    va_start(ap, fmt); vsnprintf(line, sizeof line, fmt, ap); va_end(ap);
    snprintf(path, sizeof path, "%sPopXboxPad.log", g_dir);
    if ((f = fopen(path, "a"))) { fprintf(f, "[%lu] %s\n", GetTickCount(), line); fclose(f); }
}

int iniInt(const char *sec, const char *key, int def, int lo, int hi)
{
    int v = (int)GetPrivateProfileIntA(sec, key, def, g_ini);
    return v < lo ? lo : v > hi ? hi : v;
}

static void trimValue(char *s)
{
    char *c = strchr(s, ';'); size_t n;
    if (c) *c = 0;
    n = strlen(s);
    while (n && (s[n-1] == ' ' || s[n-1] == '\t')) s[--n] = 0;
}

static void loadConfig(void)
{
    char buf[MAX_PATH]; size_t i, j; char *p;
    GetModuleFileNameA(g_self, g_dir, sizeof g_dir);
    g_dir[sizeof g_dir - 1] = 0;
    if ((p = strrchr(g_dir, '\\'))) p[1] = 0;
    snprintf(g_ini, sizeof g_ini, "%sPopXboxPad.ini", g_dir);

    g_log    = iniInt("Geral", "Log", 0, 0, 1);
    g_active = iniInt("Geral", "Ativo", 1, 0, 1);
    g_others = iniInt("Geral", "OutrosControles", 0, 0, 1);
    GetPrivateProfileStringA("Geral", "XInputDll", "", g_xinputPath, sizeof g_xinputPath, g_ini);
    trimValue(g_xinputPath);
    g_dzL = iniInt("Analogicos", "ZonaMortaEsquerdo", 20, 0, 90) / 100.0;
    g_dzR = iniInt("Analogicos", "ZonaMortaDireito", 20, 0, 90) / 100.0;
    g_sensMove = iniInt("Analogicos", "SensibilidadeMovimento", 100, 10, 400) / 100.0;
    g_sensCam  = iniInt("Analogicos", "SensibilidadeCamera", 100, 10, 400) / 100.0;
    g_invX = iniInt("Analogicos", "InverterCameraX", 0, 0, 1);
    g_invY = iniInt("Analogicos", "InverterCameraY", 0, 0, 1);
    g_cursorSpeed = iniInt("Menus", "VelocidadeCursor", 100, 10, 500) / 100.0;
    g_trigger = iniInt("Analogicos", "GatilhoMinimo", 25, 1, 100) * 255 / 100;

    for (i = 0; i < ARRAYSIZE(g_map); i++) {
        GetPrivateProfileStringA("Botoes", g_map[i].key, g_map[i].def, buf, sizeof buf, g_ini);
        trimValue(buf);
        g_map[i].btn = -1;
        for (j = 0; j < ARRAYSIZE(ACTIONS); j++)
            if (!lstrcmpiA(buf, ACTIONS[j].name)) { g_map[i].btn = ACTIONS[j].btn; break; }
        if (j == ARRAYSIZE(ACTIONS)) logf_("ini: acao desconhecida '%s' em %s", buf, g_map[i].key);
    }
}

/* ---------------------------------------------------------------- XInput */

typedef DWORD (WINAPI *XIGetState)(DWORD, XINPUT_STATE *);
static XIGetState g_xi;
static int g_slot = -1;
static volatile DWORD g_padTick, g_kbdTick;     /* ultimo uso de cada um, em g_ticks */
static volatile DWORD g_ticks;

static void loadXInput(void)
{
    static const char *names[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
    HMODULE m = NULL; size_t i;
    if (g_xi) return;
    if (g_xinputPath[0]) m = LoadLibraryA(g_xinputPath);
    for (i = 0; !m && i < ARRAYSIZE(names); i++) m = LoadLibraryA(names[i]);
    if (m) g_xi = (XIGetState)(void *)GetProcAddress(m, "XInputGetState");
    logf_("XInput: %s", g_xi ? "ok" : "NAO encontrado");
}

static BOOL padBusy(const XINPUT_GAMEPAD *p)
{
    return p->wButtons || p->bLeftTrigger > 64 || p->bRightTrigger > 64
        || abs(p->sThumbLX) > 12000 || abs(p->sThumbLY) > 12000
        || abs(p->sThumbRX) > 12000 || abs(p->sThumbRY) > 12000;
}

/* Usa o controle que esta sendo mexido: um controle virtual ou esquecido ligado em outro
 * slot nao pode esconder o do jogador. Procurar em slots vazios e lento, por isso so a
 * cada 2 s e apenas sem controle ou com ele parado ha 3 s. */
static BOOL readPad(XINPUT_GAMEPAD *out)
{
    static DWORD present, lastScan, lastUse; static BOOL scanned;
    XINPUT_STATE st, other; DWORD i, now = GetTickCount(); BOOL ok = FALSE;
    if (!g_xi) return FALSE;
    if (g_slot >= 0) {
        ok = g_xi(g_slot, &st) == ERROR_SUCCESS;
        if (ok && padBusy(&st.Gamepad)) { g_padTick = ++g_ticks; lastUse = now; *out = st.Gamepad; return TRUE; }
        if (!ok) {
            logf_("controle desconectado (slot %d)", g_slot);
            present &= ~(1u << g_slot); g_slot = -1; scanned = FALSE;
        }
    }
    if (!scanned || (now - lastScan >= 2000 && (!ok || now - lastUse >= 3000))) {
        scanned = TRUE; lastScan = now;
        for (i = 0; i < 4; i++) {
            if ((int)i == g_slot) continue;
            if (g_xi(i, &other) == ERROR_SUCCESS) present |= 1u << i; else present &= ~(1u << i);
        }
    }
    for (i = 0; i < 4; i++) {
        if ((int)i == g_slot || !(present & (1u << i))) continue;
        if (g_xi(i, &other) != ERROR_SUCCESS) { present &= ~(1u << i); continue; }
        if (ok && !padBusy(&other.Gamepad)) continue;
        g_slot = (int)i; st = other; ok = TRUE; lastUse = now; g_padTick = ++g_ticks;
        logf_("controle em uso: slot %d", g_slot);
        if (padBusy(&st.Gamepad)) break;
    }
    if (ok) *out = st.Gamepad;
    return ok;
}

static LONG toAxis(double v)
{
    v *= 32767.0;
    return v > 32767 ? 32767 : v < -32767 ? -32767 : (LONG)v;
}

/* Zona morta radial, com o restante do curso reescalado para 0..1. */
static void stick(SHORT sx, SHORT sy, double dz, double sens, LONG *ox, LONG *oy)
{
    double x = sx / 32767.0, y = sy / 32767.0, m = sqrt(x * x + y * y), k;
    if (m <= dz || m == 0) { *ox = *oy = 0; return; }
    k = (m > 1 ? 1 : (m - dz) / (1 - dz)) * sens / m;
    *ox = toAxis(x * k);
    *oy = toAxis(-y * k);            /* DirectInput: para cima e negativo */
}

static BOOL gameHasFocus(void)
{
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

/* ------------------------------------------------------- estado dos menus */

/* Enderecos do POP.EXE v181 da Steam; em outro executavel os menus ficam sem controle. */
#define POP_TIMESTAMP   0x504D6947u
#define POP_IMAGESIZE   0x00739000u
#define POP_MENU_MGR    0x0080BBD8u   /* ponteiro; +0x1C = quantidade de menus abertos */
#define POP_INPUT       0x0080D080u   /* gerenciador de input: +0x08 pronto, +0x14 teclado,
                                         +0x20/+0x24 joysticks, +0x2C tabela de acoes */
#define POP_CAPTURING   0x0080D0C4u   /* byte: esperando tecla na tela de controles */
#define POP_ACTIONS     46            /* cada acao: 3 pares {dispositivo, controle} */

BOOL knownExe(void)
{
    static int known = -1;
    if (known < 0) {
        BYTE *b = (BYTE *)GetModuleHandleA(NULL);
        IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
#ifdef POP_TESTE
        b = (BYTE *)0x400000; nt = (IMAGE_NT_HEADERS32 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
#endif
        known = b == (BYTE *)0x400000 && nt->FileHeader.TimeDateStamp == POP_TIMESTAMP
             && nt->OptionalHeader.SizeOfImage == POP_IMAGESIZE;
        logf_("executavel %s", known ? "reconhecido (menus com controle)" : "desconhecido (menus so com mouse)");
    }
    return known;
}
static BOOL menuOpen(void)
{
    BYTE *mgr;
    if (!knownExe()) return FALSE;
    mgr = *(BYTE **)POP_MENU_MGR;
    return mgr && *(int *)(mgr + 0x1C) > 0;
}

static DWORD padSources(const XINPUT_GAMEPAD *p)
{
    DWORD src = p->wButtons;
    if (p->bLeftTrigger  >= g_trigger) src |= SRC_LT;
    if (p->bRightTrigger >= g_trigger) src |= SRC_RT;
    return src;
}

static BOOL capturing(void) { return *(BYTE *)POP_CAPTURING != 0; }

/* Na tela de criar perfil o teclado do jogo le mensagens de janela em vez do DirectInput. */
static BOOL textMode(void)
{
    BYTE *kbd = *(BYTE **)(POP_INPUT + 0x14);
    return kbd && kbd[0x0C];
}

/* Ao carregar um perfil o jogo apaga os controles e so repoe os que foram salvos. Um perfil
 * salvo sem o mod nao tem nada para o controle: aplicar o mapeamento padrao do proprio jogo. */
static void ensureBindings(void)
{
    static const BYTE DEF[][2] = { /* acao, controle */
        {0x00,0x00},{0x01,0x02},{0x02,0x01},{0x03,0x03},{0x04,0x05},{0x05,0x07},{0x06,0x04},
        {0x07,0x06},{0x09,0x08},{0x0C,0x30},{0x0D,0x33},{0x0E,0x31},{0x0F,0x32},{0x25,0x20},
        {0x26,0x21},{0x27,0x22},{0x28,0x23},{0x29,0x2A},{0x2A,0x2B},{0x2B,0x2C},{0x2C,0x2D} };
    BYTE *in = (BYTE *)POP_INPUT, *tab, **joy; int i, n, dev = -1;
    if (!knownExe() || !in[8] || capturing()) return;
    joy = *(BYTE ***)(in + 0x20); tab = *(BYTE **)(in + 0x2C);
    if (!joy || !tab) return;
    for (i = 0; i < POP_ACTIONS * 3; i++)
        if (tab[i*2] >= 2 && tab[i*2] != 0xFF) return;      /* ja ha algum controle mapeado */
    n = (int)(*(BYTE ***)(in + 0x24) - joy);
    for (i = 0; i < n && dev < 0; i++)
        if (*(DWORD *)(joy[i] + 0xB0) == (DWORD)PAD_VIDPID) dev = i + 2;
    if (dev < 0) return;
    for (i = 0; i < (int)ARRAYSIZE(DEF); i++) {
        BYTE *slot = tab + DEF[i][0] * 6 + 4;
        if (slot[0] == 0xFF) { slot[0] = (BYTE)dev; slot[1] = DEF[i][1]; }
    }
    logf_("perfil sem controle: mapeamento padrao aplicado");
}

/* Icone do botao fisico que hoje executa a acao, seguindo a tabela do jogo e o ini. */
int actionIcon(int action)
{
    BYTE *in = (BYTE *)POP_INPUT, *slot, **joy; int k, n; size_t i;
    if (!knownExe() || !in[8] || !(slot = *(BYTE **)(in + 0x2C)) || !(joy = *(BYTE ***)(in + 0x20))) return -1;
    n = (int)(*(BYTE ***)(in + 0x24) - joy);
    for (slot += action * 6, k = 0; k < 3; k++, slot += 2) {
        if (slot[0] < 2 || slot[0] - 2 >= n || *(DWORD *)(joy[slot[0] - 2] + 0xB0) != (DWORD)PAD_VIDPID) continue;
        if (slot[1] >= 0x20 && slot[1] <= 0x23) return IC_MOVE;
        if (slot[1] >= 0x2A && slot[1] <= 0x2D) return IC_CAM;
        for (i = 0; i < ARRAYSIZE(g_map); i++) if (g_map[i].btn == slot[1]) return (int)i;
    }
    return -1;
}
BOOL padInUse(void) { return g_slot >= 0 && (LONG)(g_padTick - g_kbdTick) >= 0; }

static void fillState(DIJOYSTATE *js)
{
    static const DWORD POV[16] = { /* bits: 1=cima 2=baixo 4=esq 8=dir */
        (DWORD)-1, 0, 18000, (DWORD)-1, 27000, 31500, 22500, 27000,
        9000, 4500, 13500, 9000, (DWORD)-1, 0, 18000, (DWORD)-1 };
    static BOOL was, axesHeld; static DWORD held;
    XINPUT_GAMEPAD p; DWORD src; size_t i; LONG cx, cy; BOOL menu;

    ensureBindings();
    memset(js, 0, sizeof *js);
    for (i = 0; i < 4; i++) js->rgdwPOV[i] = (DWORD)-1;
    if (!readPad(&p) || !gameHasFocus()) return;

    /* Menu aberto: o controle vira mouse/Esc e o jogo nao ve nada dele, exceto ao escolher
     * um botao na tela de controles. O que ja estava apertado so volta a valer depois de
     * solto, para o botao que fechou o menu nao virar pulo. */
    menu = menuOpen();
    if (menu && !capturing()) { was = TRUE; return; }
    src = padSources(&p);
    if (was) { was = FALSE; held = src; axesHeld = menu; }
    held &= src; src &= ~held;

    stick(p.sThumbLX, p.sThumbLY, g_dzL, g_sensMove, &js->lX, &js->lY);
    stick(p.sThumbRX, p.sThumbRY, g_dzR, g_sensCam, &cx, &cy);
    if (axesHeld && !js->lX && !js->lY && !cx && !cy) axesHeld = FALSE;
    if (axesHeld) js->lX = js->lY = cx = cy = 0;
    js->lRz = g_invX ? -cx : cx;                 /* camera horizontal */
    js->rglSlider[0] = g_invY ? -cy : cy;        /* camera vertical   */
    js->rgdwPOV[0] = POV[src & 15];

    for (i = 0; i < ARRAYSIZE(g_map); i++)
        if (g_map[i].btn >= 0 && (src & g_map[i].src)) js->rgbButtons[g_map[i].btn] = 0x80;
}

/* ------------------------------------------- IDirectInputDevice8A virtual */

typedef struct { IDirectInputDevice8AVtbl *lpVtbl; LONG ref; BOOL acquired; } Pad;
#define PADSELF Pad *s = (Pad *)self
#define DEV IDirectInputDevice8A *self

static void describe(DIDEVICEINSTANCEA *d)
{
    DWORD size = d->dwSize;
    memset(d, 0, size);
    d->dwSize = size;
    d->guidInstance = GUID_PadInstance;
    d->guidProduct = GUID_PadProduct;
    d->dwDevType = DI8DEVTYPE_GAMEPAD | (DI8DEVTYPEGAMEPAD_STANDARD << 8);
    lstrcpyA(d->tszInstanceName, "Controle Xbox (PopXboxPad)");
    lstrcpyA(d->tszProductName, "Controle Xbox (PopXboxPad)");
}

static HRESULT WINAPI P_QI(DEV, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_Unk) || IsEqualGUID(iid, &IID_DI8DevA)) {
        *out = self; InterlockedIncrement(&((Pad *)self)->ref); return S_OK;
    }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI P_AddRef(DEV) { PADSELF; return InterlockedIncrement(&s->ref); }
static ULONG WINAPI P_Release(DEV)
{
    PADSELF; LONG r = InterlockedDecrement(&s->ref);
    if (!r) HeapFree(GetProcessHeap(), 0, s);
    return r;
}
static HRESULT WINAPI P_GetCapabilities(DEV, LPDIDEVCAPS c)
{
    if (!c) return E_POINTER;
    c->dwFlags = DIDC_ATTACHED | DIDC_POLLEDDEVICE;
    c->dwDevType = DI8DEVTYPE_GAMEPAD | (DI8DEVTYPEGAMEPAD_STANDARD << 8);
    c->dwAxes = 4; c->dwButtons = 12; c->dwPOVs = 1;
    return DI_OK;
}
/* O jogo so usa isto para pedir a faixa -32768..32767, que ja e a nossa. */
static HRESULT WINAPI P_EnumObjects(DEV, LPDIENUMDEVICEOBJECTSCALLBACKA cb, LPVOID ref, DWORD fl) { return DI_OK; }
static HRESULT WINAPI P_GetProperty(DEV, REFGUID prop, LPDIPROPHEADER h)
{
    if (!h) return E_POINTER;
    switch ((DWORD)(ULONG_PTR)prop) {
    case 24: /* DIPROP_VIDPID */ ((DIPROPDWORD *)h)->dwData = PAD_VIDPID; return DI_OK;
    case 4:  /* DIPROP_RANGE  */ ((DIPROPRANGE *)h)->lMin = -32768; ((DIPROPRANGE *)h)->lMax = 32767; return DI_OK;
    case 5:  /* DIPROP_DEADZONE */ ((DIPROPDWORD *)h)->dwData = 0; return DI_OK;
    }
    return DIERR_UNSUPPORTED;
}
static HRESULT WINAPI P_SetProperty(DEV, REFGUID prop, LPCDIPROPHEADER h) { return DI_OK; }
static HRESULT WINAPI P_Acquire(DEV) { PADSELF; HRESULT r = s->acquired ? S_FALSE : DI_OK; s->acquired = TRUE; return r; }
static HRESULT WINAPI P_Unacquire(DEV) { PADSELF; HRESULT r = s->acquired ? DI_OK : DI_NOEFFECT; s->acquired = FALSE; return r; }
static HRESULT WINAPI P_GetDeviceState(DEV, DWORD cb, LPVOID data)
{
    PADSELF; DIJOYSTATE js;
    if (!data) return E_POINTER;
    if (cb < sizeof js) return DIERR_INVALIDPARAM;
    if (!s->acquired) return DIERR_NOTACQUIRED;
    memset(data, 0, cb);
    fillState(&js);
    memcpy(data, &js, sizeof js);
    return DI_OK;
}
static HRESULT WINAPI P_GetDeviceData(DEV, DWORD cb, LPDIDEVICEOBJECTDATA d, LPDWORD n, DWORD fl) { if (n) *n = 0; return DI_OK; }
static HRESULT WINAPI P_SetDataFormat(DEV, LPCDIDATAFORMAT f)
{
    if (!f) return E_POINTER;
    logf_("SetDataFormat: %lu bytes, %lu objetos", f->dwDataSize, f->dwNumObjs);
    return f->dwDataSize >= sizeof(DIJOYSTATE) ? DI_OK : DIERR_INVALIDPARAM;
}
static HRESULT WINAPI P_SetEventNotification(DEV, HANDLE h) { return DI_POLLEDDEVICE; }
static HRESULT WINAPI P_SetCooperativeLevel(DEV, HWND w, DWORD fl) { return DI_OK; }
static HRESULT WINAPI P_GetObjectInfo(DEV, LPDIDEVICEOBJECTINSTANCEA o, DWORD obj, DWORD how) { return DIERR_OBJECTNOTFOUND; }
static HRESULT WINAPI P_GetDeviceInfo(DEV, LPDIDEVICEINSTANCEA d) { if (!d) return E_POINTER; describe(d); return DI_OK; }
static HRESULT WINAPI P_RunControlPanel(DEV, HWND w, DWORD fl) { return DI_OK; }
static HRESULT WINAPI P_Initialize(DEV, HINSTANCE h, DWORD v, REFGUID g) { return DI_OK; }
static HRESULT WINAPI P_CreateEffect(DEV, REFGUID g, LPCDIEFFECT e, LPDIRECTINPUTEFFECT *o, LPUNKNOWN u) { if (o) *o = NULL; return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_EnumEffects(DEV, LPDIENUMEFFECTSCALLBACKA cb, LPVOID r, DWORD t) { return DI_OK; }
static HRESULT WINAPI P_GetEffectInfo(DEV, LPDIEFFECTINFOA i, REFGUID g) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_GetForceFeedbackState(DEV, LPDWORD o) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_SendForceFeedbackCommand(DEV, DWORD f) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_EnumCreatedEffectObjects(DEV, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK cb, LPVOID r, DWORD f) { return DI_OK; }
static HRESULT WINAPI P_Escape(DEV, LPDIEFFESCAPE e) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_Poll(DEV) { PADSELF; return s->acquired ? DI_OK : DIERR_NOTACQUIRED; }
static HRESULT WINAPI P_SendDeviceData(DEV, DWORD cb, LPCDIDEVICEOBJECTDATA d, LPDWORD n, DWORD f) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_EnumEffectsInFile(DEV, LPCSTR f, LPDIENUMEFFECTSINFILECALLBACK cb, LPVOID r, DWORD fl) { return DI_OK; }
static HRESULT WINAPI P_WriteEffectToFile(DEV, LPCSTR f, DWORD n, LPDIFILEEFFECT e, DWORD fl) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_BuildActionMap(DEV, LPDIACTIONFORMATA a, LPCSTR u, DWORD f) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_SetActionMap(DEV, LPDIACTIONFORMATA a, LPCSTR u, DWORD f) { return DIERR_UNSUPPORTED; }
static HRESULT WINAPI P_GetImageInfo(DEV, LPDIDEVICEIMAGEINFOHEADERA h) { return DIERR_UNSUPPORTED; }

static IDirectInputDevice8AVtbl g_padVtbl = {
    P_QI, P_AddRef, P_Release, P_GetCapabilities, P_EnumObjects, P_GetProperty,
    P_SetProperty, P_Acquire, P_Unacquire, P_GetDeviceState, P_GetDeviceData,
    P_SetDataFormat, P_SetEventNotification, P_SetCooperativeLevel, P_GetObjectInfo,
    P_GetDeviceInfo, P_RunControlPanel, P_Initialize, P_CreateEffect, P_EnumEffects,
    P_GetEffectInfo, P_GetForceFeedbackState, P_SendForceFeedbackCommand,
    P_EnumCreatedEffectObjects, P_Escape, P_Poll, P_SendDeviceData,
    P_EnumEffectsInFile, P_WriteEffectToFile, P_BuildActionMap, P_SetActionMap,
    P_GetImageInfo
};

/* ------------------------------------------- IDirectInputDevice8A do mouse e do teclado */

/* Repassa tudo ao dispositivo real; GetDeviceData acrescenta os eventos do controle. */
typedef struct { IDirectInputDevice8AVtbl *lpVtbl; LONG ref; IDirectInputDevice8A *real; HWND wnd; } Wrap;
#define M(x) (((Wrap *)self)->real)
#define MR(name) M()->lpVtbl->name

static BOOL padInMenu(XINPUT_GAMEPAD *p)
{
    return menuOpen() && !capturing() && gameHasFocus() && readPad(p);
}

/* B ou Start apertado agora. Chamar uma vez por quadro: pelo teclado ou, no modo texto, pelo mouse. */
static BOOL escPressed(void)
{
    static DWORD prev = ~0u; XINPUT_GAMEPAD p; DWORD now, hit;
    if (!padInMenu(&p)) { prev = ~0u; return FALSE; }   /* o que ja vinha apertado nao conta */
    now = p.wButtons & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START);
    hit = now & ~prev; prev = now;
    return hit != 0;
}

/* Eventos no formato c_dfDIMouse: X=0, Y=4, botao esquerdo=12. */
static DWORD menuEvents(HWND wnd, DIDEVICEOBJECTDATA *ev)
{
    static DWORD last, prev; static double fx, fy; static BOOL clicking;
    XINPUT_GAMEPAD p; DWORD now = GetTickCount(), src = 0, n = 0; LONG x = 0, y = 0;
    double dt = (now - last) / 1000.0, vx, vy;
    BOOL ok = padInMenu(&p);

    last = now;
    if (dt > 0.1) dt = 0.1;
    if (ok) {
        src = padSources(&p);
        stick(p.sThumbLX, p.sThumbLY, g_dzL, 1.0, &x, &y);
        vx = x / 32767.0 * 380; vy = y / 32767.0 * 380;     /* tela virtual de 640x480 */
        if (src & XINPUT_GAMEPAD_DPAD_LEFT)  vx -= 220;
        if (src & XINPUT_GAMEPAD_DPAD_RIGHT) vx += 220;
        if (src & XINPUT_GAMEPAD_DPAD_UP)    vy -= 220;
        if (src & XINPUT_GAMEPAD_DPAD_DOWN)  vy += 220;
        fx = vx ? fx + vx * g_cursorSpeed * dt : 0;
        fy = vy ? fy + vy * g_cursorSpeed * dt : 0;
        x = (LONG)fx; y = (LONG)fy; fx -= x; fy -= y;
        if (x) { ev[n].dwOfs = 0; ev[n].dwData = (DWORD)x; n++; }
        if (y) { ev[n].dwOfs = 4; ev[n].dwData = (DWORD)y; n++; }
        if ((src & ~prev & XINPUT_GAMEPAD_A) && !clicking) {
            clicking = TRUE; ev[n].dwOfs = 12; ev[n].dwData = 0x80; n++;
        }
        if (textMode() && escPressed() && wnd) PostMessageA(wnd, WM_KEYUP, VK_ESCAPE, 0xC0010001);
    } else fx = fy = 0;
    /* Soltar sempre, mesmo com o menu ja fechado, para o jogo nao ficar atacando. */
    if (clicking && !(src & XINPUT_GAMEPAD_A) && !(n && ev[n-1].dwOfs == 12)) {
        clicking = FALSE; ev[n].dwOfs = 12; ev[n].dwData = 0; n++;
    }
    prev = ok ? src : ~0u;      /* botao ja apertado quando o menu abre nao conta */
    return n;
}

static HRESULT WINAPI M_QI(DEV, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_Unk) || IsEqualGUID(iid, &IID_DI8DevA)) {
        *out = self; InterlockedIncrement(&((Wrap *)self)->ref); return S_OK;
    }
    return MR(QueryInterface)(M(), iid, out);
}
static ULONG WINAPI M_AddRef(DEV) { return InterlockedIncrement(&((Wrap *)self)->ref); }
static ULONG WINAPI M_Release(DEV)
{
    LONG r = InterlockedDecrement(&((Wrap *)self)->ref);
    if (!r) { MR(Release)(M()); HeapFree(GetProcessHeap(), 0, self); }
    return r;
}
static HRESULT WINAPI M_GetDeviceData(DEV, DWORD cb, LPDIDEVICEOBJECTDATA d, LPDWORD n, DWORD fl)
{
    DIDEVICEOBJECTDATA ev[4]; DWORD cap, i, k;
    HRESULT hr;
    if (!n) return E_POINTER;
    cap = *n;
    hr = MR(GetDeviceData)(M(), cb, d, n, fl);
    if (SUCCEEDED(hr) && d && cb == sizeof *d)
        for (i = 0; i < *n; i++) if (d[i].dwOfs >= 12) g_kbdTick = ++g_ticks;      /* botoes; so mover nao conta */
    if (FAILED(hr) || !d || cb != sizeof *d || (fl & DIGDD_PEEK) || cap < 4 || *n > cap - 4) return hr;
    memset(ev, 0, sizeof ev);
    k = menuEvents(((Wrap *)self)->wnd, ev);
    for (i = 0; i < k; i++) { ev[i].dwTimeStamp = GetTickCount(); d[(*n)++] = ev[i]; }
    return hr;
}
static HRESULT WINAPI K_GetDeviceData(DEV, DWORD cb, LPDIDEVICEOBJECTDATA d, LPDWORD n, DWORD fl)
{
    DWORD cap, i; HRESULT hr;
    if (!n) return E_POINTER;
    cap = *n;
    hr = MR(GetDeviceData)(M(), cb, d, n, fl);
    if (SUCCEEDED(hr) && d && *n) g_kbdTick = ++g_ticks;
    if (FAILED(hr) || !d || cb != sizeof *d || (fl & DIGDD_PEEK) || cap < 2 || *n > cap - 2) return hr;
    if (escPressed())
        for (i = 0; i < 2; i++) {       /* aperta e solta */
            memset(&d[*n], 0, sizeof *d);
            d[*n].dwOfs = DIK_ESCAPE; d[*n].dwData = i ? 0 : 0x80; d[*n].dwTimeStamp = GetTickCount();
            (*n)++;
        }
    return hr;
}
static HRESULT WINAPI M_SetCooperativeLevel(DEV, HWND w, DWORD fl) { ((Wrap *)self)->wnd = w; return MR(SetCooperativeLevel)(M(), w, fl); }
static HRESULT WINAPI M_GetCapabilities(DEV, LPDIDEVCAPS c) { return MR(GetCapabilities)(M(), c); }
static HRESULT WINAPI M_EnumObjects(DEV, LPDIENUMDEVICEOBJECTSCALLBACKA c, LPVOID r, DWORD f) { return MR(EnumObjects)(M(), c, r, f); }
static HRESULT WINAPI M_GetProperty(DEV, REFGUID g, LPDIPROPHEADER h) { return MR(GetProperty)(M(), g, h); }
static HRESULT WINAPI M_SetProperty(DEV, REFGUID g, LPCDIPROPHEADER h) { return MR(SetProperty)(M(), g, h); }
static HRESULT WINAPI M_Acquire(DEV) { return MR(Acquire)(M()); }
static HRESULT WINAPI M_Unacquire(DEV) { return MR(Unacquire)(M()); }
static HRESULT WINAPI M_GetDeviceState(DEV, DWORD cb, LPVOID d) { return MR(GetDeviceState)(M(), cb, d); }
static HRESULT WINAPI M_SetDataFormat(DEV, LPCDIDATAFORMAT f) { return MR(SetDataFormat)(M(), f); }
static HRESULT WINAPI M_SetEventNotification(DEV, HANDLE h) { return MR(SetEventNotification)(M(), h); }
static HRESULT WINAPI M_GetObjectInfo(DEV, LPDIDEVICEOBJECTINSTANCEA o, DWORD a, DWORD b) { return MR(GetObjectInfo)(M(), o, a, b); }
static HRESULT WINAPI M_GetDeviceInfo(DEV, LPDIDEVICEINSTANCEA d) { return MR(GetDeviceInfo)(M(), d); }
static HRESULT WINAPI M_RunControlPanel(DEV, HWND w, DWORD f) { return MR(RunControlPanel)(M(), w, f); }
static HRESULT WINAPI M_Initialize(DEV, HINSTANCE h, DWORD v, REFGUID g) { return MR(Initialize)(M(), h, v, g); }
static HRESULT WINAPI M_Poll(DEV) { return MR(Poll)(M()); }

/* Metodos de force feedback e action map nao existem para mouse e teclado: mesmas respostas do controle virtual. */
static IDirectInputDevice8AVtbl g_kbdVtbl;     /* igual ao do mouse, com K_GetDeviceData */
static IDirectInputDevice8AVtbl g_mouseVtbl = {
    M_QI, M_AddRef, M_Release, M_GetCapabilities, M_EnumObjects, M_GetProperty,
    M_SetProperty, M_Acquire, M_Unacquire, M_GetDeviceState, M_GetDeviceData,
    M_SetDataFormat, M_SetEventNotification, M_SetCooperativeLevel, M_GetObjectInfo,
    M_GetDeviceInfo, M_RunControlPanel, M_Initialize, P_CreateEffect, P_EnumEffects,
    P_GetEffectInfo, P_GetForceFeedbackState, P_SendForceFeedbackCommand,
    P_EnumCreatedEffectObjects, P_Escape, M_Poll, P_SendDeviceData,
    P_EnumEffectsInFile, P_WriteEffectToFile, P_BuildActionMap, P_SetActionMap,
    P_GetImageInfo
};

/* ------------------------------------------------- IDirectInput8A (proxy) */

typedef struct { IDirectInput8AVtbl *lpVtbl; LONG ref; IDirectInput8A *real; } DI;
#define DISELF DI *s = (DI *)self
#define DIP IDirectInput8A *self

static HRESULT WINAPI D_QI(DIP, REFIID iid, void **out)
{
    DISELF;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_Unk) || IsEqualGUID(iid, &IID_DI8A)) {
        *out = self; InterlockedIncrement(&s->ref); return S_OK;
    }
    return IDirectInput8_QueryInterface(s->real, iid, out);
}
static ULONG WINAPI D_AddRef(DIP) { DISELF; return InterlockedIncrement(&s->ref); }
static ULONG WINAPI D_Release(DIP)
{
    DISELF; LONG r = InterlockedDecrement(&s->ref);
    if (!r) { IDirectInput8_Release(s->real); HeapFree(GetProcessHeap(), 0, s); }
    return r;
}
static HRESULT WINAPI D_CreateDevice(DIP, REFGUID g, LPDIRECTINPUTDEVICE8A *out, LPUNKNOWN u)
{
    DISELF; Pad *p;
    if (!out) return E_POINTER;
    if (IsEqualGUID(g, &GUID_Mouse) || IsEqualGUID(g, &GUID_Keyboard)) {
        Wrap *m; HRESULT hr = IDirectInput8_CreateDevice(s->real, g, out, u);
        if (FAILED(hr) || !(m = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *m))) return hr;
        g_kbdVtbl = g_mouseVtbl; g_kbdVtbl.GetDeviceData = K_GetDeviceData;
        m->lpVtbl = IsEqualGUID(g, &GUID_Mouse) ? &g_mouseVtbl : &g_kbdVtbl; m->ref = 1; m->real = *out;
        loadXInput();
        *out = (IDirectInputDevice8A *)m;
        return hr;
    }
    if (!IsEqualGUID(g, &GUID_PadInstance) && !IsEqualGUID(g, &GUID_PadProduct))
        return IDirectInput8_CreateDevice(s->real, g, out, u);
    *out = NULL;
    if (!(p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *p))) return E_OUTOFMEMORY;
    p->lpVtbl = &g_padVtbl; p->ref = 1;
    loadXInput();
    logf_("controle virtual criado");
    *out = (IDirectInputDevice8A *)p;
    return DI_OK;
}
static HRESULT WINAPI D_EnumDevices(DIP, DWORD type, LPDIENUMDEVICESCALLBACKA cb, LPVOID ref, DWORD fl)
{
    DISELF; DIDEVICEINSTANCEA d;
    logf_("EnumDevices tipo=%lu flags=%lx", type, fl);
    if (cb && (type == DI8DEVCLASS_GAMECTRL || type == DI8DEVCLASS_ALL || type == DI8DEVTYPE_GAMEPAD)
        && !(fl & DIEDFL_FORCEFEEDBACK)) {
        d.dwSize = sizeof d; describe(&d);
        if (cb(&d, ref) == DIENUM_STOP) return DI_OK;
        /* O proprio controle de Xbox tambem aparece no DirectInput real: ocultar evita duplicar. */
        if (type != DI8DEVCLASS_ALL && !g_others) return DI_OK;
    }
    return IDirectInput8_EnumDevices(s->real, type, cb, ref, fl);
}
static HRESULT WINAPI D_GetDeviceStatus(DIP, REFGUID g)
{
    DISELF;
    return IsEqualGUID(g, &GUID_PadInstance) ? DI_OK : IDirectInput8_GetDeviceStatus(s->real, g);
}
static HRESULT WINAPI D_RunControlPanel(DIP, HWND w, DWORD f) { DISELF; return IDirectInput8_RunControlPanel(s->real, w, f); }
static HRESULT WINAPI D_Initialize(DIP, HINSTANCE h, DWORD v) { DISELF; return IDirectInput8_Initialize(s->real, h, v); }
static HRESULT WINAPI D_FindDevice(DIP, REFGUID g, LPCSTR n, LPGUID o) { DISELF; return IDirectInput8_FindDevice(s->real, g, n, o); }
static HRESULT WINAPI D_EnumDevicesBySemantics(DIP, LPCSTR u, LPDIACTIONFORMATA a, LPDIENUMDEVICESBYSEMANTICSCBA cb, LPVOID r, DWORD f)
{ DISELF; return IDirectInput8_EnumDevicesBySemantics(s->real, u, a, cb, r, f); }
static HRESULT WINAPI D_ConfigureDevices(DIP, LPDICONFIGUREDEVICESCALLBACK cb, LPDICONFIGUREDEVICESPARAMSA p, DWORD f, LPVOID r)
{ DISELF; return IDirectInput8_ConfigureDevices(s->real, cb, p, f, r); }

static IDirectInput8AVtbl g_diVtbl = {
    D_QI, D_AddRef, D_Release, D_CreateDevice, D_EnumDevices, D_GetDeviceStatus,
    D_RunControlPanel, D_Initialize, D_FindDevice, D_EnumDevicesBySemantics, D_ConfigureDevices
};

/* --------------------------------------------------------------- exports */

static FARPROC real(const char *name)
{
    if (!g_real) {
        char path[MAX_PATH + 16];
        UINT n = GetSystemDirectoryA(path, MAX_PATH);     /* SysWOW64 num processo de 32 bits */
        if (!n || n >= MAX_PATH) return NULL;
        lstrcatA(path, "\\dinput8.dll");
        g_real = LoadLibraryA(path);
    }
    return g_real ? GetProcAddress(g_real, name) : NULL;
}

HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD ver, REFIID iid, LPVOID *out, LPUNKNOWN outer)
{
    typedef HRESULT (WINAPI *Fn)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
    Fn fn = (Fn)(void *)real("DirectInput8Create");
    HRESULT hr; DI *d;
    if (!fn) return E_FAIL;
    if (!g_dir[0]) loadConfig();
    hr = fn(inst, ver, iid, out, outer);
    logf_("DirectInput8Create ver=%lx hr=%08lx ativo=%d", ver, hr, g_active);
    if (FAILED(hr) || !g_active || !IsEqualGUID(iid, &IID_DI8A)) return hr;
    if (!(d = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *d))) return hr;
    d->lpVtbl = &g_diVtbl; d->ref = 1; d->real = (IDirectInput8A *)*out;
    *out = d;
    return hr;
}
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }
HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID i, LPVOID *o)
{
    typedef HRESULT (WINAPI *Fn)(REFCLSID, REFIID, LPVOID *);
    Fn fn = (Fn)(void *)real("DllGetClassObject");
    return fn ? fn(c, i, o) : CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI DllRegisterServer(void) { return S_OK; }
HRESULT WINAPI DllUnregisterServer(void) { return S_OK; }

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) {
        g_self = h; DisableThreadLibraryCalls(h);
        loadConfig();
        if (g_active) { textInstall(); videoInstall(); }    /* o jogo ainda nao comecou a rodar */
    }
    return TRUE;
}
