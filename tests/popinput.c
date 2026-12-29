/* Executa SO as rotinas de input do POP.EXE real (sem janela do jogo, video ou som) contra a dinput8.dll do mod. */
#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <mmsystem.h>
#include <dinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define G "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Prince of Persia The Sands of Time\\"
#define U(a) (*(DWORD*)(a))
#define TC __attribute__((thiscall))
static int fails,moves,downs,ups,escs;static HWND wnd;
#define OK(c,...) do{int o=(c);if(!o)fails++;printf("%s ",o?"ok  ":"FAIL");printf(__VA_ARGS__);puts("");}while(0)
static void pad(const char*s){FILE*f=fopen("pad.txt","w");if(f){fputs(s,f);fclose(f);}}
static void*xmalloc(size_t n){return calloc(1,n);} static void xfree(void*p){free(p);}
static int xlog(const char*f,...){va_list a;va_start(a,f);printf("  [jogo] ");vprintf(f,a);va_end(a);return 0;}
static float xtime(void){return timeGetTime()/1000.0f;} static void xnop(void){}
static void TC onMove(void*t,void*p){moves++;}
static void TC onDown(void*t,int*e){if(e[0]==1)downs++;} static void TC onUp(void*t,int*e){if(e[0]==1)ups++;}
static void jmp(DWORD a,void*f){*(BYTE*)a=0xe9;U(a+1)=(DWORD)f-a-5;}
/* tecla entregue a pagina do menu */
static int kups;static void TC onKey(void*t,int*e){if(e[0]==0x1b)escs++;} static void TC onKeyUp(void*t,int*e){if(e[0]==0x1b)kups++;}
static int TC region(void*t){return 0;}
static BYTE kb[0x200];
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_KEYUP)((void TC(*)(void*,WPARAM))0x421d20)(kb,w);return DefWindowProcA(h,m,w,l);}
/* Troca uma funcao importada pela DLL do mod. O foco e simulado para o teste nao depender de quem usa o PC. */
static int patch(HMODULE m,const char*dll,const char*fn,void*to){BYTE*b=(BYTE*)m;IMAGE_NT_HEADERS32*nt=(void*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);IMAGE_IMPORT_DESCRIPTOR*d=(void*)(b+nt->OptionalHeader.DataDirectory[1].VirtualAddress);void*g=(void*)GetProcAddress(GetModuleHandleA(dll),fn);int n=0;
 for(;d->Name;d++)for(void**t=(void**)(b+d->FirstThunk);*t;t++)if(*t==g){DWORD o;VirtualProtect(t,4,PAGE_READWRITE,&o);*t=to;n++;}return n;}
static HWND fgw;static HWND WINAPI fg(void){return fgw;}
/* Mouse e teclado reais mudos: so entram os eventos que o mod acrescenta. */
static HRESULT WINAPI noData(IDirectInputDevice8A*t,DWORD c,LPDIDEVICEOBJECTDATA d,LPDWORD n,DWORD f){*n=0;return DI_OK;} static HRESULT WINAPI okDev(IDirectInputDevice8A*t){return DI_OK;}
static void mute(void*wrap,int i){static IDirectInputDevice8AVtbl vt[2];IDirectInputDevice8A*real=((IDirectInputDevice8A**)wrap)[2];vt[i]=*real->lpVtbl;vt[i].GetDeviceData=noData;vt[i].Poll=okDev;vt[i].Acquire=okDev;real->lpVtbl=&vt[i];}
static int child(void){
 BYTE*b=(BYTE*)0x400000;FILE*f=fopen(G"POP.EXE","rb");if(!f||VirtualAlloc(b,0x739000,MEM_COMMIT,PAGE_EXECUTE_READWRITE)!=b){printf("mapa falhou %lu\n",GetLastError());return 90;}
 fread(b,1,0x1000,f);IMAGE_NT_HEADERS32*nt=(void*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);IMAGE_SECTION_HEADER*s=IMAGE_FIRST_SECTION(nt);
 for(int i=0;i<nt->FileHeader.NumberOfSections;i++){fseek(f,s[i].PointerToRawData,0);fread(b+s[i].VirtualAddress,1,s[i].SizeOfRawData,f);}fclose(f);
 IMAGE_IMPORT_DESCRIPTOR*d=(void*)(b+nt->OptionalHeader.DataDirectory[1].VirtualAddress);
 for(;d->Name;d++){char*n=(char*)b+d->Name;if(_stricmp(n,"kernel32.dll")&&_stricmp(n,"user32.dll"))continue;HMODULE m=LoadLibraryA(n);DWORD*o=(DWORD*)(b+(d->OriginalFirstThunk?d->OriginalFirstThunk:d->FirstThunk)),*t=(DWORD*)(b+d->FirstThunk);for(;*o;o++,t++)if(!(*o>>31))*t=(DWORD)GetProcAddress(m,(char*)b+*o+2);}
 jmp(0x7260f0,xmalloc);jmp(0x727512,xfree);jmp(0x726cc6,xfree);jmp(0x41ad60,xlog);jmp(0x401070,xtime);jmp(0x667ac0,xnop);jmp(0x717040,onMove);jmp(0x712500,onDown);jmp(0x712560,onDown);jmp(0x712530,onUp);jmp(0x7124c0,onKey);jmp(0x7124e0,onKeyUp);jmp(0x4182d0,region);
 WNDCLASSA wc={0};wc.lpfnWndProc=wp;wc.lpszClassName="PopTeste";RegisterClassA(&wc);wnd=CreateWindowA("PopTeste","Teste PopXboxPad",WS_OVERLAPPEDWINDOW,50,50,300,100,0,0,0,0);
 pad("0 0 0 0 0 0 0");
 /* o processo se apresenta como o POP.EXE enquanto a DLL confere o executavel */
 void**peb=(void**)(__readfsdword(0x30)+8);void*base=*peb;*peb=(void*)0x400000;HMODULE m=LoadLibraryA(".\\dinput8.dll");*peb=base;IDirectInput8A*di=0;HRESULT(WINAPI*C)(HINSTANCE,DWORD,REFIID,void**,IUnknown*)=(void*)GetProcAddress(m,"DirectInput8Create");
 HINSTANCE self=GetModuleHandleA(0);OK(C(self,0x800,&IID_IDirectInput8A,(void**)&di,0)==0,"DirectInput8Create");
 #define PUMP for(MSG q;PeekMessageA(&q,0,0,0,1);)DispatchMessageA(&q)
 OK(patch(m,"user32","GetForegroundWindow",fg)>0,"foco simulado");fgw=wnd;
 /* gerenciador de input do jogo */
 DWORD M=0x80d080;static void*vec[8];static BYTE tbl[0x200],game[0x200],menu[0x100],mouse[0x40];static DWORD list[4],stk[2],scr[64];
 memset(tbl,0xff,sizeof tbl);U(M)=(DWORD)wnd;U(M+4)=(DWORD)di;*(BYTE*)(M+8)=1;*(float*)(M+0xc)=0.44f;*(float*)(M+0x10)=1.0f;
 /* teclado: construtor e leitura do jogo; o Init dele so acrescenta nomes de teclas */
 ((void*TC(*)(void*,void*))0x421b50)(kb,di);{IDirectInputDevice8A*k=0;DIPROPDWORD bf={{sizeof bf,16,0,0},256};
  OK(IDirectInput8_CreateDevice(di,&GUID_SysKeyboard,&k,0)==0&&IDirectInputDevice8_SetDataFormat(k,(void*)0x7c217c)==0&&IDirectInputDevice8_SetCooperativeLevel(k,wnd,5)==0&&IDirectInputDevice8_SetProperty(k,DIPROP_BUFFERSIZE,&bf.diph)==0,"POP: teclado com o formato do jogo");
  *(void**)(kb+8)=k;mute(k,0);}
 U(M+0x14)=(DWORD)kb;
 U(M+0x20)=U(M+0x24)=(DWORD)vec;U(M+0x28)=(DWORD)(vec+8);U(M+0x2c)=(DWORD)tbl;list[0]=(DWORD)list;U(M+0x3c)=(DWORD)list;
 stk[0]=(DWORD)scr;U(menu+0x10)=(DWORD)stk;*(short*)(menu+0x26)=320;*(short*)(menu+0x28)=240;U(0x80bbd8)=(DWORD)menu;U(0x80bc44)=(DWORD)game;
 ((void*TC(*)(void*,void*))0x421a20)(mouse,di);U(M+0x18)=(DWORD)mouse;
 OK(((BYTE TC(*)(void*,HWND))0x422460)(mouse,wnd),"POP: mouse iniciado pelo jogo");mute(*(void**)(mouse+8),1);
 OK(IDirectInput8_EnumDevices(di,4,(void*)0x41f600,(void*)M,1)==0,"POP: EnumDevices com o callback do jogo");
 int nj=(U(M+0x24)-U(M+0x20))/4;OK(nj==1,"POP: joystick registrado (%d)",nj);if(nj!=1)return 92;
 BYTE*j=vec[0];OK(*(WORD*)(j+0xb0)==0x44f&&*(WORD*)(j+0xb2)==0xb303,"POP: VID/PID %04x:%04x",*(WORD*)(j+0xb0),*(WORD*)(j+0xb2));*(float*)(j+0xac)=1.5f;
 /* a DLL final confere o executavel do processo: fazer o processo se apresentar como o POP.EXE */
 {void**ib=(void**)(__readfsdword(0x30)+8);void*o=*ib;*ib=(void*)0x400000;((void(*)(void))0x41fa10)();*ib=o;}
 /* mapeamento do perfil real, pelo carregador do proprio jogo */
 BYTE pf[4096];f=fopen(getenv("POPPROFILE"),"rb");int len=f?fread(pf,1,sizeof pf,f):0,nb=0;if(f)fclose(f);DWORD cnt=len?U(pf+0x28):0;
 static BYTE raw[4096];struct{BYTE*p;DWORD size,pos;}st;
 #define PADS ({int q=0;for(int i=0;i<46*3;i++)q+=tbl[i*2]>=2&&tbl[i*2]!=0xff;q;})
 #define LOADP(keep) do{DWORD w=6,c=0;memcpy(raw,pf+0x26,2);for(DWORD i=0;i<cnt;i++){BYTE*r=pf+0x2c+8*i;if(r[2]<2||(keep)){memcpy(raw+w,r,8);w+=8;c++;}}U(raw+2)=c;memcpy(raw+w,pf+0x2c+8*cnt,4);st.p=raw;st.size=w+4;st.pos=0;((void TC(*)(void*,void*))0x41efc0)((void*)M,&st);}while(0)
 static BYTE full[0x200];LOADP(1);nb=PADS;memcpy(full,tbl,sizeof tbl);
 ((void(*)(void))0x41fa10)();OK(!memcmp(full,tbl,sizeof tbl),"PERFIL com controle: mapeamento do jogador intacto");
 LOADP(0);OK(PADS==0,"PERFIL salvo sem o mod: jogo carrega 0 acoes no controle (%d)",PADS);
 ((void(*)(void))0x41fa10)();OK(!memcmp(full,tbl,sizeof tbl),"PERFIL salvo sem o mod: mapeamento padrao aplicado (%d acoes)",PADS);
 #define FRAME (((void(*)(void))0x41fa10)())
 #define ACT U(0x80d074)
 struct{const char*in;DWORD a;const char*n;}T[]={{"1000 0 0 0 0 0 0",1,"A = pular"},{"2000 0 0 0 0 0 0",2,"B = cancelar"},{"8000 0 0 0 0 0 0",8,"Y = adaga"},{"0 255 0 0 0 0 0",0x10,"LT = rebobinar"},{"0 0 255 0 0 0 0",0x20,"RT = especial"},{"0100 0 0 0 0 0 0",0x40,"LB = visao alternativa"},{"0200 0 0 0 0 0 0",0x80,"RB = olhar"},{"0080 0 0 0 0 0 0",0x80,"RS = olhar"},{"0010 0 0 0 0 0 0",0x200,"Start = menu"},{"4000 0 0 0 0 0 0",4,"X = espada"},{"0 0 0 0 0 0 0",0,"neutro"}};
 for(int i=0;i<sizeof T/sizeof*T;i++){pad("0 0 0 0 0 0 0");for(int k=0;k<4;k++){FRAME;Sleep(5);}if(T[i].a==4||!T[i].a)Sleep(550);FRAME;pad(T[i].in);DWORD a=0;for(int k=0;k<4;k++){FRAME;a|=ACT;Sleep(8);}OK(a==T[i].a,"JOGO %s -> acoes %lx",T[i].n,a);}
 #define AX(w,v) ((void(*)(int,float*,int))0x41fd20)(0,v,w)
 float v[4];struct{const char*in;int w;const char*n;}A[]={{"0 0 0 0 32767 0 0",0,"LS cima"},{"0 0 0 0 -32767 0 0",0,"LS baixo"},{"0 0 0 -32767 0 0 0",0,"LS esquerda"},{"0 0 0 32767 0 0 0",0,"LS direita"},{"0 0 0 14000 0 0 0",0,"LS direita leve"},{"0 0 0 0 0 32767 0",1,"RS direita"},{"0 0 0 0 0 -32767 0",1,"RS esquerda"},{"0 0 0 0 0 0 32767",1,"RS cima"},{"0 0 0 0 0 0 -32767",1,"RS baixo"},{"0 0 0 0 0 0 0",0,"parado"}};
 float last=0;for(int i=0;i<10;i++){pad(A[i].in);FRAME;FRAME;float o[4]={0};AX(A[i].w,v);AX(!A[i].w,o);float mg=fabsf(v[0])+fabsf(v[1]),ot=fabsf(o[0])+fabsf(o[1]);int good=i==9?mg==0:i==4?mg>0.1f&&mg<0.9f:mg>0.95f;OK(good&&ot<0.01f,"JOGO %-16s -> %.2f %.2f",A[i].n,v[0],v[1]);}
 /* menus */
 #define MX (*(short*)(menu+0x26))
 #define MY (*(short*)(menu+0x28))
 #define RUN(ms) for(DWORD t0=GetTickCount();GetTickCount()-t0<(ms);){PUMP;FRAME;Sleep(8);}
 pad("0 0 0 0 0 0 0");RUN(50);*(int*)(menu+0x1c)=1;game[0x1a]=1;RUN(50);
 int x=MX,y=MY;RUN(200);OK(abs(MX-x)<3&&abs(MY-y)<3,"MENU cursor parado em neutro (%d,%d)",MX,MY);
 x=MX;y=MY;pad("0 0 0 32767 0 0 0");RUN(300);OK(MX-x>80&&abs(MY-y)<4,"MENU LS direita: x %d -> %d",x,MX);
 x=MX;pad("0 0 0 -32767 0 0 0");RUN(300);OK(x-MX>80,"MENU LS esquerda: x %d -> %d",x,MX);
 y=MY;pad("0 0 0 0 32767 0 0");RUN(300);OK(y-MY>80,"MENU LS cima: y %d -> %d",y,MY);
 y=MY;pad("2 0 0 0 0 0 0");RUN(300);OK(MY-y>50,"MENU direcional baixo: y %d -> %d",y,MY);
 pad("0 0 0 0 0 0 0");RUN(60);downs=ups=0;pad("1000 0 0 0 0 0 0");RUN(150);OK(downs==1&&ups==0&&!(ACT&1),"MENU A aperta: cliques=%d soltas=%d",downs,ups);
 pad("0 0 0 0 0 0 0");RUN(80);OK(downs==1&&ups==1,"MENU A solta: cliques=%d soltas=%d",downs,ups);
 /* controle nao vaza para o jogo com menu aberto, mesmo sem a pausa do jogo */
 game[0x1a]=0;pad("1000 0 0 32767 0 0 0");DWORD lk=0;for(int k=0;k<10;k++){FRAME;lk|=ACT;Sleep(8);}AX(0,v);OK(!(lk&1)&&!v[0]&&!v[1],"MENU sem pausa: nem pulo nem movimento (%lx %.2f %.2f)",lk,v[0],v[1]);game[0x1a]=1;pad("0 0 0 0 0 0 0");RUN(50);
 /* tela de controles: A clica, o jogo passa a esperar um botao com A e o analogico ainda apertados */
 pad("1000 0 0 32767 0 0 0");RUN(50);U(M+0x48)=0;*(BYTE*)(M+0x44)=1;for(int k=0;k<10;k++){FRAME;Sleep(8);}OK(U(M+0x48)==0,"CAPTURA ignora o que ja estava apertado (%lu)",U(M+0x48));
 pad("0 0 0 0 0 0 0");FRAME;FRAME;pad("8000 0 0 0 0 0 0");for(int k=0;k<6&&!U(M+0x48);k++){FRAME;Sleep(8);}OK(U(M+0x48)==3&&*(BYTE*)(M+0x45)==2&&*(BYTE*)(M+0x46)==3,"CAPTURA aceita Y: dispositivo %d controle %d",*(BYTE*)(M+0x45),*(BYTE*)(M+0x46));
 *(BYTE*)(M+0x44)=0;pad("0 0 0 0 0 0 0");RUN(60);
 escs=kups=0;pad("2000 0 0 0 0 0 0");RUN(150);OK(escs==1&&kups==1,"MENU B = Esc pelo teclado do jogo (%d/%d)",escs,kups);pad("0 0 0 0 0 0 0");RUN(50);pad("0010 0 0 0 0 0 0");RUN(150);OK(escs==2,"MENU Start = Esc (%d)",escs);
 /* criar perfil: o jogo le mensagens de janela; ao voltar com B apertado nao sai de dois menus */
 pad("0 0 0 0 0 0 0");RUN(50);kb[0xc]=1;RUN(50);escs=0;pad("2000 0 0 0 0 0 0");RUN(100);OK(escs==1,"MENU digitando nome: B = Esc (%d)",escs);kb[0xc]=0;RUN(100);OK(escs==1,"MENU B segurado nao fecha dois menus (%d)",escs);
 /* A clica e o menu fecha com A ainda apertado */
 pad("0 0 0 0 0 0 0");RUN(50);pad("1000 0 0 0 0 0 0");RUN(50);*(int*)(menu+0x1c)=0;game[0x1a]=0;DWORD a=0;for(int k=0;k<20;k++){FRAME;a|=ACT;Sleep(8);}
 OK(!(a&1),"menu fechou com A apertado: nao pula (%lx)",a);OK(!(mouse[0x18]&0x80),"menu fechou: botao do mouse solto");
 pad("0 0 0 0 0 0 0");RUN(50);pad("1000 0 0 0 0 0 0");RUN(50);OK(ACT&1,"A volta a pular depois de solto");
 /* Start abre o menu e nao deve fecha-lo na mesma apertada */
 pad("0 0 0 0 0 0 0");RUN(50);escs=0;pad("0010 0 0 0 0 0 0");FRAME;FRAME;*(int*)(menu+0x1c)=1;game[0x1a]=1;RUN(200);OK(escs==0,"Start que abriu o menu nao o fecha (%d)",escs);
 pad("dead");RUN(50);x=MX;RUN(100);OK(MX==x,"menu com controle desligado: sem movimento");
 printf("falhas=%d\n",fails);fflush(stdout);return fails;}
int main(int c,char**v){
 if(c>1){setvbuf(stdout,0,_IONBF,0);int r=child();fflush(stdout);TerminateProcess(GetCurrentProcess(),r);}
 char p[MAX_PATH],cmd[MAX_PATH+8];GetModuleFileNameA(0,p,MAX_PATH);sprintf(cmd,"\"%s\" x",p);STARTUPINFOA si={sizeof si};PROCESS_INFORMATION pi;
 int ok=0;for(int t=0;t<40&&!ok;t++){if(!CreateProcessA(p,cmd,0,0,TRUE,CREATE_SUSPENDED,0,0,&si,&pi))return 80;
  ok=VirtualAllocEx(pi.hProcess,(void*)0x400000,0x739000,MEM_RESERVE,PAGE_EXECUTE_READWRITE)!=0;if(!ok)TerminateProcess(pi.hProcess,1);}
 if(!ok){puts("reserva falhou");return 81;}
 ResumeThread(pi.hThread);DWORD r=99;if(WaitForSingleObject(pi.hProcess,40000)){puts("TIMEOUT");TerminateProcess(pi.hProcess,1);}GetExitCodeProcess(pi.hProcess,&r);printf("codigo %lx\n",r);return r;}
