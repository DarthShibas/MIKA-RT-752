/* ---- cpu ---- */
static inline void nz(u32 v){N=v>>31;Z=!v;}
static inline u32 addc(u32 a,u32 b,int c,bool s){u64 r=(u64)a+b+c;u32 v=r;if(s){nz(v);C=r>>32;V=(~(a^b)&(a^v))>>31;}return v;}
static bool sc;
static u32 shift(u32 v,int t,int n,bool reg){ sc=C; if(t==3&&!reg&&n==0){sc=v&1;return (C?0x80000000u:0)|v>>1;}
  if(!reg&&n==0&&t)n=32; if(!n)return v;
  switch(t){case 0:if(n>32){sc=0;return 0;}if(n==32){sc=v&1;return 0;}sc=v>>(32-n)&1;return v<<n;
  case 1:if(n>32){sc=0;return 0;}if(n==32){sc=v>>31;return 0;}sc=v>>(n-1)&1;return v>>n;
  case 2:if(n>=32){sc=v>>31;return (s32)v>>31;}sc=v>>(n-1)&1;return (s32)v>>n;
  default:n&=31;if(!n){sc=v>>31;return v;}sc=v>>(n-1)&1;return v>>n|v<<(32-n);}}
static bool cond(int c){bool r;switch(c>>1){case 0:r=Z;break;case 1:r=C;break;case 2:r=N;break;case 3:r=V;break;case 4:r=C&&!Z;break;case 5:r=N==V;break;case 6:r=!Z&&N==V;break;default:return 1;}return c&1?!r:r;}
static void undef(u32 op){printf("UNDEF %08x pc=%08x lr=%08x\n",op,curpc,R[14]);faults++;exit(3);}
static void excret(u32 v){u32 sp=R[13];(void)v;R[0]=rd(sp,4);R[1]=rd(sp+4,4);R[2]=rd(sp+8,4);R[3]=rd(sp+12,4);R[12]=rd(sp+16,4);R[14]=rd(sp+20,4);u32 pc=rd(sp+24,4),x=rd(sp+28,4);R[13]=sp+32+((x>>9&1)?4:0);N=x>>31;Z=x>>30&1;C=x>>29&1;V=x>>28&1;itst=(x>>25&3)|((x>>10&0x3f)<<2);R[15]=pc;ipsr=x&0x1ff;}
static void bx(u32 v){if((v&0xfffffff0)==0xfffffff0){excret(v);return;}if(!(v&1))fault("bx to ARM",v);R[15]=v&~1u;}
static void enter(int e){u32 x=(u32)N<<31|(u32)Z<<30|(u32)C<<29|(u32)V<<28|(itst&3)<<25|(itst>>2)<<10|ipsr;if(R[13]&4){x|=1<<9;R[13]-=4;}
  R[13]-=32;u32 s=R[13];wr(s,R[0],4);wr(s+4,R[1],4);wr(s+8,R[2],4);wr(s+12,R[3],4);wr(s+16,R[12],4);wr(s+20,R[14],4);wr(s+24,R[15],4);wr(s+28,x,4);R[14]=0xfffffff9;ipsr=e;itst=0;R[15]=rd(vt+e*4,4)&~1u;}
static void t16(u32 h){bool S=!itst; int a=h&7,b=h>>3&7,c=h>>6&7;
  /* note: itst has already been advanced; S computed by caller through global */
  S=1;
  switch(h>>12){
  case 0:case 1:{int o=h>>11&3;if(o==3){u32 y=h>>10&1?(u32)c:R[c];R[a]=h>>9&1?addc(R[b],~y,1,S):addc(R[b],y,0,S);}else{u32 v=shift(R[b],o,h>>6&31,0);R[a]=v;if(S){nz(v);C=sc;}}return;}
  case 2:case 3:{int d=h>>8&7;u32 i=h&0xff;switch(h>>11&3){case 0:R[d]=i;if(S)nz(i);break;case 1:addc(R[d],~i,1,1);break;case 2:R[d]=addc(R[d],i,0,S);break;default:R[d]=addc(R[d],~i,1,S);}return;}
  case 4: if(h>>11&1){R[h>>8&7]=rd((R[15]+2&~3u)+(h&0xff)*4,4);return;}
    if(h>>10&1){int d=(h&7)|(h>>4&8),m=h>>3&15;u32 mv=m==15?R[15]+2:R[m];switch(h>>8&3){case 0:if(d==15){R[15]=(R[15]+2+mv)&~1u;}else R[d]+=mv;break;case 1:addc(R[d],~mv,1,1);break;case 2:if(d==15)R[15]=mv&~1u;else R[d]=mv;break;default:{u32 t=mv;if(h&0x80)R[14]=R[15]|1;bx(t);}}return;}
    {u32 x=R[a],y=R[b],v=0;bool w=1;switch(h>>6&15){case 0:v=x&y;break;case 1:v=x^y;break;case 2:v=shift(x,0,y&255,1);if(S)C=sc;break;case 3:v=shift(x,1,y&255,1);if(S)C=sc;break;case 4:v=shift(x,2,y&255,1);if(S)C=sc;break;
     case 5:R[a]=addc(x,y,C,S);return;case 6:R[a]=addc(x,~y,C,S);return;case 7:v=shift(x,3,y&255,1);if(S)C=sc;break;case 8:nz(x&y);return;case 9:R[a]=addc(0,~y,1,S);return;case 10:addc(x,~y,1,1);return;case 11:addc(x,y,0,1);return;case 12:v=x|y;break;case 13:v=x*y;break;case 14:v=x&~y;break;default:v=~y;}if(w)R[a]=v;if(S)nz(v);return;}
  case 5:{u32 ad=R[b]+R[c];switch(h>>9&7){case 0:wr(ad,R[a],4);break;case 1:wr(ad,R[a],2);break;case 2:wr(ad,R[a],1);break;case 3:R[a]=(s32)(int8_t)rd(ad,1);break;case 4:R[a]=rd(ad,4);break;case 5:R[a]=rd(ad,2);break;case 6:R[a]=rd(ad,1);break;default:R[a]=(s32)(int16_t)rd(ad,2);}return;}
  case 6:{u32 ad=R[b]+(h>>6&31)*4;if(h>>11&1)R[a]=rd(ad,4);else wr(ad,R[a],4);return;}
  case 7:{u32 ad=R[b]+(h>>6&31);if(h>>11&1)R[a]=rd(ad,1);else wr(ad,R[a],1);return;}
  case 8:{u32 ad=R[b]+(h>>6&31)*2;if(h>>11&1)R[a]=rd(ad,2);else wr(ad,R[a],2);return;}
  case 9:{u32 ad=R[13]+(h&0xff)*4;int d=h>>8&7;if(h>>11&1)R[d]=rd(ad,4);else wr(ad,R[d],4);return;}
  case 10:R[h>>8&7]=(h>>11&1?R[13]:(R[15]+2&~3u))+(h&0xff)*4;return;
  case 11:
    if((h&0xff00)==0xB000){u32 i=(h&0x7f)*4;R[13]=h&0x80?R[13]-i:R[13]+i;return;}
    if((h&0xf500)==0xB100)undef(h);
    if((h&0xff00)==0xB200){u32 v=R[b];switch(h>>6&3){case 0:v=(s32)(int16_t)v;break;case 1:v=(s32)(int8_t)v;break;case 2:v&=0xffff;break;default:v&=0xff;}R[a]=v;return;}
    if((h&0xfe00)==0xB400){int n=__builtin_popcount(h&0x1ff);u32 s=R[13]-4*n;R[13]=s;for(int i=0;i<8;i++)if(h>>i&1){wr(s,R[i],4);s+=4;}if(h>>8&1)wr(s,R[14],4);cyc+=n;return;}
    if((h&0xfe00)==0xBC00){u32 s=R[13];for(int i=0;i<8;i++)if(h>>i&1){R[i]=rd(s,4);s+=4;}if(h>>8&1){u32 v=rd(s,4);R[13]=s+4;bx(v);}else R[13]=s;return;}
    if((h&0xff00)==0xBA00){u32 v=R[b];switch(h>>6&3){case 0:v=__builtin_bswap32(v);break;case 1:v=(v>>8&0xff00ff)|(v<<8&0xff00ff00);break;case 3:v=(s32)(int16_t)__builtin_bswap16(v);break;}R[a]=v;return;}
    if((h&0xffe0)==0xB660){primask=h>>4&1;return;}
    if((h&0xff00)==0xBF00){if(h&15)undef(h);if(h==0xBF30&&!wfi())return;return;} undef(h);return;
  case 12:{int n=h>>8&7;u32 ad=R[n];if(ad&3)fault("unaligned multi",ad);bool L=h>>11&1;for(int i=0;i<8;i++)if(h>>i&1){if(L)R[i]=rd(ad,4);else wr(ad,R[i],4);ad+=4;}if(!L||!(h>>n&1))R[n]=ad;return;}
  case 13:{int cc=h>>8&15;if(cc>=14)undef(h);if(cond(cc))R[15]+=2+(s32)(int8_t)(h&0xff)*2;return;}
  case 14:{s32 o=(s32)((h&0x7ff)<<21)>>20;R[15]+=2+o;return;}
  } undef(h);}
