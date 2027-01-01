// DirectSound 8 as guest COM objects with an own mixer: 48000 Hz stereo float, 3D placement after the rules in the DirectSound documentation.
// The sound goes to SDL3, or, without a sound device, to a clock (the play positions move on just the same). USM_WAV=file writes the mix to a file.
#include "sdl.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define D(x) static void s_##x(CPU*c)
#define RATE 48000
#define NOIF 0x80004002u
#define INVAL 0x80070057u
typedef struct{float pos[3],vel[3];u32 in,out;float ori[3];i32 ovol;float mn,mx;u32 mode;}P3;typedef struct{float pos[3],vel[3],fr[3],up[3],dist,roll,dop;}L3;
typedef struct{int used,ref;u32 g,g3,gl,fl,data,n,own;int*share;int ch,bits;u32 rate,rate0;i32 vol,pan;int play,loop;double at;P3 a,b;float gl_,gr_,fm;float cl,cr;}SB;// g3: 3D interface, gl: listener. cl, cr: gains reached (no clicks)
typedef struct{int on,rate,ch;float*q;u32 rd,wr,cap;double at;}FV;// films: queue of frames
#define NSB 1024
static SB*B[NSB];static FV fv[8];static PLM*mx;static u32 vS,vB,v3,vL,dsref;static L3 la,lb;static FILE*wav;static u32 wavn;static int dev;static u64 mixed;int sys_focus(void);
static SB*sb(u32 p){return p?B[LD32(p+4)]:0;}
static const P3 P0={{0,0,0},{0,0,0},360,360,{0,0,1},0,1.0f,1e9f,0};static const L3 L0={{0,0,0},{0,0,0},{0,0,1},{0,1,0},1,1,1};
static float db(i32 v){return v<=-10000?0:v>=0?1.0f:(float)pow(10,v/2000.0);}static float dot(const float*a,const float*b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
// ---- gains of a buffer. The rules were measured on the real DirectSound of Windows (test/ds*.c): distance as documented; direction with constant
// power, strength tan(angle/2), weaker nearer than 2.5 m; a 3D sound is 0.5735 as loud as a flat one; speed of sound 360 m/s, limited to half of it
static void calc(SB*s){float v=db(s->vol),l=v,r=v;s->fm=1;if(s->pan>0)l*=db(-s->pan);else if(s->pan<0)r*=db(s->pan);
 if((s->fl&0x10)&&s->a.mode!=2){float d[3],vl[3],rx[3];int hr=s->a.mode==1;for(int i=0;i<3;i++){d[i]=s->a.pos[i]-(hr?0:la.pos[i]);vl[i]=hr?0:la.vel[i];}float len=sqrtf(dot(d,d)),g=1;const float*f=la.fr,*u=la.up;static const float F0[3]={0,0,1},U0[3]={0,1,0};if(hr){f=F0;u=U0;}rx[0]=u[1]*f[2]-u[2]*f[1];rx[1]=u[2]*f[0]-u[0]*f[2];rx[2]=u[0]*f[1]-u[1]*f[0];
  float mn=s->a.mn,mxd=s->a.mx,q=len;if(q>mxd){if(s->fl&0x20000)g=0;q=mxd;}if(q>mn&&g>0)g=mn/(mn+la.roll*(q-mn));if(g>1)g=1;
  if(s->a.in<360||s->a.out<360){float ol=sqrtf(dot(s->a.ori,s->a.ori));if(len>1e-6f&&ol>1e-6f){float ca=-dot(d,s->a.ori)/(len*ol);ca=ca>1?1:ca<-1?-1:ca;float an=acosf(ca)*2*57.29578f,in=(float)s->a.in,ou=(float)s->a.out;if(an>=ou)g*=db(s->a.ovol);else if(an>in&&ou>in)g*=db((i32)(s->a.ovol*((an-in)/(ou-in))));}}
  float rl=sqrtf(dot(rx,rx)),fl=sqrtf(dot(f,f)),p=0;if(rl>1e-6f&&fl>1e-6f){float x=dot(d,rx)/rl,z=dot(d,f)/fl,h=sqrtf(x*x+z*z),k=h*(la.dist>0?la.dist:1)*0.4f;if(h>1e-6f)p=x/(h+fabsf(z))*(k<1?k:1);}l*=g*0.5735f*sqrtf((1-p)*0.5f);r*=g*0.5735f*sqrtf((1+p)*0.5f);
  if(la.dop>0&&len>1e-6f){float cs=360/(la.dist>0?la.dist:1),w=0;for(int i=0;i<3;i++)w+=(vl[i]-s->a.vel[i])*d[i]/len;w*=la.dop;w=w>cs/2?cs/2:w<-cs/2?-cs/2:w;s->fm=cs/(cs-w);}}
 s->gl_=l;s->gr_=r;}
static __inline float smp(const u8*p,int b,u32 i){return b==16?((const i16*)p)[i]*(1/32768.0f):(p[i]-128)*(1/128.0f);}
static void mixv(SB*s,float*o,int n){u32 fr=s->n/(s->ch*s->bits/8);if(!fr)return;const u8*p=GP(s->data);double st=s->rate*(double)s->fm/RATE;float l=s->cl,r=s->cr,dl=(s->gl_-l)/n,dr=(s->gr_-r)/n;double at=s->at;int ch=s->ch,b=s->bits;
 for(int i=0;i<n;i++){if(at>=fr){if(!s->loop){s->play=0;at=0;break;}at=fmod(at,fr);}u32 i1=(u32)at;float t=(float)(at-i1);u32 i0=i1?i1-1:s->loop?fr-1:0,i2=i1+1<fr?i1+1:s->loop?0:i1,i3=i2+1<fr?i2+1:s->loop?0:i2;l+=dl;r+=dr;
  for(int k=0;k<2;k++){int q=ch==2?k:0;if(k&&ch==1){o[2*i+1]+=0;break;}float a=smp(p,b,i0*ch+q),x=smp(p,b,i1*ch+q),y=smp(p,b,i2*ch+q),d=smp(p,b,i3*ch+q);float v=x+0.5f*t*(y-a+t*(2*a-5*x+4*y-d+t*(3*(x-y)+d-a)));if(ch==1){o[2*i]+=v*l;o[2*i+1]+=v*r;}else o[2*i+k]+=v*(k?r:l);}at+=st;}
 s->at=at;s->cl=s->gl_;s->cr=s->gr_;}
static void skip(SB*s,int n){u32 fr=s->n/(s->ch*s->bits/8);if(!fr)return;s->at+=(double)s->rate*s->fm/RATE*n;if(s->at>=fr){if(s->loop)s->at=fmod(s->at,fr);else{s->at=0;s->play=0;}}s->cl=s->cr=0;}
static void mix(float*o,int n){memset(o,0,n*8);pl_lock(mx);int fo=sys_focus();for(int i=1;i<NSB;i++){SB*s=B[i];if(!s||!s->play||s->fl&1)continue;if((!fo&&!(s->fl&0xC000))||(s->cl+s->cr+s->gl_+s->gr_)<1e-6f)skip(s,n);else mixv(s,o,n);}
 for(int k=0;k<8;k++){FV*f=fv+k;if(!f->on)continue;double st=f->rate/(double)RATE;for(int i=0;i<n;i++){u32 a=(u32)f->at;if(f->rd+a+1>=f->wr)break;float t=(float)(f->at-a);float*x=f->q+(f->rd+a)%f->cap*2,*y=f->q+(f->rd+a+1)%f->cap*2;o[2*i]+=x[0]+(y[0]-x[0])*t;o[2*i+1]+=x[1]+(y[1]-x[1])*t;f->at+=st;}u32 a=(u32)f->at;f->rd+=a;f->at-=a;}
 mixed+=n;pl_unlock(mx);for(int i=0;i<2*n;i++)o[i]=o[i]>1?1:o[i]<-1?-1:o[i];if(wav&&wavn<RATE*600){i16 t[2048];for(int i=0;i<2*n;i++)t[i]=(i16)lrintf(o[i]*32767);fwrite(t,4,n,wav);wavn+=n;fseek(wav,40,0);u32 z=wavn*4;fwrite(&z,4,1,wav);fseek(wav,4,0);z+=36;fwrite(&z,4,1,wav);fseek(wav,0,2);}}
static void SDLCALL cb(void*u,SDL_AudioStream*st,int need,int tot){(void)u;(void)tot;float b[960];while(need>0){int n=need/8+1;if(n>480)n=480;mix(b,n);sdl()->PutAudioStreamData(st,b,n*8);need-=n*8;}}
static void clockt(void*u){(void)u;u64 t0=pl_ns(),n=0;float b[960];for(;;){u64 w=(pl_ns()-t0)*RATE/1000000000u;if(w>n+RATE)n=w-480;while(n+480<=w){mix(b,480);n+=480;}pl_sleep(5);}}
static void start(void){static int on;if(on)return;on=1;mx=pl_mutex();la=lb=L0;const char*w=getenv("USM_WAV");if(w&&(wav=fopen(w,"wb"))){u8 h[44]="RIFF\0\0\0\0WAVEfmt \20\0\0\0\1\0\2\0";*(u32*)(h+24)=RATE;*(u32*)(h+28)=RATE*4;h[32]=4;h[34]=16;memcpy(h+36,"data",4);fwrite(h,1,44,wav);}
 SDLT*s=getenv("USM_NOSOUND")?0:sdl();if(s&&s->InitSubSystem(SDL_INIT_AUDIO)){SDL_AudioSpec q={SDL_AUDIO_F32,2,RATE};SDL_AudioStream*st=s->OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&q,cb,0);if(st){dev=1;say("sound: SDL3, driver %s",s->GetCurrentAudioDriver());s->ResumeAudioStreamDevice(st);return;}}
 say("sound: no device (%s), only a clock",s?s->GetError():"switched off or SDL3 missing");pl_thread(clockt,0);}
// ---- films
int sys_audio_open(int rate,int ch){start();pl_lock(mx);int h=-1;for(int i=0;i<8;i++)if(!fv[i].on){FV*f=fv+i;free(f->q);memset(f,0,sizeof*f);f->rate=rate;f->ch=ch;f->cap=rate*4;f->q=(float*)calloc(f->cap,8);f->on=1;h=i;break;}pl_unlock(mx);return h;}
void sys_audio_put(int h,const void*d,int by){if(h<0||h>7||!fv[h].on)return;pl_lock(mx);FV*f=fv+h;const i16*s=(const i16*)d;int n=by/2/f->ch;for(int i=0;i<n&&f->wr-f->rd<f->cap-2;i++){float*o=f->q+f->wr%f->cap*2;o[0]=s[i*f->ch]/32768.0f;o[1]=s[i*f->ch+(f->ch>1)]/32768.0f;f->wr++;}pl_unlock(mx);}
int sys_audio_queued(int h){if(h<0||h>7||!fv[h].on)return 0;pl_lock(mx);int n=(int)(fv[h].wr-fv[h].rd)*2*fv[h].ch;pl_unlock(mx);return n;}// in bytes
void sys_audio_close(int h){if(h<0||h>7)return;pl_lock(mx);fv[h].on=0;pl_unlock(mx);}
// ---- buffers
static u32 mkif(u32 v,int i){u32 p=sys_calloc(16,16);ST32(p,v);ST32(p+4,i);return p;}
static int newb(void){for(int i=1;i<NSB;i++)if(!B[i]){SB*s=(SB*)calloc(1,sizeof(SB));s->ref=1;s->fm=1;s->a=s->b=P0;s->g=mkif(vB,i);B[i]=s;return i;}return 0;}
D(Create){u32 d=A(1);u32 f=LD32(d+4),n=LD32(d+8),w=LD32(d+16);pl_lock(mx);int i=newb();if(!i){pl_unlock(mx);ST32(A(2),0);RET(0x8878000Au,4)}SB*s=B[i];s->fl=f;if(f&1){s->n=RATE/10*4;s->ch=2;s->bits=16;s->rate=RATE;}else{s->n=n;s->ch=LD16(w+2);s->bits=LD16(w+14);s->rate=LD32(w+4);if(s->ch<1||s->ch>2||(s->bits!=8&&s->bits!=16))say("sound format %d channels %d bits not known",s->ch,s->bits);}
 s->rate0=s->rate;s->data=sys_calloc(s->n+64,16);s->share=(int*)malloc(sizeof(int));*s->share=1;if(s->bits==8)memset(GP(s->data),128,s->n);calc(s);s->cl=s->gl_;s->cr=s->gr_;pl_unlock(mx);static int k;if(k++<40)say("sound buffer flags %x, %u bytes, %d channels, %d bits, %u Hz",f,s->n,s->ch,s->bits,s->rate);ST32(A(2),s->g);RET(0,4)}
D(Dup){SB*o=sb(A(1));pl_lock(mx);int i=o?newb():0;if(!i){pl_unlock(mx);RET(INVAL,3)}SB*s=B[i];u32 g=s->g;*s=*o;s->ref=1;s->g=g;s->g3=s->gl=0;s->play=0;s->at=0;++*s->share;pl_unlock(mx);ST32(A(2),g);RET(0,3)}
D(Caps){u32 o=A(1);memset(GP(o+4),0,92);ST32(o+4,0xF5F);ST32(o+8,100);ST32(o+12,200000);ST32(o+16,1);RET(0,2)}
D(ok1)RET(0,1) D(ok2)RET(0,2) D(ok3)RET(0,3) D(Speaker){ST32(A(1),4);RET(0,2)} D(AddR){RET(++dsref,1)} D(Rel){RET(dsref?--dsref:0,1)} D(QIS){ST32(A(2),A(0));RET(0,3)} D(Verify){ST32(A(1),0);RET(0,2)}
D(QI){SB*s=sb(A(0));u32 k=LD32(A(1)),r=0;int i=(int)LD32(A(0)+4);if(k==0x279AFA86u&&s->fl&0x10){if(!s->g3)s->g3=mkif(v3,i);r=s->g3;}else if(k==0x279AFA84u&&s->fl&1){if(!s->gl)s->gl=mkif(vL,i);r=s->gl;}else if(k==0x279AFA85u||k==0x6825A449u||!k)r=s->g;ST32(A(2),r);if(!r){static int n;if(n++<5)say("sound buffer: interface %08x is not there",k);RET(NOIF,3)}s->ref++;RET(0,3)}
D(AddRef){RET(++sb(A(0))->ref,1)} D(Release){int i=(int)LD32(A(0)+4);SB*s=B[i];int n=--s->ref;if(n<=0){pl_lock(mx);B[i]=0;pl_unlock(mx);if(!--*s->share){sys_free(s->data);free(s->share);}sys_free(s->g);sys_free(s->g3);sys_free(s->gl);free(s);n=0;}RET(n,1)}
D(BCaps){SB*s=sb(A(0));u32 o=A(1);ST32(o+4,(s->fl&~0x40000u)|8);ST32(o+8,s->n);ST32(o+12,0);ST32(o+16,0);RET(0,2)}
static u32 bpos(SB*s){return(u32)s->at*(s->ch*s->bits/8);}
D(GetPos){SB*s=sb(A(0));pl_lock(mx);u32 b=s->ch*s->bits/8,p=bpos(s);if(p>=s->n)p=0;if(A(1))ST32(A(1),p);if(A(2)){u32 w=p;if(s->play){w+=s->rate/66*b;w%=s->n;}ST32(A(2),w);}pl_unlock(mx);RET(0,3)}
D(GetFmt){SB*s=sb(A(0));u32 o=A(1);if(o&&A(2)>=16){ST16(o,1);ST16(o+2,s->ch);ST32(o+4,s->rate0);ST32(o+8,s->rate0*s->ch*s->bits/8);ST16(o+12,s->ch*s->bits/8);ST16(o+14,s->bits);if(A(2)>=18)ST16(o+16,0);}if(A(3))ST32(A(3),18);RET(0,4)}
D(GetVol){ST32(A(1),sb(A(0))->vol);RET(0,2)} D(GetPan){ST32(A(1),sb(A(0))->pan);RET(0,2)} D(GetFreq){ST32(A(1),sb(A(0))->rate);RET(0,2)} D(Status){SB*s=sb(A(0));ST32(A(1),s->play?s->loop?5:1:0);RET(0,2)}
D(Lock){SB*s=sb(A(0));u32 at=A(1),n=A(2),f=A(7);if(f&1)at=bpos(s)+(s->play?s->rate/66*(s->ch*s->bits/8):0);if(s->n)at%=s->n;if(f&2)n=s->n;if(n>s->n)RET(INVAL,8)u32 a=s->n-at;if(a>n)a=n;ST32(A(3),s->data+at);ST32(A(4),a);if(A(5))ST32(A(5),n>a?s->data:0);if(A(6))ST32(A(6),n-a);RET(0,8)} D(Unlock)RET(0,5)
D(Play){SB*s=sb(A(0));pl_lock(mx);s->loop=A(3)&1;if(!s->play){s->play=1;calc(s);s->cl=s->gl_;s->cr=s->gr_;}pl_unlock(mx);RET(0,4)} D(Stop){SB*s=sb(A(0));pl_lock(mx);s->play=0;pl_unlock(mx);RET(0,1)} D(SetPos){SB*s=sb(A(0));if(A(1)>=s->n)RET(INVAL,2)pl_lock(mx);s->at=A(1)/(s->ch*s->bits/8);pl_unlock(mx);RET(0,2)}
D(SetVol){SB*s=sb(A(0));pl_lock(mx);s->vol=(i32)A(1);calc(s);pl_unlock(mx);RET(0,2)} D(SetPan){SB*s=sb(A(0));pl_lock(mx);s->pan=(i32)A(1);calc(s);pl_unlock(mx);RET(0,2)} D(SetFreq){SB*s=sb(A(0));u32 f=A(1);if(f&&(f<100||f>200000))RET(INVAL,2)pl_lock(mx);s->rate=f?f:s->rate0;pl_unlock(mx);RET(0,2)}
// ---- 3D buffer (values wait in b until they are committed)
#define NOW3(s) if(!(A(NA)&1)){pl_lock(mx);s->a=s->b;calc(s);pl_unlock(mx);}RET(0,NA+1)
#define F_(i) LDF32(c->r[4]+4+4*(i))
static void out3(u32 o,const P3*p){memcpy(GP(o+4),p,60);}
D(GetAll){out3(A(1),&sb(A(0))->a);RET(0,2)} D(GCone){P3*p=&sb(A(0))->a;ST32(A(1),p->in);ST32(A(2),p->out);RET(0,3)} D(GCOri){memcpy(GP(A(1)),sb(A(0))->a.ori,12);RET(0,2)} D(GCVol){ST32(A(1),sb(A(0))->a.ovol);RET(0,2)} D(GMax){STF32(A(1),sb(A(0))->a.mx);RET(0,2)} D(GMin){STF32(A(1),sb(A(0))->a.mn);RET(0,2)} D(GMode){ST32(A(1),sb(A(0))->a.mode);RET(0,2)} D(GPos){memcpy(GP(A(1)),sb(A(0))->a.pos,12);RET(0,2)} D(GVel){memcpy(GP(A(1)),sb(A(0))->a.vel,12);RET(0,2)}
#define NA 2
D(SetAll){SB*s=sb(A(0));memcpy(&s->b,GP(A(1)+4),60);NOW3(s)} D(COVol){SB*s=sb(A(0));s->b.ovol=(i32)A(1);NOW3(s)} D(Max){SB*s=sb(A(0));s->b.mx=F_(1);NOW3(s)} D(Min){SB*s=sb(A(0));s->b.mn=F_(1);NOW3(s)} D(Mode){SB*s=sb(A(0));s->b.mode=A(1);NOW3(s)}
#undef NA
#define NA 3
D(Cone){SB*s=sb(A(0));s->b.in=A(1);s->b.out=A(2);NOW3(s)}
#undef NA
#define NA 4
D(COri){SB*s=sb(A(0));for(int i=0;i<3;i++)s->b.ori[i]=F_(1+i);NOW3(s)} D(Pos){SB*s=sb(A(0));for(int i=0;i<3;i++)s->b.pos[i]=F_(1+i);NOW3(s)} D(Vel){SB*s=sb(A(0));for(int i=0;i<3;i++)s->b.vel[i]=F_(1+i);NOW3(s)}
#undef NA
// ---- listener
static void lnow(void){pl_lock(mx);la=lb;for(int i=1;i<NSB;i++)if(B[i]&&B[i]->fl&0x10)calc(B[i]);pl_unlock(mx);}
#define LN(f,n) if(!(f&1))lnow();RET(0,n)
D(LAll){memcpy(GP(A(1)+4),&la,60);RET(0,2)} D(LgDist){STF32(A(1),la.dist);RET(0,2)} D(LgDop){STF32(A(1),la.dop);RET(0,2)} D(LgOri){memcpy(GP(A(1)),la.fr,12);memcpy(GP(A(2)),la.up,12);RET(0,3)} D(LgPos){memcpy(GP(A(1)),la.pos,12);RET(0,2)} D(LgRoll){STF32(A(1),la.roll);RET(0,2)} D(LgVel){memcpy(GP(A(1)),la.vel,12);RET(0,2)}
D(LsAll){memcpy(&lb,GP(A(1)+4),60);LN(A(2),3)} D(LDist){lb.dist=F_(1);LN(A(2),3)} D(LDop){lb.dop=F_(1);LN(A(2),3)} D(LRoll){lb.roll=F_(1);LN(A(2),3)} D(LOri){for(int i=0;i<3;i++){lb.fr[i]=F_(1+i);lb.up[i]=F_(4+i);}LN(A(7),8)} D(LPos){for(int i=0;i<3;i++)lb.pos[i]=F_(1+i);LN(A(4),5)} D(LVel){for(int i=0;i<3;i++)lb.vel[i]=F_(1+i);LN(A(4),5)}
D(LCommit){pl_lock(mx);la=lb;for(int i=1;i<NSB;i++)if(B[i]&&B[i]->fl&0x10){B[i]->a=B[i]->b;calc(B[i]);}pl_unlock(mx);RET(0,1)}
void i_DirectSoundCreate8(CPU*c){start();if(!vS){static const FN S[13]={s_QIS,s_AddR,s_Rel,s_Create,s_Caps,s_Dup,s_ok3,s_ok1,s_Speaker,s_ok2,s_ok2,s_Verify,0};static const FN b[24]={s_QI,s_AddRef,s_Release,s_BCaps,s_GetPos,s_GetFmt,s_GetVol,s_GetPan,s_GetFreq,s_Status,s_ok3,s_Lock,s_Play,s_SetPos,s_ok2,s_SetVol,s_SetPan,s_SetFreq,s_Stop,s_Unlock,s_ok1,0};
 static const FN t[21]={s_QI,s_AddRef,s_Release,s_GetAll,s_GCone,s_GCOri,s_GCVol,s_GMax,s_GMin,s_GMode,s_GPos,s_GVel,s_SetAll,s_Cone,s_COri,s_COVol,s_Max,s_Min,s_Mode,s_Pos,s_Vel};static const FN l[18]={s_QI,s_AddRef,s_Release,s_LAll,s_LgDist,s_LgDop,s_LgOri,s_LgPos,s_LgRoll,s_LgVel,s_LsAll,s_LDist,s_LDop,s_LOri,s_LPos,s_LRoll,s_LVel,s_LCommit};
 vS=sys_com("IDirectSound8",S,0,12);vB=sys_com("IDirectSoundBuffer8",b,0,21);v3=sys_com("IDirectSound3DBuffer",t,0,21);vL=sys_com("IDirectSound3DListener",l,0,18);}
 dsref++;ST32(A(1),mkif(vS,0));say("DirectSoundCreate8 -> 0");RET(0,3)}
