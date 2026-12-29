/* O que dinput8.c, video.c e text.c usam um do outro. */
#ifndef POPMOD_H
#define POPMOD_H
#include <windows.h>

void logf_(const char *fmt, ...);
int  iniInt(const char *sec, const char *key, int def, int lo, int hi);
BOOL knownExe(void);

/* Icones, na ordem de g_map (botoes) e depois os dois analogicos em movimento. */
enum { IC_A, IC_B, IC_X, IC_Y, IC_LT, IC_RT, IC_LB, IC_RB, IC_START, IC_BACK, IC_LS, IC_RS,
       IC_MOVE, IC_CAM, IC_COUNT };
int  actionIcon(int action);    /* icone do controle ligado a acao, ou -1 */
BOOL padInUse(void);            /* ha controle e ele foi usado depois do teclado/mouse */

/* Troca o destino dos "call" em at[]; so mexe se todos chamarem target. */
BOOL redirect(const DWORD *at, int n, DWORD target, void *to);
#define REDIRECT(target, to, ...) redirect((const DWORD[]){__VA_ARGS__}, sizeof((const DWORD[]){__VA_ARGS__}) / 4, target, to)

/* Chamar uma vez, antes de o jogo comecar a rodar: primeiro os textos, depois a imagem. */
void textInstall(void);
void videoInstall(void);

const char *gameText(const char *s);        /* traducao, ou o proprio texto */
const char *subtitleNow(double now);        /* legenda deste instante, ou "" */
BOOL textTranslated(void);
BOOL textSubtitles(void);
#endif
