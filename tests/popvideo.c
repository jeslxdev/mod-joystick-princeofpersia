/* Testa a parte de imagem do mod: usa as rotinas de texto e camera do POP.EXE real e um Direct3D 9 em janela oculta. */
#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define U(a) (*(DWORD*)(a))
#define F(a) (*(float*)(a))
#define S(a) (*(short*)(a))
static int fails;
#define OK(c,...) do{int o=(c);if(!o)fails++;printf("%s ",o?"ok  ":"FAIL");printf(__VA_ARGS__);puts("");}while(0)
static void jmp(DWORD a,void*f){*(BYTE*)a=0xe9;U(a+1)=(DWORD)f-a-5;}
static void*xmalloc(size_t n){return calloc(1,n);} static void xfree(void*p){free(p);}
static int xlog(const char*f,...){return 0;} static void xnop(void){}
static int nada0(void){return 0;}
static BYTE*font;static void*fontOf(void*m,int i){return font;}
static const char*keyName(int t){return t=='M'?"W, A, S, D":"Barra";}
static HWND wnd;static D3DPRESENT_PARAMETERS asked;static IDirect3DDevice9*dev;static int refuse;
/* IDirect3D9 falso: anota o que o jogo pediria em tela cheia e cria em janela oculta */
static HRESULT WINAPI fCreate(IDirect3D9*t,UINT a,D3DDEVTYPE ty,HWND w,DWORD fl,D3DPRESENT_PARAMETERS*pp,IDirect3DDevice9**out){
 asked=*pp;if(refuse&&pp->BackBufferWidth!=800)return D3DERR_INVALIDCALL;D3DPRESENT_PARAMETERS q=*pp;q.Windowed=TRUE;q.FullScreen_RefreshRateInHz=0;q.hDeviceWindow=wnd;q.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
 IDirect3D9*r=Direct3DCreate9(D3D_SDK_VERSION);HRESULT h=IDirect3D9_CreateDevice(r,0,ty,wnd,fl,&q,out);if(!FAILED(h))dev=*out;return h;}
static void*fv[17];static void**fobj=fv;static void*fd3d[1];
static IDirect3D9*WINAPI fCreate9(UINT v){static void*vt[17];vt[16]=fCreate;fd3d[0]=vt;return(IDirect3D9*)fd3d;}
static const char*len_s;
static int glyphs(BYTE*g,int n,char*out){for(int i=0;i<n;i++)out[i]=g[i*16];out[n]=0;return n;}
static void show(const char*t){for(;*t;t++)if(*t>=32)putchar(*t);else printf("<%02x>",*t);puts("");}
/* chama o desvio das letras com edi = letra */
static void callGlyph(BYTE*e,int*a){DWORD fn=0x43f054+5+U(0x43f055);
 __asm__ volatile("pushl %%edi\n\t movl %2,%%edi\n\t subl $36,%%esp\n\t movl %1,%%esi\n\t pushl %%edi\n\t leal 4(%%esp),%%edi\n\t movl $9,%%ecx\n\t cld\n\t rep movsl\n\t popl %%edi\n\t call *%0\n\t addl $36,%%esp\n\t popl %%edi":"+a"(fn),"+d"(a):"b"(e):"ecx","esi","memory","cc","xmm0","xmm1","xmm2","xmm3","xmm4","xmm5","xmm6","xmm7");}
static int emitted;static void drawn(void){emitted++;}
static BYTE obj[0x600],gl[64*256],blk[0x40],gobj[0x40];
#define DST(a) ((a)+5+U((a)+1)) /* destino do call que esta em a */
static int layout(const char*t,char*out){float sc[2]={-1.0f,-1.0f};
 memset(obj,0,sizeof obj);memset(gl,0,sizeof gl);memset(blk,0,sizeof blk);
 static DWORD ten=10,p1[2],p2[2];U(obj)=(DWORD)&ten;obj[0xc]=1;S(obj+0x18)=1920;S(obj+0x1a)=1080;U(obj+0x1c)=(DWORD)gl;U(obj+0x20)=(DWORD)blk;
 int n=((int(*)(const char*))DST(0x427642))(t);((void(*)(void*,void*,const char*,int,float,float,int))DST(0x42766f))(obj,gl,t,n,0.05f,0.05f,-1);
 S(blk+6)=S(blk+10)=n;U(gobj)=0x4000;U(gobj+0x14)=(DWORD)p1;p1[0]=(DWORD)p2;p2[0]=(DWORD)obj;
 glyphs(gl,n,out);((void(*)(void*,int,int,int,float*))0x43d340)(gobj,0,0,n,sc);return n;}
/* arquivo de textos dos menus, tirado do POPData.BF instalado */
static char popdir[MAX_PATH];static BYTE*mf;static int mfn,mfp;
static void*fOpen(const char*n,const char*m){char p[MAX_PATH+16];sprintf(p,"%s\\POPData.BF",popdir);FILE*f=fopen(p,"rb");if(!f)return 0;fseek(f,0x1067+62,0);mfn=20879;mf=malloc(mfn);fread(mf,1,mfn,f);fclose(f);return mf;}
static int fSeek(void*f,int o,int w){mfp=w==2?mfn+o:o;return 0;}static int fTell(void*f){return mfp;}static int fRead(void*b,int s,int n,void*f){memcpy(b,mf,n*s);return n;}static int fClose(void*f){return 0;}
static const char*menuText(void*obj,const char*sec,const char*key){static DWORD a[7],b[7];typedef void*(__thiscall*Set)(void*,const char*,int);memset(a,0,28);memset(b,0,28);a[6]=b[6]=15;((Set)0x403dc0)(a,sec,strlen(sec));((Set)0x403dc0)(b,key,strlen(key));return((const char*(__thiscall*)(void*,void*,void*))0x417940)(obj,a,b);}
/* pixels claros na faixa das legendas, na ultima tela gravada pelo mod */
static int subPixels(int*num){char n[64];BITMAPFILEHEADER fh;BITMAPINFOHEADER ih;FILE*f=0,*g;int k=0,c=0;for(;k<200;k++){sprintf(n,"PopXboxPad_%03d.bmp",k);g=fopen(n,"rb");if(!g)break;if(f)fclose(f);f=g;}*num=k;if(!f)return -1;
 fread(&fh,1,sizeof fh,f);fread(&ih,1,sizeof ih,f);int w=ih.biWidth,h=abs(ih.biHeight);DWORD*r=malloc(w*4);for(int y=h*0.8;y<h;y++){fseek(f,fh.bfOffBits+y*w*4,0);fread(r,4,w,f);for(int x=0;x<w;x++)if((r[x]&255)>240&&(r[x]>>8&255)>240&&(r[x]>>16&255)>240)c++;}free(r);fclose(f);return c;}
static BYTE bink[0x40];static DWORD res1[8]={0x1100b0,1},res2[8]={0x110118,1};
static void voice(int i,DWORD*r,int on){DWORD*v=(DWORD*)(0xb15d80+i*32);v[0]=!on;v[1]=on;v[5]=100+i;v[6]=(DWORD)r;v[7]=0;}
static int child(void){
 char dir[MAX_PATH],path[MAX_PATH];GetEnvironmentVariableA("POPDIR",dir,MAX_PATH);strcpy(popdir,dir);sprintf(path,"%s\\POP.EXE",dir);
 BYTE*b=(BYTE*)0x400000;FILE*f=fopen(path,"rb");if(!f||VirtualAlloc(b,0x739000,MEM_COMMIT,PAGE_EXECUTE_READWRITE)!=b){printf("mapa falhou\n");return 90;}
 fread(b,1,0x1000,f);IMAGE_NT_HEADERS32*nt=(void*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);IMAGE_SECTION_HEADER*s=IMAGE_FIRST_SECTION(nt);
 for(int i=0;i<nt->FileHeader.NumberOfSections;i++){fseek(f,s[i].PointerToRawData,0);fread(b+s[i].VirtualAddress,1,s[i].SizeOfRawData,f);}fclose(f);
 jmp(0x73cac6,fCreate9);jmp(0x43bbb0,fontOf);jmp(0x43e7a0,drawn);jmp(0x41a510,keyName);jmp(0x42b750,cosf);jmp(0x42b700,sinf);
 WNDCLASSA wc={0};wc.lpfnWndProc=DefWindowProcA;wc.lpszClassName="PopVideo";RegisterClassA(&wc);wnd=CreateWindowA("PopVideo","",WS_POPUP,0,0,1920,1080,0,0,0,0);
 /* objetos do jogo */
 static BYTE set[0x200],disp[0x900],mgr[0x40];U(set+0x90)=800;U(set+0x94)=600;U(set+0x98)=32;U(set+0x9c)=1;U(0x80c0c4)=(DWORD)set;U(0x9ec518)=(DWORD)disp;U(disp+0xa4)=800;U(disp+0xa8)=600;U(0x80bbd8)=(DWORD)mgr;
 static DWORD m0[8],m1[8],m2[8];U(0x9ec760)=(DWORD)m0;m0[5]=(DWORD)m1;m1[0]=(DWORD)m2;static BYTE r0[0x40],r1[0x100];U(0xaf5650)=(DWORD)r0;U(r0+0x30)=(DWORD)r1;U(r1+0x90)=(DWORD)disp;
 font=calloc(1,0x1000);for(int i=0;i<224;i++){F(font+i*16+0xc)=0;F(font+i*16+0x10)=i?0.05f:0.02f;F(font+i*16+0x14)=0;F(font+i*16+0x18)=0.1f;}*(WORD*)(font+0xe0c)=512;*(WORD*)(font+0xe0e)=512;
 /* o processo se apresenta como o POP.EXE enquanto a DLL confere o executavel */
 void**ib=(void**)(__readfsdword(0x30)+8);void*o=*ib;*ib=(void*)0x400000;HMODULE m=LoadLibraryA(".\\dinput8.dll");*ib=o;OK(m!=0,"DLL carregada (%lu)",GetLastError());if(!m)return 91;
 OK(*(BYTE*)0x43d63b==0xe9&&U(0x43f055)!=0x43e7a0-0x43f059&&U(0x663a45)!=0x73cac6-0x663a49,"desvios instalados no codigo do jogo");
 /* criacao do dispositivo como o jogo faz */
 DWORD create=0x663a44+5+U(0x663a45);IDirect3D9*d3d=((IDirect3D9*(WINAPI*)(UINT))create)(31);D3DPRESENT_PARAMETERS pp={800,600,D3DFMT_X8R8G8B8,1,0,0,D3DSWAPEFFECT_DISCARD,wnd,FALSE,TRUE,D3DFMT_D24S8,0,0,0x80000000};IDirect3DDevice9*d=0;
 int big=getenv("RECUSAR")!=0;refuse=big;HRESULT hr=IDirect3D9_CreateDevice(d3d,0,D3DDEVTYPE_HAL,wnd,0x56,&pp,&d);OK(hr==0&&d,"CreateDevice %lx",hr);if(!d)return 92;
 DEVMODEA dm={0};dm.dmSize=sizeof dm;EnumDisplaySettingsA(0,ENUM_REGISTRY_SETTINGS,&dm);int W=big?800:dm.dmPelsWidth,H=big?600:dm.dmPelsHeight;
 OK(asked.BackBufferWidth==W&&asked.BackBufferHeight==H&&U(set+0x90)==W&&U(set+0x94)==H&&U(disp+0xa4)==W&&U(disp+0xa8)==H,"resolucao %s: %ux%u",big?"recusada volta para a do jogo":"do monitor",asked.BackBufferWidth,asked.BackBufferHeight);
 OK(big||asked.PresentationInterval==1,"sincronia vertical ligada");
 if(big){printf("falhas=%d\n",fails);return fails;}
 /* camera do jogo */
 BYTE*c=disp+0xcc;U(c)=1;F(c+8)=1000;F(c+0xc)=1.2f;F(c+0x10)=1;F(c+0x34)=F(c+0x38)=1;F(disp+0xb0)=1;F(disp+0xb4)=0.75f;U(disp+0xc8)=2;
 ((void(*)(void*,void*,int,int))0x4384c0)(disp+0xac,c,W,H);
 float k=0.75f*W/H,t=tanf(0.6f);OK(fabsf(F(c+0x14)-W/(2*0+1)/ (t*k)*0.5f)<2||fabsf(F(c+0x14)-W/(t*k))<2,"camera do jogo: foco horizontal %.1f (fator %.3f)",F(c+0x14),k);
 float fv0=F(c+0xc);((void(*)(void*))(0x4384a8+5+U(0x4384a9)))(c);float half=atanf(k*t);printf("  planos: ");for(int i=0;i<12;i++)printf("%.3f ",F(c+0x4c+i*4));puts("");
 OK(F(c+0xc)==fv0,"angulo da camera preservado");OK(fabsf(fabsf(F(c+0x50))-sinf(half))<0.01f||fabsf(fabsf(F(c+0x50))-cosf(half))<0.01f,"volume de corte acompanha a tela larga");
 {DWORD tn=0x66083a+5+U(0x66083b);double v=((double(*)(double))tn)(0.6);OK(fabs(v-t*k)<1e-4,"projecao do Direct3D alargada (%.4f)",v);F(0xaebfe0)=1/v;F(0xaebff4)=-1/(v*H/W);}
 /* traducao: textos do jogo e menus pelo carregador do proprio jogo */
 {char q[256];struct{const char*s,*e;}Z[]={{"Continue","Continuar"},{"The Dagger is empty","A Adaga est\xe1 vazia"},{"Texto que o mod nao conhece","Texto que o mod nao conhece"},{"Press Jump [\\p5\\A] to grab column","Aperte Pular [Barra] para agarrar a coluna"},{"Use Move [\\d2\\] to climb ladder","Use Mover [W, A, S, D] para subir a escada"}};
 for(int i=0;i<5;i++){layout(Z[i].s,q);OK(!strcmp(q,Z[i].e),"traducao: %s",Z[i].s);}
 strcpy((char*)0x9ec528+5*32,"Press");layout("\\d5\\ Special Action [\\p5\\R] to run up wall\\nThen press Jump [\\p5\\A] to jump from wall",q);printf("  ");show(q);OK(!strncmp(q,"Aperte A\xe7\xe3o Especial [Barra] para",30),"palavras montadas pelo jogo tambem traduzidas");
 char*tf=getenv("TEXTOS");if(tf){FILE*g=fopen(tf,"rb");static char all[40000];int n=fread(all,1,sizeof all-1,g),tot=0,mx=0;fclose(g);static char big[2048];for(char*p=all;p<all+n;p+=strlen(p)+1){int k=layout(p,big);tot++;if(k>mx)mx=k;for(char*z=big;*z;z++)if(*z=='\\'){printf("  codigo solto: ");show(big);break;}}OK(tot>200&&mx<512,"%d textos passam pelo jogo, o maior com %d letras",tot,mx);}
 jmp(0x7260f0,xmalloc);jmp(0x726cc6,xfree);jmp(0x727ff4,fOpen);jmp(0x727f4f,fSeek);jmp(0x7284cf,fTell);jmp(0x727e74,fRead);jmp(0x727d3a,fClose);jmp(0x41adc0,xlog);
 void*ls=((void*(__thiscall*)(void*))0x419310)(calloc(1,64));int r=((char(__thiscall*)(void*))0x419b50)(ls)&255;OK(r==1,"arquivo de menus lido pelo jogo");
 struct{const char*a,*b,*e;}Y[]={{"P_MainMenu","NewGame","Novo jogo"},{"P_Options","Title","Op\xe7\xf5""es"},{"General","Language","English"},{"P_LoadSavedGame","SaveTime","%02u:%02u"},{"ConfirmQuit","Text","Deseja mesmo sair do||Prince of Persia The Sands of Time?"},{"Actions","Action_7","A\xe7\xe3o Especial"},{"KeysLong","IOD_2_0","Gamepad button 1"},{"MapNames","SL_006","0201_Statue"}};
 for(int i=0;i<8;i++){const char*t=menuText(ls,Y[i].a,Y[i].b);OK(!strcmp(t,Y[i].e),"menu %s/%s: %s",Y[i].a,Y[i].b,t);}}
 /* textos: sem controle em uso = teclas; o quadro seguinte com icones */
 char tx[256];const char*T="Press Jump [\\p5\\A] to jump";int n=layout(T,tx);printf("  ");show(tx);OK(!strcmp(tx,"Press Jump [Barra] to jump"),"sem controle: nome da tecla");
 static BYTE tbl[0x200],joy[0x100];static void*vec[2];memset(tbl,0xff,sizeof tbl);U(joy+0xb0)=0xB303044F;vec[0]=joy;DWORD M=0x80d080;*(BYTE*)(M+8)=1;U(M+0x20)=(DWORD)vec;U(M+0x24)=(DWORD)(vec+1);U(M+0x2c)=(DWORD)tbl;
 static const BYTE D[][2]={{0,0},{1,2},{2,1},{3,3},{4,5},{5,7},{6,4},{7,6},{9,8},{0x25,0x20},{0x26,0x21},{0x27,0x22},{0x28,0x23},{0x29,0x2A},{0x2A,0x2B},{0x2B,0x2C},{0x2C,0x2D}};
 for(int i=0;i<17;i++){tbl[D[i][0]*6]=0;tbl[D[i][0]*6+1]=57;tbl[D[i][0]*6+4]=2;tbl[D[i][0]*6+5]=D[i][1];}
 strcpy((char*)0x9ec528+3*32,"Mouse");
 IDirect3DDevice9_BeginScene(d);IDirect3DDevice9_EndScene(d);IDirect3DDevice9_Present(d,0,0,0,0);
 struct{const char*s,*e;}Q[]={{"Press Jump [\\p5\\A] to jump","Press Jump [\x0e] to jump"},{"[\\p5\\B][\\p5\\C][\\p5\\D]","[\x0f][\x10][\x11]"},{"[\\p5\\L][\\p5\\R][\\p5\\l][\\p5\\r]","[\x12][\x13][\x14][\x15]"},{"Use Move [\\d2\\], Camera [\\d3\\]","Use Move [\x1a], Camera [\x1b]"}};
 for(int i=0;i<4;i++){n=layout(Q[i].s,tx);printf("  ");show(tx);OK(!strcmp(tx,Q[i].e),"icones: %s",Q[i].s);}
 n=layout(Q[0].s,tx);int bad=0;for(int i=0;i<n;i++)if(gl[i*16]=='['||gl[i*16]==']')bad++;BYTE*e=0;for(int i=0;i<n;i++)if(gl[i*16]==0x0e)e=gl+i*16;
 OK(!bad&&e,"colchetes em volta do icone somem");OK(e&&S(e+8)>S(e+10),"icone medido: %dx%d (letra %dx%d)",S(e+8),S(e+10),S(gl+8),S(gl+10));
 OK(S(e+16+4)>=S(e+4)+S(e+8)&&S(e+4)>0,"texto seguinte comeca depois do icone (%d, %d)",S(e+4),S(e+20));
 n=layout("Jump \\p5\\A",tx);
 /* quadro com cena serrilhada, texto simulado e todos os icones */
 IDirect3DSurface9*rt=0,*rt2=0;IDirect3DDevice9_GetRenderTarget(d,0,&rt);
 IDirect3DDevice9_SetSamplerState(d,2,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
 struct{float x,y,z,w;DWORD c;}v[3];
 double t0=0;LARGE_INTEGER fq,a,z;QueryPerformanceFrequency(&fq);double mx=0,mn=1,pr=0;int frames=240,ic=0;
 for(int q=0;q<frames+1;q++){IDirect3DDevice9_Clear(d,0,0,D3DCLEAR_TARGET,q&1?0xff304458:0xff304458,1,0);IDirect3DDevice9_BeginScene(d);
  IDirect3DDevice9_SetPixelShader(d,0);IDirect3DDevice9_SetVertexShader(d,0);IDirect3DDevice9_SetFVF(d,D3DFVF_XYZRHW|D3DFVF_DIFFUSE);IDirect3DDevice9_SetRenderState(d,D3DRS_CULLMODE,D3DCULL_NONE);IDirect3DDevice9_SetRenderState(d,D3DRS_LIGHTING,0);IDirect3DDevice9_SetRenderState(d,D3DRS_ZENABLE,1);IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,1);IDirect3DDevice9_SetTexture(d,0,0);
  IDirect3DDevice9_SetRenderState(d,D3DRS_SRCBLEND,D3DBLEND_ONE);IDirect3DDevice9_SetRenderState(d,D3DRS_DESTBLEND,D3DBLEND_ZERO);
  for(int i=0;i<10;i++){float an=i*0.33f;v[0].x=300;v[0].y=300;v[1].x=300+700*cosf(an*0.5f);v[1].y=300+700*sinf(an*0.5f);v[2].x=v[1].x+18;v[2].y=v[1].y+14;for(int j=0;j<3;j++){v[j].z=0;v[j].w=1;}v[0].c=v[1].c=v[2].c=i&1?0xffe0c890:0xff905030;IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLELIST,1,v,sizeof*v);}
  for(int i=0;i<14;i++){BYTE g[16]={(BYTE)(14+i)};int X=700+(i%7)*150,Y=H-(200+(i/7)*160),A[9]={0,X,Y,X+40,Y-50,0,(int)0xffffffff,0,0};/* y para cima, como no jogo */
   /* desfaz a ampliacao vertical para o icone cair onde se pede */
   float cy=F(c+0x20),yk=F(c+0x18)*(H/2.0f)/(F(0xaebff4)*-1)/ (H/2.0f)/(H/2.0f);A[2]=(int)(cy+(Y-H/2)*yk);A[4]=(int)(cy+(Y-50-H/2)*yk);callGlyph(g,A);}
  IDirect3DDevice9_EndScene(d);hr=IDirect3DDevice9_Present(d,0,0,0,0);QueryPerformanceCounter(&a);double now=(double)a.QuadPart/fq.QuadPart;if(q>10){double dt=now-pr;if(dt>mx)mx=dt;if(dt<mn)mn=dt;}else t0=now;pr=now;
  if(q==2){DWORD x1=0,x2=0,x3=0,x4=0;IDirect3DDevice9_GetSamplerState(d,2,D3DSAMP_MINFILTER,&x3);IDirect3DDevice9_GetSamplerState(d,2,D3DSAMP_MAXANISOTROPY,&x4);IDirect3DDevice9_GetRenderTarget(d,0,&rt2);
   OK(rt==rt2,"alvo de desenho devolvido ao jogo");if(x3)OK(x3==3&&x4==16,"filtro anisotropico %lux",x4);IDirect3DSurface9_Release(rt2);}
  if(q==5){IDirect3DSurface9_Release(rt);D3DPRESENT_PARAMETERS r=pp;r.Windowed=TRUE;r.BackBufferWidth=W;r.BackBufferHeight=H;r.PresentationInterval=0x80000000;hr=IDirect3DDevice9_Reset(d,&r);OK(hr==0,"Reset com os recursos do mod liberados (%lx)",hr);}}
 if(getenv("LEGENDAS")){int k,a,b;Sleep(1100);
  #define FRAME() (IDirect3DDevice9_Clear(d,0,0,D3DCLEAR_TARGET,0xff304458,1,0),IDirect3DDevice9_Present(d,0,0,0,0))
  FRAME();a=subPixels(&k);OK(k>0&&a==0,"sem fala: nenhuma legenda (%d pixels)",a);
  for(int i=0;i<256;i++)U(0xb15d80+i*32)=1;voice(3,res1,1);FRAME();for(int i=0;i<12;i++)FRAME();voice(7,res2,1);for(int i=0;i<60;i++)FRAME();b=subPixels(&k);OK(b>2000,"duas falas juntas: legenda na tela (%d pixels)",b);
  voice(3,res1,0);voice(7,res2,0);for(int i=0;i<150;i++)FRAME();a=subPixels(&k);OK(a==0,"fala interrompida: legenda some (%d pixels)",a);
  voice(3,res1,1);FRAME();U(0xb15d80+3*32+28)=1;for(int i=0;i<200;i++)FRAME();a=subPixels(&k);OK(a>500,"jogo em pausa: legenda espera (%d pixels)",a);U(0xb15d80+3*32+28)=0;for(int i=0;i<300;i++)FRAME();a=subPixels(&k);OK(a==0,"fim da fala: legenda some (%d pixels)",a);
  U(bink+0x14)=2997;U(bink+0x18)=100;U(bink+0xc)=1+45;U(0xaf44c8)=(DWORD)bink;U(0xaf44d8)=1;strcpy((char*)0xaf44f0,"cine_010.int");for(int i=0;i<66;i++)FRAME();a=subPixels(&k);OK(a>500,"filme: legenda pelo quadro do filme (%d pixels)",a);
  U(bink+0xc)=1+1483;for(int i=0;i<66;i++)FRAME();a=subPixels(&k);OK(a==0,"filme: legenda acaba na hora (%d pixels)",a);}
 double fps=(frames-10)/(pr-t0);OK(emitted==14*(frames+1),"letras do jogo continuam sendo emitidas");if(getenv("RITMO")){OK(fabs(fps-60)<0.05,"ritmo: %.3f fps",fps);OK(mx<0.0190&&mn>0.0150,"quadro mais curto %.2f ms, mais longo %.2f ms",mn*1000,mx*1000);}
 printf("falhas=%d\n",fails);fflush(stdout);return fails;}
int main(int c,char**v){
 if(c>1){setvbuf(stdout,0,_IONBF,0);int r=child();fflush(stdout);TerminateProcess(GetCurrentProcess(),r);}
 char p[MAX_PATH],cmd[MAX_PATH+8];GetModuleFileNameA(0,p,MAX_PATH);sprintf(cmd,"\"%s\" x",p);STARTUPINFOA si={sizeof si};PROCESS_INFORMATION pi;
 int ok=0;for(int t=0;t<40&&!ok;t++){if(!CreateProcessA(p,cmd,0,0,TRUE,CREATE_SUSPENDED,0,0,&si,&pi))return 80;
  ok=VirtualAllocEx(pi.hProcess,(void*)0x400000,0x739000,MEM_RESERVE,PAGE_EXECUTE_READWRITE)!=0;if(!ok)TerminateProcess(pi.hProcess,1);}
 if(!ok){puts("reserva falhou");return 81;}
 ResumeThread(pi.hThread);DWORD r=99;if(WaitForSingleObject(pi.hProcess,40000)){puts("TIMEOUT");TerminateProcess(pi.hProcess,1);}GetExitCodeProcess(pi.hProcess,&r);printf("codigo %lx\n",r);return r;}
