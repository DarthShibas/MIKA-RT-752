static int tracepins,tracespi,lcdlog,bklog; static u16 keys; static bool kPTT,kS1,kS2; static int adcval[32]; static bool wdon; static u64 wdog; static double wdms=1500;
static void boardreset(void){}
static u8 rxq[1<<16]; static int rxh,rxt; static u64 nextrx; static u8 txbuf[1<<20]; static long txn; static int ptyfd=-1; static u64 ptyact;
static bool urx(void){return rxh!=rxt&&cyc>=nextrx;} static u32 urd(void){u8 b=0;if(rxh!=rxt){b=rxq[rxh++&0xffff];rxh&=0xffff;nextrx=cyc+(u64)(MHZ*87);}return b;}
static void utx(u8 v){if(ptyfd>=0){if(write(ptyfd,&v,1)){}ptyact=cyc;}else if(txn<(1<<20))txbuf[txn++]=v;}
static u32 adcv(int ch){return adcval[ch];} static bool extip(void){return 0;} static void regw(u32 a,u32 v){if(tracepins&&(a>>10)!=(0x40013000>>10)&&(a>>10)!=(0x40012400>>10)&&a!=0x40003000&&(a>>10)!=(0x40021800>>10)&&!((a&0xff)==0x10))printf("TIM %x=%x t=%.2f\n",a-0x40000000,v,T());}
static u8 spirx; static int sfn; static u8 sfcmd,sfpg[256]; static u32 sfaddr; static int sfpn; static bool sfwel; static long sferase,sfprog,spin;
static u16 bk[128];static int bkn;static u32 bksh;static u8 bkaddr;static u16 bkout;static bool bksda;static long bkw,bkr;
static u32 sigf;static int sigr=250,sigtone,micv;
static u32 sigs[8][2];static int nsig,spikes;static u32 cpf;static u16 cpt=0x8000,cpd=0x8000,cpd2;	/* more signals, noise peaks, and what the frequency counter finds */
static u16 bkread(int r){static u32 x;x=x*1103515245+12345;u32 fq=bk[0x38]|(u32)bk[0x39]<<16;bool on=sigf&&fq==sigf;int lv=on?sigr:0;
 for(int i=0;i<nsig;i++){u32 d=fq>sigs[i][0]?fq-sigs[i][0]:sigs[i][0]-fq;if(d<900){int v=sigs[i][1]-d/12;if(v>lv)lv=v;}}on=lv>0;
 switch(r){case 0x0c:return (on?2:0)|sigtone;case 0x67:{int n=60+(x>>28);if(spikes&&(x>>8)%spikes==0)n+=60;return lv>n?lv:n;}case 0x65:return on?20:90;case 0x63:return on?5:70;case 0x64:return micv;
 case 0x0d:return !(bk[0x32]&1)?0x8000:cpf?cpf>>16:(x>>20&0x7ff);case 0x0e:return cpf?cpf+(x>>30):x>>9;case 0x68:return cpt;case 0x69:return cpd;case 0x6a:return cpd2;}return bk[r];}
static void bkedge(int sda){bkn++;if(bkn<=8){bksh=bksh<<1|sda;if(bkn==8){bkaddr=bksh;if(bkaddr&0x80){bkout=bkread(bkaddr&127);bkr++;if(bklog>1)printf("BKR %02x=%04x t=%.2f lr=%05x\n",bkaddr&127,bkout,T(),R[14]&0xfffff);}bksh=0;}}
 else if(!(bkaddr&0x80)){bksh=bksh<<1|sda;if(bkn==24){bk[bkaddr&127]=bksh;bkw++;if(bklog)printf("BKW %02x=%04x t=%.2f\n",bkaddr,bksh&0xffff,T());}}}
static u32 pinin[6]={0xffff,0xffff,0xffff,0,0,0xffff};
static u8 mat[8];static const int colpin[5]={0,1,2,3,11};
static u32 gpioin(int p){u32 v=0;if(p==0){u32 low=0;for(int c=0;c<5;c++)if((P[0].mode>>(2*colpin[c])&3)==1&&!(P[0].odt>>colpin[c]&1))low|=mat[c];pinin[0]=(pinin[0]&~0xf0)|(~(low|mat[5])&0xf)<<4;}for(int i=0;i<16;i++){int m=P[p].mode>>(2*i)&3;bool b=m==1?P[p].odt>>i&1:pinin[p]>>i&1;if(b)v|=1u<<i;}if(p==1&&!(P[1].odt>>14&1)&&(bkaddr&0x80)&&bkn>=8&&(P[1].mode>>26&3)==0){v&=~(1u<<13);int k=bkn-9;if(k>=0&&k<16&&(bkout>>(15-k)&1))v|=1u<<13;}return v;}
static void pinmode(int p){}
static void sfend(void){if(sfcmd==0x20&&sfn>=4){if(!sfwel)fault("erase without WEL",sfaddr);memset(sf+(sfaddr&0x3ff000),0xff,4096);sferase++;sfwel=0;if(getenv("SFLOG"))printf("ERASE %06x t=%.1f pc=%05x\n",sfaddr,T(),curpc);}
  if(sfcmd==2&&sfpn){for(int i=0;i<sfpn;i++)sf[(sfaddr&0x3fff00)|((sfaddr+i)&0xff)]&=sfpg[i];sfprog++;sfwel=0;if(getenv("SFLOG"))printf("PROG %06x n=%d t=%.1f\n",sfaddr,sfpn,T());}
  if(tracespi&&sfcmd==3)printf("SF read %06x n=%d pc=%05x lr=%05x\n",sfaddr,sfn-4,curpc&0xfffff,R[14]&0xfffff);sfn=0;sfcmd=0;}
static u8 sfbyte(u8 b){u8 r=0xff;int k=sfn++;if(k==0){sfcmd=b;sfaddr=0;sfpn=0;if(b==6)sfwel=1;}else if(sfcmd==5)r=sfwel?2:0;else if(sfcmd==0x9f)r=k==1?0xef:k==2?0x40:0x16;else if(k<=3)sfaddr=sfaddr<<8|b;else if(sfcmd==3)r=sf[(sfaddr+k-4)&0x3fffff];else if(sfcmd==2&&sfpn<256)sfpg[sfpn++]=b;return r;}
static long other,lpix;static u16 lcd[256][256];static int lcmd,lcnt,lx,ly,lx0,lx1,ly0=0,ly1=127,mad=0x60;static u32 lsh;static bool lcdon;static u16 lpar[4];
static void lcdbyte(u8 b,int dc){if(!dc){lcmd=b;lcnt=0;if(b==0x29)lcdon=1;if(b==0x28)lcdon=0;if(b==0x2c){lx=lx0;ly=ly0;}return;}
 lsh=lsh<<8|b;lcnt++;if(lcmd==0x36)mad=b;if(lcmd==0x2a){if(lcnt==2)lx0=lsh&0xffff;if(lcnt==4)lx1=lsh&0xffff;}if(lcmd==0x2b){if(lcnt==2)ly0=lsh&0xffff;if(lcnt==4)ly1=lsh&0xffff;}
 if(lcmd==0x2c&&!(lcnt&1)){lcd[ly&255][lx&255]=lsh;lpix++;if(++lx>lx1){lx=lx0;if(++ly>ly1)ly=ly0;}}}
static void shot(const char*f){FILE*o=fopen(f,"wb");int S=3;fprintf(o,"P6\n%d %d\n255\n",160*S,128*S);for(int y=0;y<128*S;y++)for(int x=0;x<160*S;x++){u16 v=lcd[y/S][x/S];fputc((v>>11)*255/31,o);fputc((v>>5&63)*255/63,o);fputc((v&31)*255/31,o);}fclose(o);}

static void spibyte(u32 v){spin++;if(!(P[1].odt>>6&1))spirx=sfbyte(v);else{spirx=0xff;other++;if(!(P[1].odt>>2&1))lcdbyte(v,P[1].odt>>10&1);if(tracespi&&other<400)printf("SPI %02x PB2=%d PB10=%d PB11=%d pc=%05x lr=%05x t=%.2f\n",v,P[1].odt>>2&1,P[1].odt>>10&1,P[1].odt>>11&1,curpc&0xfffff,R[14]&0xfffff,T());}}
/* real timing: 4-deep buffers both ways, 16 clocks per byte; the byte reaches whoever is selected when it is shifted */
static u8 txf[4],rxf[4];static int txc,rxc;static u64 shAt;static long ovr;
static void spiadv(void){while(txc&&cyc>=shAt){spibyte(txf[0]);if(rxc<4)rxf[rxc++]=spirx;else ovr++;memmove(txf,txf+1,3);txc--;shAt+=16;}}
static void spitx(u32 v){spiadv();if(txc>=4){fault("SPI send buffer overrun",v);return;}if(!txc)shAt=cyc+16;txf[txc++]=v;}
static u32 spisr(void){spiadv();return (rxc?1:0)|(txc<=1?2:0)|(txc?0x80:0)|(ovr?0x40:0)|rxc<<9|txc<<11;}
static u32 spird(void){spiadv();u32 v=spirx;if(rxc){v=rxf[0];memmove(rxf,rxf+1,3);rxc--;}return v;}
static void gpio(int p,u32 n){if(p==1&&txc){spiadv();if(txc&&((P[1].odt^n)&0x444)){static int k;if(k++<4)printf("BUSCUT: select or data/command line moved with %d bytes still to go pc=%05x t=%.2f\n",txc,curpc&0xfffff,T());}}u32 o=P[p].odt;P[p].odt=n;if(p==1&&!(o>>6&1)&&(n>>6&1))sfend();
  if(p==1){if((o>>14&1)&&!(n>>14&1)){bkn=0;bksh=0;}if(!(n>>14&1)&&!(o>>12&1)&&(n>>12&1))bkedge(n>>13&1);}
  if(tracepins){u32 d=(o^n)&(p==0?0xe800:p==1?0xffbf&~(tracepins>1?0x404:0):0xffff);if(d)for(int i=0;i<16;i++)if(d>>i&1)printf("P%c%d=%d pc=%05x lr=%05x t=%.3f\n","ABCDEF"[p],i,n>>i&1,curpc&0xfffff,R[14]&0xfffff,T());}}
