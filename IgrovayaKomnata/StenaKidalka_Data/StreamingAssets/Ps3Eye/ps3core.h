// Разбор потока PS3 Eye и сборка цветного кадра. Без Windows — проверяется и на Linux.
// Производная от PS3EYEDriver (https://github.com/inspirit/PS3EYEDriver, MIT) и драйвера ov534 ядра Linux (GPL v2).
// Весь этот файл распространяется по GPL v2, см. LICENSE.txt.
#pragma once
#include <string.h>
typedef unsigned char u8;
#define FW 640
#define FH 480
#define FSIZE (FW*FH)
enum { P_DISCARD, P_FIRST, P_INTER, P_LAST };
typedef struct { u8 raw[FSIZE]; unsigned len; int last; unsigned pts; int fid; void (*done)(void*,const u8*); void* user; } Scan;
static void f_add(Scan* s,int t,const u8* d,int n){
  if(t==P_FIRST)s->len=0;
  else if(s->last==P_DISCARD){ if(t==P_LAST){s->last=t;s->len=0;} return; }
  else if(s->last==P_LAST)return;
  if(n>0){ if(s->len+n>FSIZE){t=P_DISCARD;s->len=0;} else {memcpy(s->raw+s->len,d,n);s->len+=n;} }
  s->last=t; if(t==P_LAST){s->len=0;s->done(s->user,s->raw);}
}
static void scan(Scan* s,const u8* d,int left){
  while(left>0){
    int n=left<2048?left:2048,ok=0;
    if(n>=12&&d[0]==12&&!(d[1]&0x40)&&(d[1]&4)){
      unsigned pts=(unsigned)d[5]<<24|d[4]<<16|d[3]<<8|d[2]; int fid=d[1]&1; ok=1;
      if(pts!=s->pts||fid!=s->fid){ if(s->last==P_INTER)f_add(s,P_DISCARD,0,0); s->pts=pts;s->fid=fid;f_add(s,P_FIRST,d+12,n-12); }
      else if(d[1]&2){ s->pts=0; if(s->len+n-12!=FSIZE)ok=0; else f_add(s,P_LAST,d+12,n-12); }
      else f_add(s,P_INTER,d+12,n-12);
    }
    if(!ok)f_add(s,P_DISCARD,0,0);
    left-=n;d+=n;
  }
}
// Байер GRBG → RGBA, строки снизу вверх (как текстуры Unity)
static void demosaic(const u8* r,u8* out){
  for(int y=0;y<FH;y++){
    const u8 *c=r+y*FW,*u=y?c-FW:c+FW,*d=y<FH-1?c+FW:c-FW; u8* o=out+(FH-1-y)*FW*4;
    for(int x=0;x<FW;x++,o+=4){
      int l=x?x-1:1,q=x<FW-1?x+1:FW-2,R,G,B;
      if(!(y&1)){ if(!(x&1)){G=c[x];R=(c[l]+c[q]+1)>>1;B=(u[x]+d[x]+1)>>1;} else {R=c[x];G=(c[l]+c[q]+u[x]+d[x]+2)>>2;B=(u[l]+u[q]+d[l]+d[q]+2)>>2;} }
      else { if(!(x&1)){B=c[x];G=(c[l]+c[q]+u[x]+d[x]+2)>>2;R=(u[l]+u[q]+d[l]+d[q]+2)>>2;} else {G=c[x];B=(c[l]+c[q]+1)>>1;R=(u[x]+d[x]+1)>>1;} }
      o[0]=R;o[1]=G;o[2]=B;o[3]=255;
    }
  }
}
