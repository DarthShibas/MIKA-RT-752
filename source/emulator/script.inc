static double wall(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
static int idle=8;static void ptyrun(void){double q=MHZ*1000;ptyact=cyc+(u64)(q*20000);u64 nx=0,c0=cyc;double w0=wall();while((s64)(cyc-ptyact)<(s64)(q*1000)*idle){if(cyc>=nx){nx=cyc+(u64)(q/2);u8 t[256];int k=read(ptyfd,t,256);if(k>0){if(rxh==rxt)nextrx=cyc;for(int i=0;i<k;i++){rxq[rxt]=t[i];rxt=(rxt+1)&0xffff;}ptyact=cyc;}else if(rxh==rxt){double d=(cyc-c0)/q-(wall()-w0);if(d>1)usleep(500);else if(d<-50){c0=cyc;w0=wall();}}}step();}}
int main(int c,char**v){ // emu mcu128k.bin spi4m.bin < script   (mcu file may be app only: loaded at 0x2000 if <0x1f000 and no loader)
  FILE*f=fopen(v[1],"rb");memset(fl,0xff,sizeof fl);size_t n0=fread(fl,1,sizeof fl,f);fclose(f);(void)n0;f=fopen(v[2],"rb");if(fread(sf,1,sizeof sf,f)<sizeof sf)puts("short spi");fclose(f);
  for(int i=0;i<32;i++)adcval[i]=2000; setvbuf(stdout,0,_IOLBF,0);reset();char ln[512];
  while(fgets(ln,sizeof ln,stdin)){char a[8][64];int n=sscanf(ln,"%63s %63s %63s %63s %63s %63s",a[0],a[1],a[2],a[3],a[4],a[5]);if(n<1||a[0][0]=='/')continue;
    if(!strcmp(a[0],"run"))run(atof(a[1]));else if(!strcmp(a[0],"echo"))puts(a[1]);
    else if(!strcmp(a[0],"pins"))tracepins=atoi(a[1]);else if(!strcmp(a[0],"spi"))tracespi=atoi(a[1]);
    else if(!strcmp(a[0],"shot"))shot(a[1]);
    else if(!strcmp(a[0],"mat")){int k=atoi(a[1]),r=atoi(a[2]);mat[k]|=1<<r;run(n>3?atof(a[3]):120);mat[k]=0;run(n>4?atof(a[4]):250);}
    else if(!strcmp(a[0],"sig")){sigf=strtoul(a[1],0,0);if(n>2)sigr=atoi(a[2]);if(n>3)sigtone=strtoul(a[3],0,0);}
    else if(!strcmp(a[0],"also")){if(n<2)nsig=0;else if(nsig<8){sigs[nsig][0]=strtoul(a[1],0,0);sigs[nsig++][1]=atoi(a[2]);}}
    else if(!strcmp(a[0],"spikes"))spikes=atoi(a[1]);
    else if(!strcmp(a[0],"settle"))settau=atof(a[1]);
    else if(!strcmp(a[0],"copy")){cpf=strtoul(a[1],0,0);cpt=n>2?strtoul(a[2],0,0):0x8000;cpd=n>3?strtoul(a[3],0,0):0x8000;cpd2=n>4?strtoul(a[4],0,0):0;}
    else if(!strcmp(a[0],"setreg"))bk[strtoul(a[1],0,16)]=strtoul(a[2],0,16);
    else if(!strcmp(a[0],"adc"))adcval[atoi(a[1])]=atoi(a[2]);
    else if(!strcmp(a[0],"matd")){int k=atoi(a[1]),r=atoi(a[2]);if(atoi(a[3]))mat[k]|=1<<r;else mat[k]&=~(1<<r);}
    else if(!strcmp(a[0],"crash"))R[15]=rd(vt+12,4)&~1u;
    else if(!strcmp(a[0],"hang")){primask=1;R[15]=0x08000ea8;for(u32 q=0x2100;q<0x1e000;q+=2)if(fl[q]==0xfe&&fl[q+1]==0xe7){R[15]=0x08000000+q;break;}}
    else if(!strcmp(a[0],"speek")){u32 p=strtoul(a[1],0,16);printf("sf %06x:",p);for(int i=0;i<atoi(a[2]);i++)printf(" %02x",sf[p+i]);puts("");}
    else if(!strcmp(a[0],"pty")){ptyfd=posix_openpt(O_RDWR|O_NOCTTY|O_NONBLOCK);grantpt(ptyfd);unlockpt(ptyfd);int q=open(ptsname(ptyfd),O_RDWR|O_NOCTTY);struct termios t;tcgetattr(q,&t);cfmakeraw(&t);tcsetattr(q,TCSANOW,&t);FILE*z=fopen("pty.name","w");fputs(ptsname(ptyfd),z);fclose(z);ptyrun();close(ptyfd);ptyfd=-1;}
    else if(!strcmp(a[0],"idle"))idle=atoi(a[1]);
    else if(!strcmp(a[0],"save")){FILE*t=fopen(a[1],"wb");fwrite(fl,1,sizeof fl,t);fclose(t);t=fopen(a[2],"wb");fwrite(sf,1,sizeof sf,t);fclose(t);printf("flash prog %ld erase %ld\n",fprog,ferase);}
    else if(!strcmp(a[0],"reset"))reset();
    else if(!strcmp(a[0],"where")){printf("pc=%05x lr=%05x sp=%08x:",R[15]&0xfffff,R[14]&0xfffff,R[13]);for(u32 q=R[13];q<0x20002240&&q<R[13]+300;q+=4){u32 z=rd(q,4);if((z&1)&&z>0x08002000&&z<0x08014000){u16 h=rd((z&~1u)-4,2),l=rd((z&~1u)-2,2);if((h>>11)==0x1e&&(l>>14)==3||(l&0xff87)==0x4780)printf(" %05x",z&0xffffe);}}puts("");}
    else if(!strcmp(a[0],"bk"))bklog=atoi(a[1]);
    else if(!strcmp(a[0],"in")){int p=a[1][0]-'A',b=atoi(a[1]+1);pinin[p]=(pinin[p]&~(1u<<b))|(u32)atoi(a[2])<<b;}
    else if(!strcmp(a[0],"bp"))bps[nbp++]=strtoul(a[1],0,16);else if(!strcmp(a[0],"nobp"))nbp=0;
    else if(!strcmp(a[0],"watch"))watch[nwatch++]=strtoul(a[1],0,16);
    else if(!strcmp(a[0],"poke"))ram[strtoul(a[1],0,16)&0x3fff]=strtoul(a[2],0,16);
    else if(!strcmp(a[0],"peek")){u32 p=strtoul(a[1],0,16);int k=atoi(a[2]);printf("%08x:",p);for(int i=0;i<k;i++)printf(" %02x",rd(p+i,1));puts("");}
    else if(!strcmp(a[0],"fmchip"))fmchip=atoi(a[1]);
    else if(!strcmp(a[0],"rds")){fmpi=strtol(a[1],0,16);for(int i=0;i<8&&a[2][i];i++)fmps[i]=a[2][i]=='_'?' ':a[2][i];for(int i=0;i<64&&a[3][i];i++)fmrt[i]=a[3][i]=='_'?' ':a[3][i];}
    else if(!strcmp(a[0],"tone")){toneHz=atof(a[1]);toneAmp=atof(a[2]);}else if(!strcmp(a[0],"voice"))voice=atoi(a[1]);
    else if(!strcmp(a[0],"pwm")){if(pwmf)fclose(pwmf);pwmf=n>1?fopen(a[1],"w"):0;}else if(!strcmp(a[0],"sfslow"))sfslow=atof(a[1]);else if(!strcmp(a[0],"sp0"))minsp=R[13];
    else if(!strcmp(a[0],"flick")){if(n>1)printf("flick %s=%ld back=%ld y=%d-%d\n",a[1],flick,flback,fly0,fly1);flick=flback=0;fly0=999;fly1=-1;}
    else if(!strcmp(a[0],"rdsnoise"))rnoise=atoi(a[1]);
    else if(!strcmp(a[0],"rdserr"))rdserr=atoi(a[1]);
    else if(!strcmp(a[0],"fmst"))fst[fsn++]=atoi(a[1]);
    else if(!strcmp(a[0],"reg"))printf("%s=%08x\n",a[1],RG(strtoul(a[1],0,16)));
    else if(!strcmp(a[0],"prof")){profon=1;memset(prof,0,sizeof prof);}
    else if(!strcmp(a[0],"profout")){FILE*o=fopen(a[1],"w");for(int i=0;i<0x10000;i++)if(prof[i])fprintf(o,"%05x %llu\n",i*2,(unsigned long long)prof[i]);fclose(o);}
    else if(!strcmp(a[0],"stat"))printf("t=%.1f inst=%ld faults=%d minsp=%08x pc=%08x spi=%ld other=%ld erase=%ld prog=%ld\n",T(),ninst,faults,minsp,R[15],spin,other,sferase,sfprog);
    else printf("?? %s",ln);}
  return faults?2:0;}
