/* Ruch składów w silniku (kx_rail): trzy linie ze wspólnym odcinkiem przez pół godziny. Składy nie mogą się zderzyć ani utknąć. */
#include "kx_rail.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
static float h(void*c,float x,float z){(void)c;return 1+0.4f*sinf(x*0.02f)*cosf(z*0.03f);}
int main(int ac,char**av){
  KxRail R; KxrlPar P={9.0f,0.75f,0.85f,0.95f,6.6f,0.25f,4.4f,1.66f}; kxrl_init(&R,&P);
  float a1[][2]={{712,1165},{1833,1165},{2079,1165},{2077,1490},{2075,1925}}, a2[][2]={{1831,632},{1833,1165},{1834,1490},{985,1490}}, a3[][2]={{1833,1165},{2079,1165},{2077,1490},{1834,1490}};
  int A1=kxrl_axis(&R,a1,5,0,12,h,0,8),A2=kxrl_axis(&R,a2,4,0,12,h,0,8),A3=kxrl_axis(&R,a3,4,1,12,h,0,8);
  if(0)printf("osie %.0f %.0f %.0f\n",R.ax[A1].len,R.ax[A2].len,R.ax[A3].len);
  float st1[][2]={{735,1165},{860,1165},{1010,1165},{1280,1165},{1515,1165},{1925,1165},{2078,1262},{2077,1392},{2076,1670},{2075,1834},{2075,1908}}, st2[][2]={{1831,650},{1831,790},{1832,927},{1833,1262},{1834,1392},{1517,1490},{1400,1490},{1280,1490},{1010,1490}}, st3[][2]={{1925,1165},{2078,1262},{2077,1392},{1925,1490},{1834,1392},{1833,1262}};
  int n1=11,n2=9,n3=6; float L1=R.ax[A1].len,L2=R.ax[A2].len,L3=R.ax[A3].len,TL=20.3f; float s;
#define X(a,p) kxrl_near(&R.ax[a],p[0],p[1],&s)
  float e0=X(A1,st1[0])-TL/2,e1=X(A1,st1[n1-1])+TL/2; int l0=kxrl_leg(&R,A1,e0,e1,1.05f,0),l1=kxrl_leg(&R,A1,e1,e0,1.05f,TL+4);
  float f0=X(A2,st2[0])-TL/2,f1=X(A2,st2[n2-1])+TL/2; int l2=kxrl_leg(&R,A2,f0,f1,1.05f,0),l3=kxrl_leg(&R,A2,f1,f0,1.05f,TL+4);
  int l4=kxrl_leg(&R,A3,0,L3,1.05f,0); (void)L1;(void)L2;
  R.leg[l0].next=l1;R.leg[l1].next=l0;R.leg[l2].next=l3;R.leg[l3].next=l2;
  for(int i=1;i<n1;i++)kxrl_stop(&R,l0,X(A1,st1[i]),i,i==n1-1?16:9,3);
  for(int i=n1-2;i>=0;i--)kxrl_stop(&R,l1,X(A1,st1[i]),i,i==0?16:9,3);
  for(int i=1;i<n2;i++)kxrl_stop(&R,l2,X(A2,st2[i]),20+i,i==n2-1?16:9,3);
  for(int i=n2-2;i>=0;i--)kxrl_stop(&R,l3,X(A2,st2[i]),20+i,i==0?16:9,3);
  for(int i=0;i<n3;i++)kxrl_stop(&R,l4,X(A3,st3[i]),40+i,9,3);
  kxrl_finish(&R); int nc=0;for(int i=0;i<R.nblk;i++)nc+=R.nconf[i]>0; if(0)printf("bloki %d, z przecieciem %d\n",R.nblk,nc);
  int legs[5]={l0,l1,l2,l3,l4}, cnt[5]={5,5,4,4,2};
  for(int q=0;q<5;q++)for(int k=0;k<cnt[q];k++){float len=R.leg[legs[q]].len,sp=len*(k+0.3f)/cnt[q];int g=0;while(kxrl_train(&R,legs[q],sp,3)<0&&g++<40)sp+=9; if(g>=40)printf("brak miejsca %d %d\n",q,k);}
  if(0)printf("skladow %d\n",R.nt);
  float mx=0,md=1e9; int T=(ac>1?atoi(av[1]):3600)*60; int arr[5][24]={{0}}; float maxjerk=0; double eta_err=0;int en=0;
  float pred=-1; int pt=-1; double pw=0;
  for(int t=0;t<T;t++){ kxrl_step(&R,1/60.f);
    for(int i=0;i<R.nt;i++){KxrlTrain*q=&R.t[i]; if(q->idle>mx){mx=q->idle;} if(q->state==KXRL_OPENING&&q->tm==0&&q->at>=0)arr[q->leg][q->at]++;
      static float pv[64]; float dv=fabsf(q->v-pv[i])*60; pv[i]=q->v; if(dv>maxjerk){maxjerk=dv;} }
    if(t%30==0) for(int i=0;i<R.nt;i++)for(int j=i+1;j<R.nt;j++)for(int a=0;a<3;a++)for(int b=0;b<3;b++){KxrlPose p,q;kxrl_car(&R,i,a,1,&p);kxrl_car(&R,j,b,1,&q);
       if(hypotf(p.x-q.x,p.z-q.z)>8)continue; /* punkty osi */ for(int u=-3;u<=3;u++)for(int v=-3;v<=3;v++){float x=p.x+cosf(p.yaw)*u*1.1f-q.x-cosf(q.yaw)*v*1.1f,z=p.z-sinf(p.yaw)*u*1.1f-q.z+sinf(q.yaw)*v*1.1f,d=hypotf(x,z);if(d<md){md=d;}}}
    if(pt<0&&t>6000){int tr;pred=kxrl_eta(&R,l0,4,&tr);if(pred>20){pt=tr;pw=t/60.;}} else if(pt>=0&&R.t[pt].leg==l0&&R.t[pt].at==4){eta_err+=(t/60.-pw)-pred;en++;if(0)printf("eta %.0f bylo %.0f\n",pred,t/60.-pw);pt=-2-600;} else if(pt<-1){pt++;}
  }
  if(0)printf("najdluzszy postoj poza stacja %.0f s, najmniejszy odstep osi %.2f, dv %.2f\n",mx,md,maxjerk);
  int least=99; for(int q=0;q<5;q++)for(int k=0;k<R.leg[legs[q]].nstop;k++)if(arr[legs[q]][k]<least)least=arr[legs[q]][k];
  int ok=md>1.56f&&mx<60&&least>5; printf("tory: %s, najmniejszy odstep %.2f, najdluzszy postoj %.0f s, najmniej wizyt na stacji %d\n",ok?"OK":"BLAD",md,mx,least); return !ok;
}
