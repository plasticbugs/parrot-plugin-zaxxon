// plays the game on the model by looking ahead (forks), writes the input script
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "zxroms.h"
static zx_roms_t roms; static uint8_t scratch[0x10000], zip[0x20000];
static int died, shots, last_b=0xff;
void zx_port_w(int p,uint8_t d){ if(p==1){ if((last_b&0x20)&&!(d&0x20)) died++; last_b=d; } }
static int score(void){ const zx_video_t*v=zx_video(); int s=0; for(int c=4;c<=9;c++){int t=v->vram[(29-c)*32+2]; s=s*10+(t<10?t:0);} return s; }
static int fuel(void){ const zx_video_t*v=zx_video(); int n=0; for(int c=7;c<=22;c++){int t=v->vram[(29-c)*32+30]; if(t>=0xF0&&t<=0xF8) n+=t-0xF0;} return n; }
static void frame(void){ while(!zx_run(UINT64_MAX)){} }
static FILE*scr; static uint8_t prev;
static const char*names[5]={"right","left","down","up","fire"};
static void in(uint8_t s){ // the bits, after frame n
  if(scr) for(int i=0;i<5;i++) if((s^prev)>>i&1) fprintf(scr,"%u %s %d\n",zx_frames(),names[i],s>>i&1);
  prev=s; zx_sw00=s; }
static const uint8_t dirs[9]={0,1,2,4,8,5,9,6,10};
static unsigned rs=12345; static unsigned rnd(void){rs=rs*1103515245+12345;return rs>>16&0x7fff;}
static uint8_t fire(void){ return (zx_frames()%10)<5?0x10:0; }
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"); size_t n=fread(zip,1,sizeof zip,f); arc_rom_t l[ZX_ROMS_N]; zx_roms_list(l,&roms); arc_roms_take_mem(zip,n,l,ZX_ROMS_N,0,scratch,sizeof scratch); zx_power_on(roms.cpu);
 int total=atoi(v[2]); scr=fopen(v[3],"w"); rs=atoi(v[4]); int STEP=6,R=c>6?atoi(v[6]):5,H=c>5?atoi(v[5]):110; int coin_every=0;
 double *res=mmap(0,4096*8,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANON,-1,0);
 int credits=0; int deaths=0;
 while(zx_frames()<400) frame();
 for(int k=0;k<3;k++){ fprintf(scr,"%u coin 1\n",zx_frames()); zx_coin(0,1); for(int i=0;i<8;i++)frame(); fprintf(scr,"%u coin 0\n",zx_frames()); zx_coin(0,0); for(int i=0;i<20;i++)frame(); }
 fprintf(scr,"%u start1 1\n",zx_frames()); zx_start=4; for(int i=0;i<10;i++)frame(); fprintf(scr,"%u start1 0\n",zx_frames()); zx_start=0; for(int i=0;i<30;i++)frame();
 died=0; int lastd=0; int idle=0;
 while(zx_frames()<(uint32_t)total){
   const zx_video_t*z=zx_video();
   // attract again? INSERT COIN's text: start another game
   int t=z->vram[(29-8)*32+7], t2=z->vram[(29-9)*32+7];
   if(t==0x19&&t2==0x1E){ in(0); for(int i=0;i<60;i++)frame(); for(int k=0;k<2;k++){ fprintf(scr,"%u coin 1\n",zx_frames()); zx_coin(0,1); for(int i=0;i<8;i++)frame(); fprintf(scr,"%u coin 0\n",zx_frames()); zx_coin(0,0); for(int i=0;i<20;i++)frame(); }
      fprintf(scr,"%u start1 1\n",zx_frames()); zx_start=4; for(int i=0;i<10;i++)frame(); fprintf(scr,"%u start1 0\n",zx_frames()); zx_start=0; for(int i=0;i<60;i++)frame(); fprintf(stderr,"new game at %u\n",zx_frames()); continue; }
   int s0=score(),f0=fuel(); int running=0;
   for(int a=0;a<9;a++)for(int r=0;r<R;r++){ int id=a*R+r; res[id]=-1e9;
     if(running>=8){ wait(0); running--; }
     if(!fork()){ scr=0; rs=rs*31+id*977+7; died=0; int dt=0; int cur=a; int hold=r==0?1000:STEP+rnd()%14; double x=0;
        for(int i=0;i<H;i++){ if(i==hold){cur=rnd()%9; hold=i+6+rnd()%24;} in(dirs[cur]|fire()); frame(); if(died){dt=H-i;break;} }
        int sc=score()-s0; if(sc<0)sc=0; if(sc>20000)sc=0; x=sc*0.2+(fuel()-f0)*2.0 - dt*200.0; res[id]=x; _exit(0); }
     running++; }
   while(running--) wait(0);
   int best=0; double bx=-1e18; for(int a=0;a<9;a++){ double m=-1e18,av=0; for(int r=0;r<R;r++){ double x=res[a*R+r]; av+=x/R; if(x>m)m=x; } double x=m+av*0.3+(rnd()%100)*0.02; if(x>bx){bx=x;best=a;} }
   for(int i=0;i<STEP;i++){ in(dirs[best]|fire()); frame(); }
   if(died!=lastd){ in(0); for(int i=0;i<150;i++)frame(); deaths++; fprintf(stderr,"death %d at %u score %d\n",deaths,zx_frames(),score()); lastd=died; }
   if(zx_frames()%3600<STEP) fprintf(stderr,"frame %u score %d fuel %d pos %d\n",zx_frames(),score(),fuel(),z->bg_pos);
 }
 fclose(scr); return 0; }
