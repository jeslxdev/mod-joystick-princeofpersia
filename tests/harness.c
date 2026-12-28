#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
#include <string.h>
static IDirectInputDevice8A*dev;static IDirectInput8A*di;static int count,fails;
#define OK(c,...) do{int o=(c);if(!o)fails++;printf("%s ",o?"ok  ":"FAIL");printf(__VA_ARGS__);puts("");}while(0)
static BOOL CALLBACK cb(LPCDIDEVICEINSTANCEA i,LPVOID r){count++;printf("  enum: %s\n",i->tszProductName);if(!dev)IDirectInput8_CreateDevice(di,&i->guidInstance,&dev,NULL);return TRUE;}
static void pad(const char*s){FILE*f=fopen("pad.txt","w");fputs(s,f);fclose(f);}
static DIJOYSTATE rd(void){DIJOYSTATE j;HRESULT h=IDirectInputDevice8_Poll(dev);if(FAILED(h)){IDirectInputDevice8_Acquire(dev);}h=IDirectInputDevice8_GetDeviceState(dev,sizeof j,&j);if(FAILED(h))printf("state %lx\n",h);return j;}
static int btns(DIJOYSTATE*j){int m=0;for(int i=0;i<32;i++)if(j->rgbButtons[i]&0x80)m|=1<<i;return m;}
/* "uptime": a DLL ve o Windows ligado ha mais de 25 dias (GetTickCount acima de 2^31) */
static DWORD base;static DWORD WINAPI tick(void){return 0x80001000u+(DWORD)(GetTickCount64()-base);}
/* Troca uma funcao importada pela DLL do mod. O foco e simulado para o teste nao depender de quem usa o PC. */
static int patch(HMODULE m,const char*dll,const char*fn,void*to){BYTE*b=(BYTE*)m;IMAGE_NT_HEADERS32*nt=(void*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);IMAGE_IMPORT_DESCRIPTOR*d=(void*)(b+nt->OptionalHeader.DataDirectory[1].VirtualAddress);void*g=(void*)GetProcAddress(GetModuleHandleA(dll),fn);int n=0;
 for(;d->Name;d++)for(void**t=(void**)(b+d->FirstThunk);*t;t++)if(*t==g){DWORD o;VirtualProtect(t,4,PAGE_READWRITE,&o);*t=to;n++;}return n;}
static HWND fgw;static HWND WINAPI fg(void){return fgw;}
int main(int ac,char**av){DeleteFileA("pad0.txt");
 HWND w=CreateWindowA("STATIC","PopXboxPad teste",WS_OVERLAPPEDWINDOW,50,50,300,100,0,0,0,0);
 HMODULE m=LoadLibraryA(".\\dinput8.dll");char p[260];GetModuleFileNameA(m,p,260);printf("dll %s\n",p);if(ac>1){base=(DWORD)GetTickCount64();OK(patch(m,"kernel32","GetTickCount",tick)>0,"GetTickCount simulado: 25+ dias ligado");}OK(patch(m,"user32","GetForegroundWindow",fg)>0,"foco simulado");fgw=w;
 HRESULT(WINAPI*C)(HINSTANCE,DWORD,REFIID,void**,IUnknown*)=(void*)GetProcAddress(m,"DirectInput8Create");
 OK(C(GetModuleHandle(0),0x800,&IID_IDirectInput8A,(void**)&di,0)==0,"DirectInput8Create");
 IDirectInputDevice8A*k=0;unsigned char ks[256];
 OK(IDirectInput8_CreateDevice(di,&GUID_SysKeyboard,&k,0)==0&&k,"teclado real criado");
 OK(IDirectInputDevice8_SetDataFormat(k,&c_dfDIKeyboard)==0&&IDirectInputDevice8_SetCooperativeLevel(k,w,10)==0,"teclado configurado");
 IDirectInputDevice8_Acquire(k);OK(IDirectInputDevice8_GetDeviceState(k,256,ks)==0,"teclado lido");
 OK(IDirectInput8_EnumDevices(di,4,cb,0,1)==0&&count==1&&dev,"EnumDevices: 1 controle");
 OK(IDirectInputDevice8_SetDataFormat(dev,&c_dfDIJoystick)==0,"SetDataFormat");
 OK(IDirectInputDevice8_SetCooperativeLevel(dev,w,5)==0,"SetCooperativeLevel");
 DIPROPDWORD d={{20,16,0,0},2500};OK(IDirectInputDevice8_SetProperty(dev,DIPROP_DEADZONE,&d.diph)==0,"SetProperty deadzone");
 OK(IDirectInputDevice8_GetProperty(dev,(REFGUID)24,&d.diph)==0&&d.dwData==0xB303044F,"VID/PID %08lx",d.dwData);
 pad("1000 0 0 0 0 0 0");
 DIJOYSTATE j;
 struct{const char*in;int b;const char*n;}T[]={{"1000 0 0 0 0 0 0",1<<0,"A=pular"},{"2000 0 0 0 0 0 0",1<<2,"B=cancelar"},{"4000 0 0 0 0 0 0",1<<1,"X=espada"},{"8000 0 0 0 0 0 0",1<<3,"Y=adaga"},{"0 255 0 0 0 0 0",1<<4,"LT=rebobinar"},{"0 0 255 0 0 0 0",1<<6,"RT=especial"},{"0 255 255 0 0 0 0",0x50,"LT+RT juntos"},{"0 20 20 0 0 0 0",0,"gatilho leve ignorado"},{"0100 0 0 0 0 0 0",1<<5,"LB=visao alt"},{"0200 0 0 0 0 0 0",1<<7,"RB=olhar"},{"0010 0 0 0 0 0 0",1<<8,"Start=menu"},{"0020 0 0 0 0 0 0",0,"Back=nada"},{"0040 0 0 0 0 0 0",0,"LS=nada"},{"0080 0 0 0 0 0 0",1<<7,"RS=olhar"},{"3000 0 0 0 0 0 0",5,"A+B"}};
 for(int i=0;i<sizeof T/sizeof*T;i++){pad(T[i].in);j=rd();OK(btns(&j)==T[i].b,"%s -> %x",T[i].n,btns(&j));}
 pad("0 0 0 0 32767 0 0");j=rd();OK(j.lY==-32767&&!j.lX,"LS cima Y=%ld",j.lY);
 pad("0 0 0 -32768 0 0 0");j=rd();OK(j.lX==-32767&&!j.lY,"LS esquerda X=%ld",j.lX);
 pad("0 0 0 23170 23170 0 0");j=rd();OK(j.lX>23000&&j.lY<-23000,"LS diagonal %ld,%ld",j.lX,j.lY);
 pad("0 0 0 16000 0 0 0");j=rd();OK(j.lX>10000&&j.lX<14000,"LS meio curso X=%ld",j.lX);
 pad("0 0 0 5000 -3000 4000 4000");j=rd();OK(!j.lX&&!j.lY&&!j.lRz&&!j.rglSlider[0],"zona morta");
 pad("0 0 0 0 0 32767 0");j=rd();OK(j.lRz==32767&&!j.rglSlider[0],"RS direita Rz=%ld",j.lRz);
 pad("0 0 0 0 0 0 32767");j=rd();OK(j.rglSlider[0]==-32767&&!j.lRz,"RS cima slider=%ld",j.rglSlider[0]);
 int pv[][2]={{0,-1},{1,0},{9,4500},{8,9000},{10,13500},{2,18000},{6,22500},{4,27000},{5,31500}};
 for(int i=0;i<9;i++){char s[40];sprintf(s,"%x 0 0 0 0 0 0",pv[i][0]);pad(s);j=rd();OK((int)j.rgdwPOV[0]==pv[i][1],"POV %d",(int)j.rgdwPOV[0]);}
 pad("dead");j=rd();OK(!btns(&j)&&j.rgdwPOV[0]==(DWORD)-1&&!j.lX,"desconectado = neutro");
 pad("1000 0 0 0 0 0 0");Sleep(2100);j=rd();OK(btns(&j)==1,"reconectado %x",btns(&j));
 /* segundo controle parado no slot 0: o que esta sendo usado (slot 1) tem de prevalecer */
 pad("dead");j=rd();fclose(fopen("pad0.txt","w"));Sleep(2100);j=rd();OK(!btns(&j),"so o controle parado ligado: neutro");
 pad("1000 0 0 0 0 0 0");Sleep(5200);j=rd();OK(btns(&j)==1,"controle em uso vence o parado %x",btns(&j));
 pad("0 0 0 0 0 0 0");j=rd();pad("2000 0 0 0 0 0 0");j=rd();OK(btns(&j)==4,"continua no controle certo %x",btns(&j));DeleteFileA("pad0.txt");
 pad("1000 0 0 0 0 0 0");fgw=GetDesktopWindow();j=rd();OK(!btns(&j),"sem foco = neutro");fgw=w;j=rd();OK(btns(&j)==1,"foco de volta");
 IDirectInputDevice8_Unacquire(dev);OK(IDirectInputDevice8_Release(dev)==0,"release");IDirectInputDevice8_Release(k);IDirectInput8_Release(di);
 printf("falhas=%d\n",fails);return fails;}
