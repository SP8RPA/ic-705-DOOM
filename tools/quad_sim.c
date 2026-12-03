#include <stdio.h>
#include <stdlib.h>
static const signed char qd[16] = { 0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0 };
static int quad_step(unsigned *q, unsigned n, int *dir){unsigned o=*q; if(o==n)return 0; *q=n; int d=qd[o<<2|n]; if(d){*dir=d;return d;} return 2**dir;}
static const unsigned gray[4]={0,1,3,2};
int main(){ srand(1);
 for(int rate=20; rate<=400; rate*=2){ /* przejsc na sekunde */
  for(int mode=0;mode<3;mode++){ int period_us = mode==0?16000: mode==1?16000:1000;
   unsigned q=0,qo=0; int dir=1,acc=0,acc_old=0; long t=0; int pos=0; long next_tr=0, next_s=0; int truth=0;
   while(t<2000000){ if(t>=next_tr){pos++;truth++; next_tr+=1000000/rate;} if(t>=next_s){ unsigned n=gray[pos&3];
     if(mode==0){ acc_old+=qd[qo<<2|n]; qo=n; } else acc+=quad_step(&q,n,&dir);
     next_s+=period_us + (rand()%(period_us/4+1)); } t+=50; }
   printf("rate %3d/s  %-26s wykryte %4d z %4d\n",rate, mode==0?"stare (co klatke)":mode==1?"nowe, tylko co klatke":"nowe, co ~1 ms", mode==0?acc_old:acc, truth);
 }}}
