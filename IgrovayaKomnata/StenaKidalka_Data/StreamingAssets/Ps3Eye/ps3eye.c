// ps3eye.dll — чтение камеры PS3 Eye через WinUSB. Запускается отдельным процессом: rundll32 ps3eye.dll,Run <память> <pid игры>
// Производная от PS3EYEDriver (https://github.com/inspirit/PS3EYEDriver, MIT) и драйвера ov534 ядра Linux (GPL v2).
// Весь этот файл распространяется по GPL v2, см. LICENSE.txt.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winusb.h>
#include <stdlib.h>
#include "ps3shm.h"
#include "ps3core.h"
#define OV534_REG_ADDRESS 0xf1
#define LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))
static const unsigned char ov534_reg_initdata[][2] = {
	{ 0xe7, 0x3a },

	{ OV534_REG_ADDRESS, 0x42 }, /* select OV772x sensor */

	{ 0x92, 0x01 },
	{ 0x93, 0x18 },
	{ 0x94, 0x10 },
	{ 0x95, 0x10 },
	{ 0xE2, 0x00 },
	{ 0xE7, 0x3E },
	
	{ 0x96, 0x00 },
	{ 0x97, 0x20 },
	{ 0x97, 0x20 },
	{ 0x97, 0x20 },
	{ 0x97, 0x0A },
	{ 0x97, 0x3F },
	{ 0x97, 0x4A },
	{ 0x97, 0x20 },
	{ 0x97, 0x15 },
	{ 0x97, 0x0B },

	{ 0x8E, 0x40 },
	{ 0x1F, 0x81 },
	{ 0xC0, 0x50 },
	{ 0xC1, 0x3C },
	{ 0xC2, 0x01 },
	{ 0xC3, 0x01 },
	{ 0x50, 0x89 },
	{ 0x88, 0x08 },
	{ 0x8D, 0x00 },
	{ 0x8E, 0x00 },

	{ 0x1C, 0x00 },		/* video data start (V_FMT) */

	{ 0x1D, 0x00 },		/* RAW8 mode */
	{ 0x1D, 0x02 },		/* payload size 0x0200 * 4 = 2048 bytes */
	{ 0x1D, 0x00 },		/* payload size */

	{ 0x1D, 0x01 },		/* frame size = 0x012C00 * 4 = 307200 bytes (640 * 480 @ 8bpp) */
	{ 0x1D, 0x2C },		/* frame size */
	{ 0x1D, 0x00 },		/* frame size */

	{ 0x1C, 0x0A },		/* video data start (V_CNTL0) */
	{ 0x1D, 0x08 },		/* turn on UVC header */
	{ 0x1D, 0x0E },

	{ 0x34, 0x05 },
	{ 0xE3, 0x04 },
	{ 0x89, 0x00 },
	{ 0x76, 0x00 },
	{ 0xE7, 0x2E },
	{ 0x31, 0xF9 },
	{ 0x25, 0x42 },
	{ 0x21, 0xF0 },
	{ 0xE5, 0x04 }	
};
static const unsigned char ov772x_reg_initdata[][2] = {

	{ 0x12, 0x80 },		/* reset */
	{ 0x3D, 0x00 },

	{ 0x12, 0x01 },		/* Processed Bayer RAW (8bit) */

	{ 0x11, 0x01 },
	{ 0x14, 0x40 },
	{ 0x15, 0x00 },
	{ 0x63, 0xAA },		// AWB	
	{ 0x64, 0x87 },
	{ 0x66, 0x00 },
	{ 0x67, 0x02 },
	{ 0x17, 0x26 },
	{ 0x18, 0xA0 },
	{ 0x19, 0x07 },
	{ 0x1A, 0xF0 },
	{ 0x29, 0xA0 },
	{ 0x2A, 0x00 },
	{ 0x2C, 0xF0 },
	{ 0x20, 0x10 },
	{ 0x4E, 0x0F },
	{ 0x3E, 0xF3 },
	{ 0x0D, 0x41 },
	{ 0x32, 0x00 },
	{ 0x13, 0xF0 },		// COM8  - jfrancois 0xf0	orig x0f7
	{ 0x22, 0x7F },
	{ 0x23, 0x03 },
	{ 0x24, 0x40 },
	{ 0x25, 0x30 },
	{ 0x26, 0xA1 },
	{ 0x2A, 0x00 },
	{ 0x2B, 0x00 },
	{ 0x13, 0xF7 },
	{ 0x0C, 0xC0 },

	{ 0x11, 0x00 },
	{ 0x0D, 0x41 },

 	{ 0x8E, 0x00 },		// De-noise threshold - jfrancois 0x00 - orig 0x04
};
static const unsigned char bridge_start_vga[][2] = {
	{0x1c, 0x00},
	{0x1d, 0x00},
	{0x1d, 0x02},
	{0x1d, 0x00},
	{0x1d, 0x01},	/* frame size = 0x012C00 * 4 = 307200 bytes (640 * 480 @ 8bpp) */
	{0x1d, 0x2C},	/* frame size */
	{0x1d, 0x00},	/* frame size */
	{0xc0, 0x50},
	{0xc1, 0x3c},
};
static const unsigned char sensor_start_vga[][2] = {
	{0x12, 0x01},
	{0x17, 0x26},
	{0x18, 0xa0},
	{0x19, 0x07},
	{0x1a, 0xf0},
	{0x29, 0xa0},
	{0x2c, 0xf0},
	{0x65, 0x20},
};
static WINUSB_INTERFACE_HANDLE usb; static Ps3Shm* M; static Scan sc; static volatile LONG stopRead; static int fails; static u8 ep;
static void bw(int reg,u8 v){ WINUSB_SETUP_PACKET p={0x40,1,0,(USHORT)reg,1}; ULONG n=0; if(!WinUsb_ControlTransfer(usb,p,&v,1,&n,0)){fails++;M->sys=GetLastError();} }
static u8 br(int reg){ WINUSB_SETUP_PACKET p={0xC0,1,0,(USHORT)reg,1}; ULONG n=0; u8 v=0; if(!WinUsb_ControlTransfer(usb,p,&v,1,&n,0)){fails++;M->sys=GetLastError();} return v; }
static int st(void){ for(int i=0;i<5;i++){ u8 d=br(0xf6); if(d==0)return 1; if(d==4)return 0; } return 0; }
static void sw(u8 reg,u8 v){ bw(0xf2,reg);bw(0xf3,v);bw(0xf5,0x37);st(); }
static u8 sr(u8 reg){ bw(0xf2,reg);bw(0xf5,0x33);st();bw(0xf5,0xf9);st();return br(0xf4); }
static void led(int on){ bw(0x21,br(0x21)|0x80); u8 d=br(0x23); bw(0x23,on?d|0x80:d&0x7f); if(!on)bw(0x21,br(0x21)&0x7f); }
static int was[PS3_NCTL];
static void controls(int all){
  int c[PS3_NCTL]; for(int i=0;i<PS3_NCTL;i++)c[i]=M->ctl[i];
  int a=all||c[PS3_AUTO]!=was[PS3_AUTO];
  if(a){ if(c[PS3_AUTO]){sw(0x13,0xf7);sw(0x64,sr(0x64)|3);} else {sw(0x13,0xf0);sw(0x64,sr(0x64)&0xFC);} }
  if(!c[PS3_AUTO]){
    if(a||c[PS3_GAIN]!=was[PS3_GAIN]){ static const u8 hi[4]={0,0x30,0x70,0xF0}; int g=c[PS3_GAIN]&63; sw(0x00,(g&15)|hi[g>>4]); }
    if(a||c[PS3_EXPO]!=was[PS3_EXPO]){ int e=c[PS3_EXPO]&255; sw(0x08,e>>7);sw(0x10,(u8)(e<<1)); }
  }
  if(all||c[PS3_BRIGHT]!=was[PS3_BRIGHT])sw(0x9B,c[PS3_BRIGHT]);
  if(all||c[PS3_CONTR]!=was[PS3_CONTR])sw(0x9C,c[PS3_CONTR]);
  if(all||c[PS3_HUE]!=was[PS3_HUE])sw(0x01,c[PS3_HUE]);
  if(all||c[PS3_SHARP]!=was[PS3_SHARP]){sw(0x91,c[PS3_SHARP]);sw(0x8E,c[PS3_SHARP]);}
  memcpy(was,c,sizeof c);
}
static DWORD fT; static int fN;
static void onframe(void* u,const u8* raw){
  int i=(M->idx+1)%3; demosaic(raw,M->frame[i]); MemoryBarrier(); M->idx=i; M->seq++; M->state=1;
  DWORD t=GetTickCount(); fN++; if(t-fT>=1000){M->fps10=fN*10000/(int)(t-fT);fN=0;fT=t;}
}
#define NT 16
#define TS 65536
static DWORD WINAPI reader(void* p){
  static OVERLAPPED ov[NT]; u8* b=VirtualAlloc(0,NT*TS,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE); SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_TIME_CRITICAL);
  for(int i=0;i<NT;i++){ ov[i].hEvent=CreateEventW(0,1,0,0); if(!WinUsb_ReadPipe(usb,ep,b+i*TS,TS,0,&ov[i])&&GetLastError()!=ERROR_IO_PENDING){M->sys=GetLastError();M->state=-3;return 1;} }
  fT=GetTickCount(); int idle=0;
  for(int i=0;!stopRead;i=(i+1)%NT){
    while(WaitForSingleObject(ov[i].hEvent,200)==WAIT_TIMEOUT){ if(stopRead)return 0; if(++idle>25){M->state=-4;return 1;} }
    idle=0; ULONG n=0; if(!WinUsb_GetOverlappedResult(usb,&ov[i],&n,FALSE)){ if(!stopRead){M->sys=GetLastError();M->state=-5;} return 1; }
    scan(&sc,b+i*TS,n); ResetEvent(ov[i].hEvent);
    if(!WinUsb_ReadPipe(usb,ep,b+i*TS,TS,0,&ov[i])&&GetLastError()!=ERROR_IO_PENDING){ if(!stopRead){M->sys=GetLastError();M->state=-5;} return 1; }
  }
  return 0;
}
static int work(HANDLE game){
  HANDLE f=INVALID_HANDLE_VALUE; // прежний процесс мог ещё не отпустить камеру — пробуем несколько секунд
  for(int i=0;i<40&&!M->quit;i++){ f=CreateFileW(M->path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,0); if(f!=INVALID_HANDLE_VALUE)break; M->sys=GetLastError(); Sleep(100); }
  if(f==INVALID_HANDLE_VALUE)return -1;
  if(!WinUsb_Initialize(f,&usb)){M->sys=GetLastError();CloseHandle(f);return -1;}
  USB_INTERFACE_DESCRIPTOR d; ep=0; if(WinUsb_QueryInterfaceSettings(usb,0,&d))for(int i=0;i<d.bNumEndpoints;i++){ WINUSB_PIPE_INFORMATION q; if(WinUsb_QueryPipe(usb,0,i,&q)&&q.PipeType==UsbdPipeTypeBulk&&(q.PipeId&0x80)){ep=q.PipeId;break;} }
  int rc=0; if(!ep)rc=-2;
  else {
    ULONG to=500; WinUsb_SetPipePolicy(usb,0,PIPE_TRANSFER_TIMEOUT,sizeof to,&to); to=0; WinUsb_SetPipePolicy(usb,ep,PIPE_TRANSFER_TIMEOUT,sizeof to,&to); UCHAR y=1; WinUsb_SetPipePolicy(usb,ep,RAW_IO,1,&y); WinUsb_ResetPipe(usb,ep);
    bw(0xe7,0x3a);bw(0xe0,0x08);Sleep(100);bw(0xf1,0x42);sw(0x12,0x80);Sleep(10);sr(0x0a);sr(0x0a);sr(0x0b);sr(0x0b);
    if(fails>8)rc=-2;
    else {
      for(int i=0;i<LEN(ov534_reg_initdata);i++)bw(ov534_reg_initdata[i][0],ov534_reg_initdata[i][1]); led(1);
      for(int i=0;i<LEN(ov772x_reg_initdata);i++)sw(ov772x_reg_initdata[i][0],ov772x_reg_initdata[i][1]); bw(0xe0,0x09);led(0);
      for(int i=0;i<LEN(bridge_start_vga);i++)bw(bridge_start_vga[i][0],bridge_start_vga[i][1]);
      for(int i=0;i<LEN(sensor_start_vga);i++)sw(sensor_start_vga[i][0],sensor_start_vga[i][1]);
      sw(0x11,0x00);sw(0x0d,0x41);bw(0xe5,0x04); // 60 кадров/с
      sw(0x63,0xAA); int cs=M->ctlSeq; controls(1); sw(0x43,128);sw(0x42,128);sw(0x44,128); sw(0x0c,sr(0x0c)|0xc0);
      led(1);bw(0xe0,0x00); sc.done=onframe; HANDLE t=CreateThread(0,0,reader,0,0,0);
      while(!M->quit&&M->state>=0&&WaitForSingleObject(game,8)==WAIT_TIMEOUT)if(M->ctlSeq!=cs){cs=M->ctlSeq;controls(0);}
      rc=M->state<0?M->state:0; InterlockedExchange(&stopRead,1); bw(0xe0,0x09);led(0); WinUsb_AbortPipe(usb,ep); WaitForSingleObject(t,1500);
    }
  }
  WinUsb_Free(usb);CloseHandle(f);return rc;
}
__declspec(dllexport) void CALLBACK RunW(HWND w,HINSTANCE h,LPWSTR cmd,int show){
  wchar_t n[128]={0}; int i=0; while(cmd&&*cmd==L' ')cmd++; while(cmd&&*cmd&&*cmd!=L' '&&i<127)n[i++]=*cmd++; DWORD pid=0; while(cmd&&*cmd){ if(*cmd>=L'0'&&*cmd<=L'9')pid=pid*10+(*cmd-L'0'); cmd++; }
  HANDLE m=OpenFileMappingW(FILE_MAP_ALL_ACCESS,0,n); if(!m)ExitProcess(2); M=MapViewOfFile(m,FILE_MAP_ALL_ACCESS,0,0,sizeof(Ps3Shm)); if(!M||M->magic!=PS3_MAGIC)ExitProcess(3);
  HANDLE g=OpenProcess(SYNCHRONIZE,0,pid); if(!g)ExitProcess(4); SetPriorityClass(GetCurrentProcess(),HIGH_PRIORITY_CLASS);
  int rc=work(g); if(rc<0)M->state=rc; ExitProcess(rc<0?10-rc:0);
}
