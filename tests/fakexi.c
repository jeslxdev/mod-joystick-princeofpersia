/* Se existir pad0.txt, o slot 0 tem um segundo controle, sempre parado.
 * XInput falso para teste: le "botoes LT RT LX LY RX RY" (hex/dec) de um arquivo ao lado da DLL */
#include <windows.h>
#include <xinput.h>
#include <stdio.h>
#include <string.h>
static char f[MAX_PATH];
BOOL WINAPI DllMain(HINSTANCE h,DWORD w,LPVOID r){if(w==1){GetModuleFileNameA(h,f,MAX_PATH);strcpy(strrchr(f,'\\')+1,"pad.txt");}return TRUE;}
__declspec(dllexport) DWORD WINAPI XInputGetState(DWORD i,XINPUT_STATE*s){
 FILE*p;int b=0,lt=0,rt=0,a=0,c=0,d=0,e=0;static XINPUT_STATE last;
 if(i==0){char g[MAX_PATH+4];strcpy(g,f);strcpy(strrchr(g,'\\')+1,"pad0.txt");if(GetFileAttributesA(g)!=INVALID_FILE_ATTRIBUTES){memset(s,0,sizeof *s);return 0;}}
 if(i!=1)return ERROR_DEVICE_NOT_CONNECTED; /* slot 1 de proposito */
 if((p=fopen(f,"r"))){int n=fscanf(p,"%x %d %d %d %d %d %d",&b,&lt,&rt,&a,&c,&d,&e);fclose(p);
  if(n==1&&b==0xdead)return ERROR_DEVICE_NOT_CONNECTED;
  if(n==7){last.dwPacketNumber++;last.Gamepad.wButtons=b;last.Gamepad.bLeftTrigger=lt;last.Gamepad.bRightTrigger=rt;last.Gamepad.sThumbLX=a;last.Gamepad.sThumbLY=c;last.Gamepad.sThumbRX=d;last.Gamepad.sThumbRY=e;}}
 *s=last;return 0;}
