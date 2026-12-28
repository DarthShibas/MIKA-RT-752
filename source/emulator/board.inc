static int tracepins,tracespi,lcdlog,bklog; static u16 keys; static bool kPTT,kS1,kS2; static int adcval[32]; static bool wdon; static u64 wdog; static double wdms=1500;
static void boardreset(void){}
static u8 rxq[1<<16]; static int rxh,rxt; static u64 nextrx; static u8 txbuf[1<<20]; static long txn; static int ptyfd=-1; static u64 ptyact;
static bool urx(void){return rxh!=rxt&&cyc>=nextrx;} static u32 urd(void){u8 b=0;if(rxh!=rxt){b=rxq[rxh++&0xffff];rxh&=0xffff;nextrx=cyc+(u64)(MHZ*87);}return b;}
static void utx(u8 v){if(ptyfd>=0){if(write(ptyfd,&v,1)){}ptyact=cyc;}else if(txn<(1<<20))txbuf[txn++]=v;}
static double T(void);static u16 bk[128];static double toneHz,toneAmp;static bool voice;static FILE*pwmf;	/* tone: what the received audio is; voice: somebody speaks */
static u32 adcv(int ch){if(ch==9)return 2048+((bk[0x30]&0x200)&&(bk[0x47]&0x100)?(int)(toneAmp*sin(6.283185307*toneHz*T()/1000)):0);return adcval[ch];} static bool extip(void){return 0;} static void regw(u32 a,u32 v){if(a==0x40012c34&&pwmf)fprintf(pwmf,"%.4f %u\n",T(),v);if(tracepins&&(a>>10)!=(0x40013000>>10)&&(a>>10)!=(0x40012400>>10)&&a!=0x40003000&&(a>>10)!=(0x40021800>>10)&&!((a&0xff)==0x10))printf("TIM %x=%x t=%.2f\n",a-0x40000000,v,T());}
static u8 spirx; static int sfn; static u8 sfcmd,sfpg[256]; static u32 sfaddr; static int sfpn; static bool sfwel; static long sferase,sfprog,spin;
static u16 bk[128];static int bkn;static u32 bksh;static u8 bkaddr;static u16 bkout;static bool bksda;static long bkw,bkr;
static u32 sigf;static int sigr=250,sigtone,micv;
static double T(void);static double settau,tunat,tunoff,lastlv=68;	/* settau: the meter needs time after tuning, in ms */
static u32 sigs[8][2];static int nsig,spikes;static u32 cpf;static u16 cpt=0x8000,cpd=0x8000,cpd2;	/* more signals, noise peaks, and what the frequency counter finds */
static u16 bkread(int r){static u32 x;x=x*1103515245+12345;u32 fq=bk[0x38]|(u32)bk[0x39]<<16;bool on=sigf&&fq==sigf;int lv=on?sigr:0;
 for(int i=0;i<nsig;i++){u32 d=fq>sigs[i][0]?fq-sigs[i][0]:sigs[i][0]-fq;if(d<900){int v=sigs[i][1]-d/12;if(v>lv)lv=v;}}on=lv>0;
 switch(r){case 0x0c:return (on?2:0)|sigtone|(voice&&(bk[0x31]&4)&&(bk[0x30]&2||bk[0x30]&1)?4:0);case 0x67:{int n=60+(x>>28);if(spikes&&(x>>8)%spikes==0)n+=60;n=lv>n?lv:n;if(settau>0){n+=tunoff*exp((tunat-T())/settau);lastlv=lv>68?lv:68;}return n<0?0:n>511?511:n;}case 0x65:return on?20:90;case 0x63:return on?5:70;case 0x64:return micv;
 case 0x0d:return !(bk[0x32]&1)?0x8000:cpf?cpf>>16:(x>>20&0x7ff);case 0x0e:return cpf?cpf+(x>>30):x>>9;case 0x68:return cpt;case 0x69:return cpd;case 0x6a:return cpd2;}return bk[r];}
static void bkedge(int sda){bkn++;if(bkn<=8){bksh=bksh<<1|sda;if(bkn==8){bkaddr=bksh;if(bkaddr&0x80){bkout=bkread(bkaddr&127);bkr++;if(bklog>1)printf("BKR %02x=%04x t=%.2f lr=%05x\n",bkaddr&127,bkout,T(),R[14]&0xfffff);}bksh=0;}}
 else if(!(bkaddr&0x80)){bksh=bksh<<1|sda;if(bkn==24){if(bkaddr==0x30&&(bksh&0x8000)){static u32 y=7;y=y*69069+5;tunat=T();tunoff=(bk[0x7e]&0x8000)?20+(int)(y>>28):35+(int)(y>>27)+(lastlv-68)*-.4;}bk[bkaddr&127]=bksh;bkw++;if(bklog)printf("BKW %02x=%04x t=%.2f\n",bkaddr,bksh&0xffff,T());}}}
static u32 pinin[6]={0xffff,0xffff,0xffff,0,0,0xffff};
static u8 mat[8];static const int colpin[5]={0,1,2,3,11};
static bool iout=1;
static u32 gpioin(int p){u32 v=0;if(p==0){u32 low=0;for(int c=0;c<5;c++)if((P[0].mode>>(2*colpin[c])&3)==1&&!(P[0].odt>>colpin[c]&1))low|=mat[c];pinin[0]=(pinin[0]&~0xf0)|(~(low|mat[5])&0xf)<<4;}for(int i=0;i<16;i++){int m=P[p].mode>>(2*i)&3;bool b=m==1?P[p].odt>>i&1:pinin[p]>>i&1;if(b)v|=1u<<i;}if(p==1&&(P[1].mode>>18&3)==0){v&=~(1u<<9);if(iout)v|=1u<<9;}if(p==1&&!(P[1].odt>>14&1)&&(bkaddr&0x80)&&bkn>=8&&(P[1].mode>>26&3)==0){v&=~(1u<<13);int k=bkn-9;if(k>=0&&k<16&&(bkout>>(15-k)&1))v|=1u<<13;}return v;}
static void pinmode(int p){}
static double sfslow,sfbusy;	/* a real chip needs time to erase, in ms, and to write */
static double T(void);
static void sfend(void){if(sfcmd==0x20&&sfn>=4)sfbusy=T()+sfslow;if(sfcmd==2&&sfpn&&sfslow>0)sfbusy=T()+1.5;if(T()<sfbusy&&sfcmd==3&&sfslow>0)fault("flash read while busy",sfaddr);if(sfcmd==0x20&&sfn>=4){if(!sfwel)fault("erase without WEL",sfaddr);memset(sf+(sfaddr&0x3ff000),0xff,4096);sferase++;sfwel=0;if(getenv("SFLOG"))printf("ERASE %06x t=%.1f pc=%05x\n",sfaddr,T(),curpc);}
  if(sfcmd==2&&sfpn){for(int i=0;i<sfpn;i++)sf[(sfaddr&0x3fff00)|((sfaddr+i)&0xff)]&=sfpg[i];sfprog++;sfwel=0;if(getenv("SFLOG"))printf("PROG %06x n=%d t=%.1f\n",sfaddr,sfpn,T());}
  if(tracespi&&sfcmd==3)printf("SF read %06x n=%d pc=%05x lr=%05x\n",sfaddr,sfn-4,curpc&0xfffff,R[14]&0xfffff);sfn=0;sfcmd=0;}
static u8 sfbyte(u8 b){u8 r=0xff;int k=sfn++;if(k==0){sfcmd=b;sfaddr=0;sfpn=0;if(b==6)sfwel=1;}else if(sfcmd==5)r=(sfwel?2:0)|(T()<sfbusy);else if(sfcmd==0x9f)r=k==1?0xef:k==2?0x40:0x16;else if(k<=3)sfaddr=sfaddr<<8|b;else if(sfcmd==3)r=sf[(sfaddr+k-4)&0x3fffff];else if(sfcmd==2&&sfpn<256)sfpg[sfpn++]=b;return r;}
static long other,lpix;static u16 lcd[256][256];static int lcmd,lcnt,lx,ly,lx0,lx1,ly0=0,ly1=127,mad=0x60;static u32 lsh;static bool lcdon;static u16 lpar[4];
/* Flicker: a pixel that showed a color for less than 120 ms before it got another one. back: it got the one from before again */
static double flt[256][256];static u16 flp[256][256];static long flick,flback;static int fly0=999,fly1=-1;
static void flickpx(int y,int x,u16 v){u16 o=lcd[y][x];if(v==o)return;double t=T();if(flt[y][x]>0&&t-flt[y][x]<120){flick++;if(v==flp[y][x])flback++;if(y<fly0)fly0=y;if(y>fly1)fly1=y;}flp[y][x]=o;flt[y][x]=t;}
static void lcdbyte(u8 b,int dc){if(!dc){lcmd=b;lcnt=0;if(b==0x29)lcdon=1;if(b==0x28)lcdon=0;if(b==0x2c){lx=lx0;ly=ly0;}return;}
 lsh=lsh<<8|b;lcnt++;if(lcmd==0x36)mad=b;if(lcmd==0x2a){if(lcnt==2)lx0=lsh&0xffff;if(lcnt==4)lx1=lsh&0xffff;}if(lcmd==0x2b){if(lcnt==2)ly0=lsh&0xffff;if(lcnt==4)ly1=lsh&0xffff;}
 if(lcmd==0x2c&&!(lcnt&1)){flickpx(ly&255,lx&255,lsh);lcd[ly&255][lx&255]=lsh;lpix++;if(++lx>lx1){lx=lx0;if(++ly>ly1)ly=ly0;}}}
static void shot(const char*f){FILE*o=fopen(f,"wb");int S=3;fprintf(o,"P6\n%d %d\n255\n",160*S,128*S);for(int y=0;y<128*S;y++)for(int x=0;x<160*S;x++){u16 v=lcd[y/S][x/S];fputc((v>>11)*255/31,o);fputc((v>>5&63)*255/63,o);fputc((v&31)*255/31,o);}fclose(o);}

static void spibyte(u32 v){spin++;if(!(P[1].odt>>6&1))spirx=sfbyte(v);else{spirx=0xff;other++;if(!(P[1].odt>>2&1))lcdbyte(v,P[1].odt>>10&1);if(tracespi&&other<400)printf("SPI %02x PB2=%d PB10=%d PB11=%d pc=%05x lr=%05x t=%.2f\n",v,P[1].odt>>2&1,P[1].odt>>10&1,P[1].odt>>11&1,curpc&0xfffff,R[14]&0xfffff,T());}}
/* real timing: 4-deep buffers both ways, 16 clocks per byte; the byte reaches whoever is selected when it is shifted */
static u8 txf[4],rxf[4];static int txc,rxc;static u64 shAt;static long ovr;
static void spiadv(void){while(txc&&cyc>=shAt){spibyte(txf[0]);if(rxc<4)rxf[rxc++]=spirx;else ovr++;memmove(txf,txf+1,3);txc--;shAt+=16;}}
static void spitx(u32 v){spiadv();if(txc>=4){fault("SPI send buffer overrun",v);return;}if(!txc)shAt=cyc+16;txf[txc++]=v;}
static u32 spisr(void){spiadv();return (rxc?1:0)|(txc<=1?2:0)|(txc?0x80:0)|(ovr?0x40:0)|rxc<<9|txc<<11;}
static u32 spird(void){spiadv();u32 v=spirx;if(rxc){v=rxf[0];memmove(rxf,rxf+1,3);rxc--;}return v;}
/* RDA5807, the FM broadcast chip: I2C on PB9 and PB12, only while the radio chip isn't selected */
static int fmchip=1,fst[16],fsn;static u16 fr[16];static bool ia,ird;static int ic,ib,ireg;static u32 ish;static double fmsk;
static void fmdone(void){if(fmsk>0&&T()>=fmsk){int c=fr[3]>>6,d=fr[2]&0x200?1:-1,i;fmsk=0;for(i=0;i<211;i++){c=(c+d+211)%211;int k=0;for(int j=0;j<fsn;j++)if(fst[j]==870+c)k=1;if(k)break;}fr[10]=0x4000|(i==211?0x2000:0)|c;}}
static void fmreg(int r,u16 v){printf("FM %02x=%04x t=%.2f\n",r,v,T());fr[r&15]=v;if(r==2&&v==2)memset(fr,0,sizeof fr);if(r==3&&v&16)fr[10]=0x4000|v>>6;if(r==2&&v&0x100){fr[10]=0;fmsk=T()+300;}}
/* RDS from the station: 11.4 groups a second, name and text by turns; every rdserr-th group has a damaged last word */
static char fmps[9]="        ",fmrt[65];static int fmpi,rdserr;static u16 rb[4];static int rlast=-1;
/* rdsnoise n: of 100 groups so many are noise, whose words change one after the other */
static int rnoise;static bool rgarb;static u16 rn4[4],rerr;static int rnl=-1;
static bool rdsreal(void);
static bool rdsnow(void){bool r=rdsreal();int g=T()/87.6,q=T()/21.9;if(!rnoise||!(fr[2]&8))return rgarb=0,r;if(q!=rnl){rnl=q;srand(g*7919+1);rgarb=rand()%100<rnoise;rerr=rand()%16;bool up=rand()&1;srand(q*104729+5);if(up)rn4[q&3]=rand()>>7;}return rgarb?rerr<9&&T()-g*87.6<40:r;}
static bool rdsreal(void){bool st=0;for(int j=0;j<fsn;j++)if(fst[j]==870+(fr[3]>>6))st=1;if(!st||!(fr[2]&8)||!fmpi)return 0;int g=T()/87.6;if(g!=rlast){rlast=g;rb[0]=fmpi;int k=g/2;if(g&1&&fmrt[0]){int n=strlen(fmrt),q=k%((n+4)/4);char t[68];memset(t,32,68);memcpy(t,fmrt,n);if(n<64)t[n]=13;rb[1]=2<<12|5<<5|q;rb[2]=t[q*4]<<8|t[q*4+1];rb[3]=t[q*4+2]<<8|t[q*4+3];}
 else{int q=k%4;rb[1]=5<<5|q;rb[2]=0xe0e0;const char*nm=fmps;static const char*const W[4]={"Slavonic"," Dance, ","Op.72/2 ","Antonin "};if(fmps[0]=='~')nm=W[(int)(T()/4500)&3];rb[3]=nm[q*2]<<8|nm[q*2+1];}if(rdserr&&g%rdserr==0)rb[3]^=rand()&0x1f1f;}return T()-g*87.6<40;}
static void i2cedge(bool c0,bool d0,bool c,bool d){
 if(c0&&c&&d0&&!d){ia=1;ic=ib=0;ird=0;ish=0;iout=1;return;} if(c0&&c&&!d0&&d){ia=0;iout=1;return;} if(!ia)return;
 if(!c0&&c){if(++ic<=8&&!ird)ish=ish<<1|d;}
 if(c0&&!c){ if(ic==8){ if(ird)iout=1; else{int y=ish&255;iout=!(fmchip&&(ib?1:(y>>1)==0x11)); if(iout)ia=0; else if(ib==0){if(y&1)ird=1;}else if(ib==1)ireg=y;else if(ib==3)fmreg(ireg,ish&0xffff);} if(!iout&&ib==0&&(ish&1))ird=1; }
  else if(ic==9){ic=0;ib++;iout=1;} if(ird&&ib>0&&ic<8){fmdone();bool rn=rdsnow();u16 w=ireg==0?0x5804:ireg==10?(fr[10]&0x7fff)|rn<<15:ireg>=12&&ireg<16?(rgarb?rn4:rb)[ireg-12]:ireg==11?((({int k=0;for(int j=0;j<fsn;j++)if(fst[j]==870+(fr[3]>>6))k=1;k;})?50:11)<<9|0x80|(rgarb?rerr:0)):fr[ireg&15];int n=(ib-1)*8+ic;iout=n<16?w>>(15-n)&1:1;} } }
static void gpio(int p,u32 n){if(p==1&&txc){spiadv();if(txc&&((P[1].odt^n)&0x444)){static int k;if(k++<4)printf("BUSCUT: select or data/command line moved with %d bytes still to go pc=%05x t=%.2f\n",txc,curpc&0xfffff,T());}}u32 o=P[p].odt;P[p].odt=n;if(p==1&&!(o>>6&1)&&(n>>6&1))sfend();
  if(p==1&&(n>>14&1)&&((o^n)&0x1200)){bool dm=(P[1].mode>>18&3)==1;if((o^n)>>9&1&&(o^n)>>12&1){i2cedge(o>>12&1,dm?o>>9&1:1,n>>12&1,dm?o>>9&1:1);}else i2cedge(o>>12&1,dm?o>>9&1:1,n>>12&1,dm?n>>9&1:1);}
  if(p==1){if((o>>14&1)&&!(n>>14&1)){bkn=0;bksh=0;}if(!(n>>14&1)&&!(o>>12&1)&&(n>>12&1))bkedge(n>>13&1);}
  if(tracepins){u32 d=(o^n)&(p==0?0xe800:p==1?0xffbf&~(tracepins>1?0x404:0):0xffff);if(d)for(int i=0;i<16;i++)if(d>>i&1)printf("P%c%d=%d pc=%05x lr=%05x t=%.3f\n","ABCDEF"[p],i,n>>i&1,curpc&0xfffff,R[14]&0xfffff,T());}}
