// PY32F071 (Cortex-M0+) + RT-752 board emulator, for testing firmware images.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <time.h>
#include <math.h>
typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8; typedef int32_t s32; typedef uint64_t u64; typedef int64_t s64;
static u8 fl[0x20000], ram[0x4000], sf[4<<20];
static u32 R[16]; static bool N,Z,C,V; static u8 itst; static int ipsr; static bool primask;
static u64 cyc; static double MHZ=24; static u32 nvic,vt; static int faults; static long ninst; static u32 minsp=0x20004000; static u32 curpc; static bool pendstk;
static double T(void){return cyc/(MHZ*1000);}
static void fault(const char*m,u32 a){ if(faults++<25) printf("FAULT %s addr=%08x pc=%08x lr=%08x t=%.1fms\n",m,a,curpc,R[14],T()); }
static bool wfi(void){return 0;}
static void step(void);void reset(void);
/* ---- registers: plain storage per 1K block, with a few special cases ---- */
static u32 regs[0x30000/4]; // 0x40000000..0x4002ffff
#define RG(a) regs[((a)-0x40000000)/4]
typedef struct{u32 mode,odt,pupd,af[2];}Port; static Port P[6];
#include "board.inc"
typedef struct{u32 b;int irq;bool on;u64 n;}Tim; static Tim tm[]={{0x40000000,15},{0x40000400,16},{0x40001000,17},{0x40001400,18},{0x40002000,19},{0x40014400,21},{0x40014800,22}};
#define NT 7
static u64 tper(u32 b){return (u64)((RG(b+0x28)&0xffff)+1)*((RG(b+0x2c)&0xffff)+1);}
static u32 stkc,stkl; static u64 stk0; static bool stkf;
static int adcgo;
static u32 pr(u32 a){
  if(a>=0x50000000&&a<0x50001800){int p=(a>>10)&7;u32 o=a&0x3ff;switch(o){case 0:return P[p].mode;case 0xc:return P[p].pupd;case 0x10:return gpioin(p);case 0x14:return P[p].odt;case 0x20:return P[p].af[0];case 0x24:return P[p].af[1];}return 0;}
  if(a>=0x40000000&&a<0x40030000){u32 v=RG(a);
    switch(a){
    case 0x40021000:return v|(v>>8&1)<<10|(v>>16&1)<<17|(v>>24&1)<<25;
    case 0x40021008:return (v&~0x38)|(v&7)<<3;
    case 0x40021060:return v|(v&1)<<1; case 0x40021054:return v|2;
    case 0x40013008:return spisr(); case 0x4001300c:return spird();
    case 0x40013800:return 0xC0|(urx()?0x20:0); case 0x40013804:return urd();
    case 0x40004400:return 0xC0; 
    case 0x40012400:return v|(adcgo?2:0); case 0x40012450:return adcgo?adcv(RG(0x40012438)&31):0;
    case 0x40012408:return v&~0xc; case 0x40022010:return 0; case 0x4000300c:return 0;}
    for(int i=0;i<NT;i++)if(a==tm[i].b+0x24)return (cyc/((RG(tm[i].b+0x28)&0xffff)+1))%((RG(tm[i].b+0x2c)&0xffff)+1);
    return v;}
  if(a>=0x1fff0000&&a<0x1fff4000)return a==0x1fff3208?0x4a0u|0x8000:0x12345678;
  if(a==0xE000E010){u32 v=stkc|(stkf?0x10000:0);stkf=0;return v;} if(a==0xE000E014)return stkl;
  if(a==0xE000E018)return stkc&1?stkl-(cyc-stk0)%(stkl+1):0;
  if(a>=0xE0000000)return a==0xE000E100?nvic:0;
  fault("read",a);return 0;}
static u32 fkey,fctl=0x80000000; static long fprog,ferase;
static void pw(u32 a,u32 v){
  if(a>=0x50000000&&a<0x50001800){int p=(a>>10)&7;u32 o=a&0x3ff;u32 n=P[p].odt;
    switch(o){case 0:P[p].mode=v;pinmode(p);return;case 0xc:P[p].pupd=v;return;case 0x14:n=v&0xffff;break;case 0x18:n=(n&~(v>>16))|(v&0xffff);break;case 0x28:n&=~v;break;case 0x20:P[p].af[0]=v;return;case 0x24:P[p].af[1]=v;return;default:return;}
    gpio(p,n);return;}
  if(a>=0x40000000&&a<0x40030000){u32 old=RG(a);RG(a)=v;
    if(a==0x4001300c){spitx(v);return;} if(a==0x40013804){utx(v);return;}
    if(a==0x40003000&&v==0xaaaa)wdog=cyc;if(a==0x40003000&&v==0xcccc){wdon=1;wdog=cyc;}
    if(a==0x40022008){if(v==0x45670123)fkey=1;else if(v==0xCDEF89AB&&fkey==1){fctl=0;RG(0x40022014)=0;fkey=0;}else fkey=0;}
    if(a==0x40022014){if(v&0x80000000u)fctl=0x80000000u;else if(fctl>>31)fault("flash ctl locked",v);else fctl=v;}
    if(a==0x40012408&&(v&0x5E0000)==0x5E0000)adcgo=1;	// only starts when software is chosen as the trigger
    if(a==0x40012408&&(v>>22&1||v>>20&1))RG(a)=v;
    for(int i=0;i<NT;i++){Tim*t=&tm[i];if(a==t->b){if((v&1)&&!t->on)t->n=cyc+tper(t->b);t->on=v&1;}if((a==t->b+0x2c||a==t->b+0x28)&&t->on)t->n=cyc+tper(t->b);}
    (void)old;regw(a,v);return;}
  if(a==0xE000E010){if((v&1)&&!(stkc&1))stk0=cyc;stkc=v&7;return;} if(a==0xE000E014){stkl=v&0xffffff;return;} if(a==0xE000E018){stk0=cyc;stkf=0;return;}
  if(a==0xE000ED08){vt=v;return;} if(a==0xE000E100){nvic|=v;return;} if(a==0xE000E180){nvic&=~v;return;}
  if(a==0xE000ED0C&&(v&4)){printf("REBOOT pc=%08x t=%.1f\n",curpc,T());reset();return;}
  if(a>=0xE0000000)return; fault("write",a);}
static inline u32 rd(u32 a,int n){u8*p;if(a&(n-1))fault("unaligned read",a);
  if(a-0x20000000<0x4000)p=ram+(a-0x20000000);else if(a-0x08000000<0x20000)p=fl+(a-0x08000000);else if(a<0x20000)p=fl+a;
  else{u32 v=pr(a&~3);v>>=8*(a&3);return n==1?v&0xff:n==2?v&0xffff:v;}
  return n==1?p[0]:n==2?p[0]|p[1]<<8:(u32)p[0]|p[1]<<8|p[2]<<16|(u32)p[3]<<24;}
static u32 watch[8];static int nwatch;
static inline void wr(u32 a,u32 v,int n){if(a&(n-1))fault("unaligned write",a);
  for(int i=0;i<nwatch;i++)if(a<=watch[i]&&a+n>watch[i])printf("WATCH %08x=%x pc=%08x lr=%08x t=%.1f\n",a,v,curpc,R[14],T());
  if(a-0x20000000<0x4000){u8*p=ram+(a-0x20000000);p[0]=v;if(n>1)p[1]=v>>8;if(n>2){p[2]=v>>16;p[3]=v>>24;}return;}
  if(a-0x08000000<0x20000){u32 o=a-0x08000000;if(fctl&2){if(o<0x1400)fault("ERASE OF LOADER",a);else{memset(fl+(o&~0xffu),0xff,256);ferase++;}}
    else if(fctl&1){if(n!=4||o<0x1400)fault("bad flash program",a);else{for(int i=0;i<4;i++){if(fl[o+i]!=0xff)fault("program over data",a);fl[o+i]&=v>>(8*i);}fprog+=4;}}else fault("write to flash",a);return;}
  if(a<0x20000){fault("write to null",a);return;}
  if(n<4){u32 o=(a&0xfff)==0x804||(a&0xfff)==0x00c?0:pr(a&~3);u32 m=(n==1?0xffu:0xffffu)<<(8*(a&3));v=(o&~m)|((v<<(8*(a&3)))&m);}pw(a&~3,v);}
#include "cpu.inc"
static void t32(u32 h,u32 l){
  if((h>>11)==0x1e&&(l&0xD000)==0xD000){u32 S=h>>10&1,j1=l>>13&1,j2=l>>11&1,i1=!(j1^S),i2=!(j2^S);u32 o=(S?0xff000000:0)|i1<<23|i2<<22|(h&0x3ff)<<12|(l&0x7ff)<<1;R[14]=R[15]|1;R[15]+=o;return;}
  if((h&0xfff0)==0xF3B0)return; if(h==0xF3EF){R[l>>8&15]=(l&255)==16?primask:(l&255)==5?ipsr:(l&255)==8?R[13]:0;return;}
  if((h&0xffe0)==0xF380){if((l&255)==16)primask=R[h&15]&1;else if((l&255)==8)R[13]=R[h&15]&~3u;return;} undef(h<<16|l);}
void reset(void){memset(ram,0xA5,sizeof ram);memset(regs,0,sizeof regs);for(int i=0;i<6;i++)P[i]=(Port){0xffffffff,0,0,{0,0}};nvic=0;vt=0x08000000;fctl=0x80000000u;primask=0;ipsr=0;stkc=0;pendstk=0;wdon=0;for(int i=0;i<NT;i++)tm[i].on=0;
  RG(0x40021000)=0x100;RG(0x40021004)=0;R[13]=rd(vt,4);R[15]=rd(vt+4,4)&~1u;boardreset();}
static u32 bps[16];static int nbp;static u32 pend;
static void irqs(void){
  if(stkc&1&&cyc-stk0>stkl){stk0+=stkl+1;stkf=1;if(stkc&2)pendstk=1;}
  for(int i=0;i<NT;i++)if(tm[i].on&&cyc>=tm[i].n){tm[i].n+=tper(tm[i].b);if(tm[i].n<=cyc)tm[i].n=cyc+tper(tm[i].b);RG(tm[i].b+0x10)|=1;}
  pend=0;for(int i=0;i<NT;i++)if((RG(tm[i].b+0x10)&1)&&(RG(tm[i].b+0xc)&1))pend|=1u<<tm[i].irq;
  if((RG(0x4001380c)&0x20)&&urx())pend|=1u<<27; if(extip())pend|=1u<<7;
  if(!ipsr&&!primask){if(pendstk){pendstk=0;enter(15);}else{u32 q=pend&nvic;if(q)enter(16+__builtin_ctz(q));}}}
static u64 prof[0x20000/2]; static bool profon;
static void step(void){
  if(!(ninst&7))irqs();
  if(wdon&&cyc-wdog>(u64)(MHZ*1000)*wdms){printf("WATCHDOG reset pc=%08x t=%.1f\n",R[15],T());reset();}
  u32 pc=R[15];curpc=pc;
  if(pc-0x08000000>=0x20000){printf("PC out of image %08x lr=%08x\n",pc,R[14]);faults++;exit(4);}
  for(int i=0;i<nbp;i++)if(pc==bps[i])printf("BP %05x r0=%x r1=%x r2=%x r3=%x r4=%x r5=%x lr=%05x t=%.1f\n",pc&0xfffff,R[0],R[1],R[2],R[3],R[4],R[5],R[14]&0xfffff,T());
  u32 h=fl[pc-0x08000000]|fl[pc-0x08000000+1]<<8; if(profon)prof[(pc-0x08000000)/2]++;
  cyc++;ninst++; if((h>>12)>=5&&(h>>12)<=9)cyc++;
  if((h>>11)>=0x1d){u32 l=fl[pc-0x08000000+2]|fl[pc-0x08000000+3]<<8;R[15]=pc+4;cyc+=2;t32(h,l);}else{R[15]=pc+2;t16(h);if(R[15]!=pc+2)cyc++;}
  if(R[13]<minsp)minsp=R[13];}
static void run(double ms){u64 e=cyc+(u64)(ms*MHZ*1000);while(cyc<e)step();}
#include "script.inc"
