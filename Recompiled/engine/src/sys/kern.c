// KERNEL32, ADVAPI32, WINMM, ole32 and small rest on guest memory
#include "plat.h"
#define USM_REPLACE_LIST
#include "../rt/usm_replace.h"
static void rep_item(void*u,const PLD*d){usm_rep_item((usm_rep_dir*)u,d->name,d->dir);}static void usm_rep_list_dir(usm_rep_dir*w){pl_list(w->dir,rep_item,w);}
#include <stdio.h>
#include <stdlib.h>
void sys_mem_init(void);void sys_crt_init(void);
char sys_gdir[600],sys_wdir[600];static char vdir[600];const char*sys_vdir=vdir;
static TLS u32 lerr;static PLM*hm;static PLC*hc;                // one lock and one condition for all waits: few threads, few waits
int hid_open(const char*);void hid_close(int);int hid_read(int,u32,u32,u32);int hid_write(int,const void*,u32);int hid_cancel(int);
enum{K_FREE,K_HID,K_FILE,K_EVENT,K_MUTEX,K_THREAD,K_MAP,K_FIND,K_SEM,K_TIMER};
typedef struct APC{struct APC*nx;u32 ov,cb,err,n,h;}APC;
typedef struct TH_{CPU*c;APC*q,**e;u32 f,a,id,stk;int sus,done,refs;u32 code;PLC*wk;}TH_;
typedef struct{int k,ref;PLF f;i64 pos;int man,sig;u32 own,rec;TH_*t;u32 g,n;int io,ovl;struct FLIST*fl;}HO;
#define MH 4096
static HO H_[MH];
#define HX(h) ((h)>=0x100&&!((h)&3)&&((h)-0x100)/4<MH?&H_[((h)-0x100)/4]:0)
static u32 hnew(int k){pl_lock(hm);static u32 at;for(u32 j=0;j<MH;j++){u32 i=(at+j)%MH;if(!H_[i].k){at=i+1;memset(H_+i,0,sizeof*H_);H_[i].k=k;H_[i].f=-1;pl_unlock(hm);return 0x100+4*i;}}pl_unlock(hm);say("no free handle");return 0;}
N(GetLastError)RET(lerr,0) N(SetLastError){lerr=A(0);RET(0,1)}
// ---- processors: one CPU for every thread
static TLS TH_*me_;
CPU*sys_cpu_new(u32 stk){CPU*c;
#ifdef _WIN32
 c=(CPU*)_aligned_malloc(sizeof(CPU)+64,16);
#else
 c=(CPU*)aligned_alloc(16,(sizeof(CPU)+79)&~(size_t)15);
#endif
 memset(c,0,sizeof(CPU));c->ft=c->fstk+16;c->fcw=0x27f;u32 b=sys_calloc(0x1000,4096);u32 s=sys_malloc(stk,4096);ST32(b,0xffffffff);ST32(b+4,s+stk);ST32(b+8,s);ST32(b+0x18,b);c->fsbase=b;c->r[4]=(s+stk-4096)&~15u;return c;}
static TH_*tnew(u32 stk){TH_*t=(TH_*)calloc(1,sizeof*t);t->c=sys_cpu_new(stk);t->stk=LD32(t->c->fsbase+8);t->e=&t->q;return t;}
static TH_*me(void){if(!me_){me_=tnew(0x100000);me_->id=pl_tid();}return me_;}CPU*sys_cpu(void){return me()->c;}int sys_main_thread(void){return !me()->f;}/* the thread the game began on, not one it started */
u32 sys_call(CPU*c,u32 f,int n,const u32*a,u32 ecx,int cd){u32 r[8];memcpy(r,c->r,32);double*ft=c->ft;c->r[4]=(c->r[4]-256)&~15u;for(int i=n;i--;){c->r[4]-=4;ST32(c->r[4],a[i]);}c->r[1]=ecx;c->r[4]-=4;ST32(c->r[4],0);ICALL(f)u32 v=c->r[0];(void)cd;memcpy(c->r,r,32);c->ft=ft;return v;}
// ---- threads
static void tmain(void*p){TH_*t=(TH_*)p;me_=t;t->id=pl_tid();pl_lock(hm);while(t->sus>0)pl_wait(hc,hm,0xffffffffu);pl_unlock(hm);CPU*c=t->c;ST32(c->fsbase+0x24,t->id);u32 a=t->a;t->code=sys_call(c,t->f,1,&a,0,0);pl_lock(hm);t->done=1;pl_wake(hc);pl_unlock(hm);say("thread %x ended",t->f);sys_free(t->stk);}
N(CreateThread){u32 st=A(1);if(st<0x40000)st=0x40000;TH_*t=tnew(st+0x40000);t->f=A(2);t->a=A(3);t->sus=(A(4)&4)?1:0;u32 h=hnew(K_THREAD);HX(h)->t=t;say("thread: function %x, stack %x",t->f,A(1));if(!pl_thread(tmain,t))RET(0,6)if(A(5))ST32(A(5),h);RET(h,6)}
N(ResumeThread){HO*o=HX(A(0));int v=-1;pl_lock(hm);if(o&&o->t){v=o->t->sus;if(v>0)o->t->sus--;pl_wake(hc);}pl_unlock(hm);RET(v,1)}
#include <setjmp.h>
N(ExitThread){TH_*t=me();t->code=A(0);pl_lock(hm);t->done=1;pl_wake(hc);pl_unlock(hm);say("thread %x ended by ExitThread",t->f);for(;;)pl_sleep(0x7fffffff);}// the few host threads that end this way just sleep
N(SetThreadPriority)RET(1,2) N(GetCurrentThreadId)RET(pl_tid(),0) unsigned sys_pid(void);unsigned sys_restart(void);void sys_wait_pid(unsigned,int);N(GetCurrentProcessId)RET(sys_pid(),0) N(GetCurrentProcess)RET(-1,0) N(OpenProcess){if(A(0)==0x100000)sys_wait_pid(A(2),20000);RET(0,3)}/* only used to wait for the end of the program that started this one */
N(Sleep){u32 t=A(0);if(t)pl_sleep(t);else pl_yield();RET(0,1)} N(SwitchToThread){pl_yield();RET(1,0)}
// ---- waits
static int apc(TH_*t){int n=0;for(;;){pl_lock(hm);APC*a=t->q;if(a){t->q=a->nx;if(!t->q)t->e=&t->q;}pl_unlock(hm);if(!a)break;u32 v[3]={a->err,a->n,a->ov};sys_call(t->c,a->cb,3,v,0,0);free(a);n++;}return n;}
static int take(HO*o){u32 id;switch(o->k){case K_EVENT:if(!o->sig)return 0;if(!o->man)o->sig=0;return 1;case K_THREAD:return o->t->done;case K_SEM:if(!o->sig)return 0;o->sig--;return 1;case K_MUTEX:id=pl_tid();if(o->own&&o->own!=id)return 0;o->own=id;o->rec++;return 1;}return 1;}
static u32 waitx(HO*o,u32 ms,int al){TH_*t=me();if(al&&apc(t))return 0xC0;u64 end=pl_ns()+(u64)ms*1000000u;pl_lock(hm);for(;;){if(o&&take(o)){pl_unlock(hm);return 0;}if(al&&t->q){pl_unlock(hm);apc(t);return 0xC0;}u32 w=0xffffffffu;if(ms!=w){u64 n=pl_ns();if(n>=end){pl_unlock(hm);return 0x102;}w=(u32)((end-n+999999)/1000000u);}pl_wait(hc,hm,w);}}
N(WaitForSingleObject){HO*o=HX(A(0));if(!o||!o->k)RET(-1,2)if(o->k==K_TIMER){/* precise timer of the frame limiter */u64 t=(u64)o->pos,e=pl_ns()+(u64)A(1)*1000000u;int late=t>e;pl_sleep_until(late?e:t);RET(late?258:0,2)}RET(waitx(o,A(1),0),2)}
N(CreateWaitableTimerExW)RET(hnew(K_TIMER),4) // one time, distance from now; more is not asked for
N(SetWaitableTimer){HO*o=HX(A(0));i64 d=A(1)?(i64)LD64(A(1)):0;if(!o||o->k!=K_TIMER||d>0||A(2)||A(3))RET(0,6)o->pos=(i64)(pl_ns()+(u64)-d*100u);RET(1,6)}
N(SleepEx){u32 ms=A(0);if(!A(1)){if(ms)pl_sleep(ms);else pl_yield();RET(0,2)}TH_*t=me();if(!ms){int n=apc(t);if(!n)pl_yield();RET(n?0xC0:0,2)}u32 r=waitx(0,ms,1);RET(r==0xC0?r:0,2)}
N(CreateEventA){u32 h=hnew(K_EVENT);HO*o=HX(h);o->man=A(1)!=0;o->sig=A(2)!=0;RET(h,4)} static int setev(u32 h,int v){HO*o=HX(h);if(!o||o->k!=K_EVENT)return 0;pl_lock(hm);o->sig=v;if(v)pl_wake(hc);pl_unlock(hm);return 1;}N(SetEvent)RET(setev(A(0),1),1)
N(CreateMutexA){u32 h=hnew(K_MUTEX);HO*o=HX(h);if(A(1)){o->own=pl_tid();o->rec=1;}lerr=0;RET(h,3)} N(ReleaseMutex){HO*o=HX(A(0));int r=0;pl_lock(hm);if(o&&o->k==K_MUTEX&&o->own==pl_tid()){r=1;if(!--o->rec)o->own=0;pl_wake(hc);}pl_unlock(hm);RET(r,1)}
// critical section, in the 24 bytes of the guest: 8 recursion, 12 owner
N(InitializeCriticalSection){u32 p=A(0);memset(GP(p),0,24);ST32(p+4,0xffffffff);RET(0,1)} N(DeleteCriticalSection){memset(GP(A(0)),0,24);RET(0,1)}
N(EnterCriticalSection){u32 p=A(0),id=pl_tid();if(LD32(p+12)==id){ST32(p+8,LD32(p+8)+1);RET(0,1)}for(int i=0;CMPXCHG32(p+12,0,id);i++){if(i<200)_mm_pause();else if(i<400)pl_yield();else pl_sleep(1);}ST32(p+8,1);RET(0,1)}
N(LeaveCriticalSection){u32 p=A(0);u32 n=LD32(p+8)-1;ST32(p+8,n);if(!n)XCHG32(p+12,0);RET(0,1)}
N(InterlockedExchange)RET(XCHG32(A(0),A(1)),2) N(InterlockedCompareExchange){u32 e=A(2),v=A(1);RET(CMPXCHG32(A(0),e,v),3)}
// ---- paths. The game sees sys_vdir. Written files go to sys_wdir with the same relative path; what lies there is found first
static int isep(int x){return x=='\\'||x=='/';}static int ieq(const char*a,const char*b,size_t n){for(size_t i=0;i<n;i++){int x=a[i],y=b[i];if(isep(x)&&isep(y))continue;if((u32)x-'A'<26)x+=32;if((u32)y-'A'<26)y+=32;if(x!=y)return 0;}return 1;}
#ifdef _WIN32
#define SEP '\\'
static int within(char*o,int cap,const char*root,const char*rel){int n=snprintf(o,cap,"%s\\%s",root,rel);for(int i=0;i<n&&i<cap;i++)if(o[i]=='/')o[i]='\\';return pl_stat(o,0);}
#else
#define SEP '/'
// names without regard to case: every folder is listed once and kept (again after a miss in the folder for written files)
typedef struct DE{struct DE*nx;char*n;}DE;typedef struct DC{struct DC*nx;char*p;DE*e;}DC;static DC*dcs;static PLM*dm;
static void addde(void*u,const PLD*d){DE*e=malloc(sizeof*e);e->n=strdup(d->name);e->nx=((DC*)u)->e;((DC*)u)->e=e;}
static const char*real1(const char*dir,const char*n,int l){DC*d;for(d=dcs;d&&strcmp(d->p,dir);d=d->nx);if(!d){d=calloc(1,sizeof*d);d->p=strdup(dir);pl_list(dir,addde,d);d->nx=dcs;dcs=d;}for(DE*e=d->e;e;e=e->nx)if((int)strlen(e->n)==l&&ieq(e->n,n,l))return e->n;return 0;}
void sys_dir_forget(void){pl_lock(dm);for(DC*d=dcs,*x;d;d=x){x=d->nx;for(DE*e=d->e,*y;e;e=y){y=e->nx;free(e->n);free(e);}free(d->p);free(d);}dcs=0;pl_unlock(dm);}
static int within(char*o,int cap,const char*root,const char*rel){int n=snprintf(o,cap,"%s",root),ok=1;while(*rel){while(isep(*rel))rel++;int l=0;while(rel[l]&&!isep(rel[l]))l++;if(!l)break;char t[300];snprintf(t,300,"%.*s",l,rel);char q[1300];snprintf(q,1300,"%s/%s",o,t);if(strcmp(t,"..")&&strcmp(t,".")&&!pl_stat(q,0)){pl_lock(dm);const char*r=real1(o,t,l);if(r)snprintf(t,300,"%s",r);else ok=0;pl_unlock(dm);}n+=snprintf(o+n,n<cap?cap-n:0,"/%s",t);if(n>=cap)return 0;rel+=l;}return ok&&pl_stat(o,0);}
#endif
static void mkparents(char*q){for(char*p=q+1;*p;p++)if(*p==SEP){*p=0;if(!pl_stat(q,0))pl_mkdir(q);*p=SEP;}}
static int find_(const char*g,char*o,int cap,int wr);
// a mod that opens the program itself gets the copy at its place, only for reading
// files of mods come first, only for reading (rt/usm_replace.h)
static const char*guest_rel(const char*g){size_t n=strlen(vdir);if(strlen(g)>n&&ieq(g,vdir,n)&&isep(g[n]))return g+n+1;return g[0]&&g[1]==':'?0:g;}
static int rep_on;static void rep_start(void){pl_lock(hm);if(!rep_on){int n=usm_replace_start(sys_gdir);if(n)say("[replace] %d files of mods are used instead of files of the game",n);rep_on=1;}pl_unlock(hm);}
static const char*rep_find(const char*g){if(!rep_on)rep_start();const char*r=g&&usm_reps.n?guest_rel(g):0;return r?usm_replace(r):0;}
int sys_find(const char*g,char*o,int cap,int wr){const char*f_=wr?0:rep_find(g);if(f_&&pl_stat(f_,0)){static int n_;if(n_++<60)say("[replace] %s <- %s",g,f_);snprintf(o,cap,"%s",f_);return 1;}int r=find_(g,o,cap,wr);if(r||wr||!g)return r;size_t n=strlen(vdir);const char*p=strlen(g)>n&&ieq(g,vdir,n)&&isep(g[n])?g+n+1:g;while(p[0]=='.'&&isep(p[1]))p+=2;return strlen(p)==7&&ieq(p,"USM.exe",7)?within(o,cap,sys_gdir,"userdata/original.bin"):0;}
static int find_(const char*g,char*o,int cap,int wr){if(!g||!*g){o[0]=0;return 0;}/* "" is no file, not the game folder */ const char*rel=g;size_t n=strlen(vdir);char tmp[1200];
 if(g[0]&&g[1]==':'){if(strlen(g)>=n&&ieq(g,vdir,n)&&(!g[n]||isep(g[n])))rel=g+n+(g[n]!=0);else{
#ifdef _WIN32
  snprintf(o,cap,"%s",g);return pl_stat(o,0);
#else
  rel=g+2;static int w;if(w++<20)say("path outside of the game folder: %s",g);
#endif
 }}while(isep(*rel)||(rel[0]=='.'&&isep(rel[1])))rel++;int same=!strcmp(sys_gdir,sys_wdir);int hit=within(o,cap,sys_wdir,rel);if(hit||same){if(wr&&!hit)mkparents(o);return hit;}
 if(!wr)return within(o,cap,sys_gdir,rel);int old=within(tmp,1200,sys_gdir,rel);(void)old;mkparents(o);return 0;}
// ---- files
static void(*onopen)(const char*,u32);
static u32 openx(const char*p,u32 acc,u32 dis,u32 at){char q[1200];int wr=(acc&0x50000000)!=0;int ex=sys_find(p,q,1200,wr);
 if(ex&&dis==1){lerr=80;return~0u;}if(!ex&&(dis==3||dis==5)){char o[1200];if(wr&&within(o,1200,sys_gdir,"")&&0)return 0;lerr=2;return~0u;}if(!ex&&!wr){lerr=2;return~0u;}
 PLD d;if(ex&&pl_stat(q,&d)&&d.dir){lerr=5;return~0u;}PLF f=pl_open(q,(acc&0x80000000u)!=0||!wr,wr,(int)dis);if(f==-1){lerr=5;return~0u;}lerr=(dis==2||dis==4)&&ex?183:0;(void)at;
#ifndef _WIN32
 if(!ex)sys_dir_forget();
#endif
 u32 h=hnew(K_FILE);HX(h)->f=f;HX(h)->ovl=at>>30&1;return h;}
// the end of an overlapped request that was not finished at once
void sys_ov_done(u32 ov,u32 st,u32 n){pl_lock(hm);ST32(ov+4,n);ST32(ov,st);HO*e=HX(LD32(ov+16)&~1u);if(e&&e->k==K_EVENT)e->sig=1;pl_wake(hc);pl_unlock(hm);}
int sys_hid(u32 h){HO*o=HX(h);return o&&o->k==K_HID?(int)o->n:-1;}
N(CancelIoEx){int i=sys_hid(A(0));int r=i>=0&&hid_cancel(i);if(!r)lerr=1168;RET(r,2)}
N(CreateFileA){const char*p=S_(A(0));if(!strncmp(p,"\\\\?\\hid#",8)){int i=hid_open(p);if(i<0){lerr=2;RET(-1,7)}u32 h=hnew(K_HID);HX(h)->n=(u32)i;RET(h,7)}u32 h=openx(p,A(1),A(4),A(5));static int n;if(n++<400)say("CreateFile %s -> %x",p,h);if(onopen)onopen(p,h);RET(h,7)}
N(CreateFileW){const u16*w=GP(A(0));char p[600];int i=0;for(;w[i]&&i<599;i++)p[i]=(char)w[i];p[i]=0;RET(openx(p,A(1),A(4),A(5)),7)}
static HO*fo(u32 h){HO*o=HX(h);return o&&o->k==K_FILE?o:0;}
N(ReadFile){{int i=sys_hid(A(0));if(i>=0){lerr=hid_read(i,A(1),A(2),A(4))?997:1167;RET(0,5)}}HO*o=fo(A(0));if(!o){lerr=6;RET(0,5)}u32 ov=A(4);i64 at=ov?(i64)(LD32(ov+8)|((u64)LD32(ov+12)<<32)):-1;int n=pl_read(o->f,GP(A(1)),A(2),at);if(A(3))ST32(A(3),n<0?0:n);if(ov){ST32(ov,0);ST32(ov+4,n<0?0:n);if(!n&&A(2)){lerr=38;RET(0,5)}}if(n<0)lerr=5;if(ov&&n>=0&&o->ovl){sys_ov_done(ov,0,n);lerr=997;RET(0,5)}/* pending, as Windows: the sound streams move their read position on only then (0x81F1A3) */RET(n>=0,5)}
N(WriteFile){{int i=sys_hid(A(0));if(i>=0){u32 ov=A(4);int r=hid_write(i,GP(A(1)),A(2));if(!r)lerr=1167;else if(ov)sys_ov_done(ov,0,A(2));RET(r,5)}}HO*o=fo(A(0));if(!o){lerr=6;RET(0,5)}u32 ov=A(4);i64 at=ov?(i64)(LD32(ov+8)|((u64)LD32(ov+12)<<32)):-1;int n=pl_write(o->f,GP(A(1)),A(2),at);if(A(3))ST32(A(3),n<0?0:n);if(n<0)lerr=5;RET(n>=0,5)}
N(SetFilePointer){HO*o=fo(A(0));if(!o){lerr=6;RET(-1,4)}i64 d=(i32)A(1);if(A(2))d=(i64)(A(1)|((u64)LD32(A(2))<<32));i64 r=pl_seek(o->f,d,(int)A(3));if(r<0){lerr=131;RET(-1,4)}lerr=0;if(A(2))ST32(A(2),(u32)(r>>32));RET(r,4)}
N(SetFilePointerEx){HO*o=fo(A(0));if(!o)RET(0,5)i64 r=pl_seek(o->f,(i64)LD64(c->r[4]+8),(int)A(4));if(r>=0&&A(3))ST64(A(3),r);RET(r>=0,5)}
N(SetEndOfFile){HO*o=fo(A(0));RET(o&&pl_trunc(o->f,pl_seek(o->f,0,1)),1)} N(GetFileSize){HO*o=fo(A(0));if(!o){lerr=6;RET(-1,2)}i64 s=pl_size(o->f);if(A(1))ST32(A(1),(u32)(s>>32));lerr=0;RET(s,2)}
N(CloseHandle){u32 h=A(0);HO*o=HX(h);if(!o||!o->k){lerr=6;RET(0,1)}if(o->k==K_HID){hid_close((int)o->n);o->k=K_FREE;RET(1,1)}if(o->k==K_FILE){while(o->io)pl_sleep(1);if(o->f!=-1)pl_close(o->f);}pl_lock(hm);if(o->k==K_THREAD||o->k==K_MAP||o->k==K_FILE||o->k==K_EVENT||o->k==K_MUTEX||o->k==K_TIMER)o->k=K_FREE;pl_unlock(hm);RET(1,1)}
// reads in the background with a function that is called while the thread waits (SleepEx)
typedef struct IO{struct IO*nx;HO*o;u32 h,b,n,ov,cb;int wr;TH_*t;}IO;static IO*ioq,**ioe=&ioq;static PLC*ioc;static int iow;
static void iot(void*u){(void)u;for(;;){pl_lock(hm);while(!ioq)pl_wait(ioc,hm,0xffffffffu);IO*i=ioq;ioq=i->nx;if(!ioq)ioe=&ioq;pl_unlock(hm);i64 at=(i64)(LD32(i->ov+8)|((u64)LD32(i->ov+12)<<32));int n=i->wr?pl_write(i->o->f,GP(i->b),i->n,at):pl_read(i->o->f,GP(i->b),i->n,at);u32 er=n<0?5:!n&&i->n?38:0;
  pl_lock(hm);ST32(i->ov+4,n<0?0:n);XCHG32(i->ov,er==38?0xC0000011u:er?0xC0000001u:0);i->o->io--;if(i->cb){APC*a=(APC*)calloc(1,sizeof*a);a->ov=i->ov;a->cb=i->cb;a->err=er;a->n=n<0?0:n;*i->t->e=a;i->t->e=&a->nx;}pl_wake(hc);pl_unlock(hm);free(i);}}
static void iox(CPU*c,int wr){HO*o=fo(A(0));if(!o){lerr=6;RET(0,5)}IO*i=(IO*)calloc(1,sizeof*i);i->o=o;i->b=A(1);i->n=A(2);i->ov=A(3);i->cb=A(4);i->wr=wr;i->t=me();ST32(i->ov,0x103);ST32(i->ov+4,0);if(!wr){i64 at=(i64)(LD32(i->ov+8)|((u64)LD32(i->ov+12)<<32));if(at>=pl_size(o->f)&&i->n){free(i);ST32(A(3),0xC0000011u);lerr=38;RET(0,5)}}pl_lock(hm);if(!iow){iow=1;ioc=pl_cond();pl_thread(iot,0);}o->io++;*ioe=i;ioe=&i->nx;pl_wake(ioc);pl_unlock(hm);lerr=0;RET(1,5)}
N(ReadFileEx){iox(c,0);} N(WriteFileEx){iox(c,1);}
N(GetOverlappedResult){u32 ov=A(1);if(A(3)){pl_lock(hm);while(LD32(ov)==0x103)pl_wait(hc,hm,0xffffffffu);pl_unlock(hm);}u32 s=LD32(ov);ST32(A(2),LD32(ov+4));if(s==0x103){lerr=996;RET(0,4)}if(s){lerr=s==0xC0000011u?38:5;RET(0,4)}RET(1,4)}
N(CancelIo){HO*o=fo(A(0));if(o)while(o->io)pl_sleep(1);RET(1,1)}
N(GetFileAttributesA){char q[1200];PLD d;if(!sys_find(S_(A(0)),q,1200,0)||!pl_stat(q,&d)){lerr=2;RET(-1,1)}RET(d.dir?0x10:0x20|d.ro,1)}
N(CreateDirectoryA){char q[1200];if(sys_find(S_(A(0)),q,1200,1)){lerr=183;RET(0,2)}int r=pl_mkdir(q);
#ifndef _WIN32
 sys_dir_forget();
#endif
 if(!r)lerr=3;RET(r,2)}
N(RemoveDirectoryA){char q[1200];int r=sys_find(S_(A(0)),q,1200,1)&&pl_rmdir(q);if(!r)lerr=2;RET(r,1)}
N(DeleteFileA){char q[1200];int r=sys_find(S_(A(0)),q,1200,1)&&pl_del(q);say("DeleteFile %s -> %d",S_(A(0)),r);
#ifndef _WIN32
 if(r)sys_dir_forget();
#endif
 if(!r)lerr=2;RET(r,1)}
N(GetDiskFreeSpaceExA){u64 t=0,f=pl_diskfree(sys_wdir,&t);if(A(1))ST64(A(1),f);if(A(2))ST64(A(2),t);if(A(3))ST64(A(3),f);RET(1,4)}
N(GetCurrentDirectoryA){u32 n=(u32)strlen(vdir);if(A(0)<=n)RET(n+1,2)strcpy(S_(A(1)),vdir);RET(n,2)} N(GetSystemDirectoryA){strcpy(S_(A(0)),"C:\\WINDOWS\\system32");RET(19,2)}
N(GetFullPathNameA){const char*p=S_(A(0));char q[1200];if(p[0]&&p[1]==':')snprintf(q,1200,"%s",p);else snprintf(q,1200,"%s\\%s",vdir,isep(*p)?p+1:p);u32 n=(u32)strlen(q);if(n>=A(1))RET(n+1,4)strcpy(S_(A(2)),q);if(A(3)){char*s=strrchr(q,'\\');ST32(A(3),A(2)+(u32)(s?s+1-q:0));}RET(n,4)}
// ---- lists of files
typedef struct FLIST{int n,cap,at;PLD*d;char pat[260];}FLIST;static int wild(const char*p,const char*s){for(;*p;p++,s++){if(*p=='*'){while(*p=='*')p++;if(!*p)return 1;for(;*s;s++)if(wild(p,s))return 1;return wild(p,s);}if(!*s)return p[0]=='.'&&p[1]=='*'&&!p[2];if(*p!='?'&&!ieq(p,s,1))return 0;}return!*s;}
static void fl_add(void*u,const PLD*d){FLIST*l=(FLIST*)u;if(!wild(strcmp(l->pat,"*.*")?l->pat:"*",d->name))return;for(int i=0;i<l->n;i++)if(strlen(l->d[i].name)==strlen(d->name)&&ieq(l->d[i].name,d->name,strlen(d->name)))return;if(l->n==l->cap){l->cap=l->cap*2+32;l->d=(PLD*)realloc(l->d,l->cap*sizeof(PLD));}l->d[l->n++]=*d;}
static int fcmp_(const void*a,const void*b){const char*x=((const PLD*)a)->name,*y=((const PLD*)b)->name;int p,q;do{p=(u8)*x++;q=(u8)*y++;if((u32)p-'a'<26)p-=32;if((u32)q-'a'<26)q-=32;}while(p&&p==q);return p-q;}
static void fput(u32 o,const PLD*d){memset(GP(o),0,320);ST32(o,d->dir?0x10:0x20|d->ro);ST64(o+4,d->ctime);ST64(o+12,d->atime);ST64(o+20,d->mtime);ST32(o+28,(u32)(d->size>>32));ST32(o+32,(u32)d->size);snprintf(S_(o+44),260,"%s",d->name);}
static u32 ffirst(const char*p,u32 o){char dir[1200],q[1200];snprintf(dir,1200,"%s",p);char*s=strrchr(dir,'\\'),*s2=strrchr(dir,'/');if(!s||(s2&&s2>s))s=s2;FLIST*l=(FLIST*)calloc(1,sizeof*l);if(s){snprintf(l->pat,260,"%s",s+1);*s=0;}else{snprintf(l->pat,260,"%s",dir);strcpy(dir,".\\");}
 int same=!strcmp(sys_gdir,sys_wdir);const char*rel=dir;size_t n=strlen(vdir);if(strlen(dir)>=n&&ieq(dir,vdir,n)){rel=dir+n;while(isep(*rel))rel++;}else if(dir[0]&&dir[1]==':'){if(sys_find(dir,q,1200,0))pl_list(q,fl_add,l);rel=0;}while(rel&&(*rel=='.'||isep(*rel)))rel++;
 if(rel&&rep_find("."),rel&&usm_reps.n){char k[900];usm_rep_key(k,899,rel);size_t n_=strlen(k);if(n_&&k[n_-1]!='/'){k[n_++]='/';k[n_]=0;}for(int i=0;i<usm_reps.n;i++)if(usm_reps.e[i].dir==(int)n_&&!strncmp(usm_reps.e[i].key,k,n_)){PLD d;if(pl_stat(usm_reps.e[i].file,&d)&&!d.dir){const char*b=usm_reps.e[i].file,*z=b+strlen(b);while(z>b&&!isep(z[-1]))z--;snprintf(d.name,sizeof d.name,"%s",z);fl_add(l,&d);}}}
 if(rel){if(within(q,1200,sys_wdir,rel))pl_list(q,fl_add,l);if(!same&&within(q,1200,sys_gdir,rel))pl_list(q,fl_add,l);}qsort(l->d,l->n,sizeof(PLD),fcmp_);if(!l->n){free(l->d);free(l);lerr=2;return~0u;}u32 h=hnew(K_FIND);HX(h)->fl=l;fput(o,&l->d[l->at++]);return h;}
N(FindFirstFileA){u32 h=ffirst(S_(A(0)),A(1));say("FindFirstFile %s -> %x",S_(A(0)),h);RET(h,2)} N(FindFirstFileExA){u32 h=ffirst(S_(A(0)),A(2));say("FindFirstFileEx %s -> %x",S_(A(0)),h);RET(h,6)}
N(FindNextFileA){HO*o=HX(A(0));if(!o||o->k!=K_FIND){lerr=6;RET(0,2)}if(o->fl->at>=o->fl->n){lerr=18;RET(0,2)}fput(A(1),&o->fl->d[o->fl->at++]);RET(1,2)} N(FindClose){HO*o=HX(A(0));if(o&&o->k==K_FIND){free(o->fl->d);free(o->fl);o->k=K_FREE;RET(1,1)}RET(0,1)}
// ---- file in memory: read into the heap
N(CreateFileMappingA){HO*o=fo(A(0));if(!o){lerr=6;RET(0,6)}i64 s=pl_size(o->f);u32 h=hnew(K_MAP);HO*m=HX(h);m->n=(u32)s;m->g=sys_malloc((u32)s+16,65536);if(!m->g)RET(0,6)pl_read(o->f,GP(m->g),(u32)s,0);RET(h,6)}
N(MapViewOfFile){HO*o=HX(A(0));if(!o||o->k!=K_MAP)RET(0,5)RET(o->g+A(3),5)} N(UnmapViewOfFile){sys_free(A(0)&~0xffffu);RET(1,1)}
// ---- memory
N(HeapAlloc){u32 a=sys_malloc(A(2),16);if(a&&(A(1)&8))memset(GP(a),0,A(2));RET(a,3)} N(HeapFree){sys_free(A(2));RET(1,3)} N(GetProcessHeap)RET(0x50,0) N(GlobalAlloc){u32 a=sys_malloc(A(1),16);if(a&&(A(0)&0x40))memset(GP(a),0,A(1));RET(a,2)} N(GlobalFree){sys_free(A(0));RET(0,1)} N(GlobalLock)RET(A(0),1) N(GlobalUnlock)RET(1,1)
static struct{u32 a,n;}va[256];
N(VirtualAlloc){u32 a=A(0),n=(A(1)+4095)&~4095u;if(a){RET(a,4)}a=sys_calloc(n,65536);for(int i=0;i<256;i++)if(!va[i].a){va[i].a=a;va[i].n=n;break;}RET(a,4)}
N(VirtualFree){if(A(2)&0x8000){for(int i=0;i<256;i++)if(va[i].a==A(0))va[i].a=0;sys_free(A(0));}RET(1,3)}
N(VirtualQuery){u32 a=A(0)&~4095u,o=A(1),b=a,n=4096,st=0x10000,ty=0,pr=1;if(a>=0x400000&&a<0x991000){b=0x400000;n=0x991000-a;st=0x1000;ty=0x1000000;pr=4;}else if(a>=0x10000000&&a<0x7ff00000){n=0x7ff00000-a;b=0x10000000;st=0x1000;ty=0x20000;pr=4;}else if(a<0x7ffe0000)n=(a<0x400000?0x400000:0x10000000)-a;ST32(o,a);ST32(o+4,st==0x10000?0:b);ST32(o+8,st==0x10000?0:4);ST32(o+12,n);ST32(o+16,st);ST32(o+20,pr);ST32(o+24,ty);RET(28,3)}
u32 sys_heap_used(u32*pk);N(GlobalMemoryStatus){u32 o=A(0);ST32(o,32);ST32(o+4,30);ST32(o+8,0x7fffffff);ST32(o+12,0x50000000);ST32(o+16,0x7fffffff);ST32(o+20,0x7fffffff);ST32(o+24,0x7ffe0000);ST32(o+28,0x70000000-sys_heap_used(0));RET(0,1)}
N(GetProcessMemoryInfo){u32 o=A(1),pk,us=sys_heap_used(&pk);memset(GP(o),0,A(2));ST32(o,A(2));ST32(o+8,pk);ST32(o+12,us);RET(1,3)}
// ---- time
static u64 tick0;N(QueryPerformanceCounter){ST64(A(0),pl_ns()/100);RET(1,1)} N(QueryPerformanceFrequency){ST64(A(0),10000000);RET(1,1)} /* the clock goes on from the uptime of the system, as in the original: game and mod seed their random numbers from it. USM_TICKS=ms sets the start (tests) */static u32 tickb;static u32 ms_(void){return(u32)((pl_ns()-tick0)/1000000u)+tickb;}N(GetTickCount)RET(ms_(),0) N(timeGetTime)RET(ms_(),0) N(timeBeginPeriod)RET(0,1) N(timeKillEvent)RET(0,1)
N(GetSystemTimeAsFileTime){ST64(A(0),pl_unix100ns());RET(0,1)} static void stw(u32 o,const int*t,u32 ms){ST16(o,t[0]);ST16(o+2,t[1]);ST16(o+4,t[2]);ST16(o+6,t[3]);ST16(o+8,t[4]);ST16(o+10,t[5]);ST16(o+12,t[6]);ST16(o+14,ms);}
N(GetLocalTime){u64 n=pl_unix100ns();int o[8];pl_local((i64)(n/10000000u)-11644473600ll,o);stw(A(0),o,(u32)(n/10000u%1000));RET(0,1)}
static i64 days(i64 y,int m,int d){y-=m<=2;i64 e=y/400;u32 yo=(u32)(y-e*400),dy=(153*(m+(m>2?-3:9))+2)/5+d-1,de=yo*365+yo/4-yo/100+dy;return e*146097+(i64)de-719468;}
N(FileTimeToSystemTime){u64 n=LD64(A(0));i64 s=(i64)(n/10000000u)-11644473600ll;i64 d=s/86400;int r=(int)(s%86400);if(r<0){r+=86400;d--;}i64 z=d+719468;i64 e=z/146097;u32 de=(u32)(z-e*146097),yo=(de-de/1460+de/36524-de/146096)/365,dy=de-(365*yo+yo/4-yo/100),mp=(5*dy+2)/153;int t[8];t[3]=dy-(153*mp+2)/5+1;t[1]=mp<10?mp+3:mp-9;t[0]=(int)(yo+e*400+(t[1]<=2));t[2]=(int)(((d+4)%7+7)%7);t[4]=r/3600;t[5]=r/60%60;t[6]=r%60;stw(A(1),t,(u32)(n/10000u%1000));RET(1,2)}
N(FileTimeToLocalFileTime){u64 n=LD64(A(0));i64 s=(i64)(n/10000000u)-11644473600ll;int o[8];pl_local(s,o);i64 l=days(o[0],o[1],o[3])*86400+o[4]*3600+o[5]*60+o[6];ST64(A(1),n+(u64)((l-s)*10000000ll));RET(1,2)}
// ---- registry in a text file: key|name|type|hex
static struct RG{char*k,*n;u32 t,s;u8*d;}rg[600];static int nrg;static char*rk[128];static char rgf[700];
static u32 rkey(u32 root,const char*s){char q[600];const char*r=root==0x80000002u?"HKLM":root==0x80000001u?"HKCU":root==0x80000000u?"HKCR":root>=0x5000&&root<0x5080&&rk[root-0x5000]?rk[root-0x5000]:"?";snprintf(q,600,"%s\\%s",r,s?s:"");for(char*p=q+strlen(q);p>q&&p[-1]=='\\';)*--p=0;for(int i=0;i<128;i++){if(!rk[i]){rk[i]=(char*)malloc(strlen(q)+1);strcpy(rk[i],q);return 0x5000+i;}if(strlen(rk[i])==strlen(q)&&ieq(rk[i],q,strlen(q)))return 0x5000+i;}return 0x507f;}
static struct RG*rfind(const char*k,const char*n,int mk){for(int i=0;i<nrg;i++)if(strlen(rg[i].k)==strlen(k)&&strlen(rg[i].n)==strlen(n)&&ieq(rg[i].k,k,strlen(k))&&ieq(rg[i].n,n,strlen(n)))return rg+i;if(!mk||nrg>=600)return 0;struct RG*r=rg+nrg++;memset(r,0,sizeof*r);r->k=(char*)malloc(strlen(k)+1);strcpy(r->k,k);r->n=(char*)malloc(strlen(n)+1);strcpy(r->n,n);return r;}
static void rset(struct RG*r,u32 t,const void*d,u32 n){if(!r)return;free(r->d);r->d=(u8*)malloc(n+1);memcpy(r->d,d,n);r->s=n;r->t=t;}
void sys_regset(const char*k,const char*n,u32 t,const void*d,u32 z){rset(rfind(k,n,1),t,d,z);}
static void rload(void){snprintf(rgf,700,"%s%cregistry.txt",sys_wdir,SEP);FILE*f=fopen(rgf,"r");char l[4000];while(f&&fgets(l,4000,f)){char*n=strchr(l,'|'),*t=n?strchr(n+1,'|'):0,*h=t?strchr(t+1,'|'):0;if(!h||*l=='#')continue;*n++=0;*t++=0;*h++=0;u8 b[2000];u32 k=0;unsigned v;while(k<2000&&sscanf(h,"%2x",&v)==1){b[k++]=(u8)v;h+=2;}rset(rfind(l,n,1),(u32)atoi(t),b,k);}if(f)fclose(f);}
static void rsave(void){FILE*f=fopen(rgf,"w");if(!f)return;fputs("# settings the game would keep in the Windows registry: key|name|type|bytes\n",f);for(int i=0;i<nrg;i++){fprintf(f,"%s|%s|%u|",rg[i].k,rg[i].n,rg[i].t);for(u32 j=0;j<rg[i].s;j++)fprintf(f,"%02x",rg[i].d[j]);fputc('\n',f);}fclose(f);}
N(RegOpenKeyExA){say("registry key %s",S_(A(1)));ST32(A(4),rkey(A(0),S_(A(1))));RET(0,5)} N(RegOpenKeyA){ST32(A(2),rkey(A(0),S_(A(1))));RET(0,3)} N(RegCreateKeyA){ST32(A(2),rkey(A(0),S_(A(1))));RET(0,3)} N(RegCreateKeyExA){ST32(A(7),rkey(A(0),S_(A(1))));if(A(8))ST32(A(8),2);RET(0,9)} N(RegCloseKey)RET(0,1)
static const char*rname(u32 h){return h>=0x5000&&h<0x5080&&rk[h-0x5000]?rk[h-0x5000]:"?";}
N(RegSetValueExA){rset(rfind(rname(A(0)),A(1)?S_(A(1)):"",1),A(3),GP(A(4)),A(5));rsave();RET(0,6)}
N(RegQueryValueExA){struct RG*r=rfind(rname(A(0)),A(1)?S_(A(1)):"",0);if(!r)RET(2,6)if(A(3))ST32(A(3),r->t);u32 cap=A(5)?LD32(A(5)):0;if(A(5))ST32(A(5),r->s);if(A(4)){if(cap<r->s)RET(234,6)memcpy(GP(A(4)),r->d,r->s);}RET(0,6)}
// ini files
static int ini(const char*f,const char*s,const char*k,char*o,int cap){char q[1200],l[2000];if(!sys_find(f,q,1200,0))return 0;FILE*h=fopen(q,"r");int in=0,ok=0;while(h&&!ok&&fgets(l,2000,h)){char*p=l;while(*p==32||*p==9)p++;if(*p=='['){char*e=strchr(p,']');in=e&&(size_t)(e-p-1)==strlen(s)&&ieq(p+1,s,strlen(s));continue;}char*e=strchr(p,'=');if(!in||!e||*p==';')continue;char*w=e;while(w>p&&(w[-1]==32||w[-1]==9))w--;if((size_t)(w-p)==strlen(k)&&ieq(p,k,strlen(k))){e++;while(*e==32||*e==9)e++;size_t n=strcspn(e,"\r\n");while(n&&e[n-1]==32)n--;snprintf(o,cap,"%.*s",(int)n,e);ok=1;}}if(h)fclose(h);return ok;}
N(GetPrivateProfileIntA){char b[200];RET(ini(S_(A(3)),S_(A(0)),S_(A(1)),b,200)?(u32)atoi(b):A(2),4)} N(GetPrivateProfileStringA){char b[2000];const char*v=A(2)?S_(A(2)):"";if(A(0)&&A(1)&&ini(S_(A(5)),S_(A(0)),S_(A(1)),b,2000))v=b;u32 n=(u32)strlen(v);if(n>=A(4))n=A(4)-1;memcpy(GP(A(3)),v,n);ST8(A(3)+n,0);RET(n,6)}
N(GetProfileIntA)RET(A(2),3) N(GetProfileStringA){const char*v=A(2)?S_(A(2)):"";u32 n=(u32)strlen(v);if(n>=A(4))n=A(4)-1;memcpy(GP(A(3)),v,n);ST8(A(3)+n,0);RET(n,5)} N(WriteProfileStringA)RET(1,3) N(WritePrivateProfileStringA){say("WritePrivateProfileString %s: left out",A(3)?S_(A(3)):"");RET(1,4)}
// ---- process and system
N(GetModuleHandleA){u32 r=A(0)?mod_named(S_(A(0))):0x400000;RET(r?r:0x70000001,1)} N(GetModuleFileNameA){char q[700];int n=snprintf(q,700,"%s\\USM.exe",vdir);if((u32)n>=A(2))n=A(2)-1;q[n]=0;strcpy(S_(A(1)),q);RET(n,3)}
N(GetStartupInfoA){memset(GP(A(0)),0,68);ST32(A(0),68);RET(0,1)} N(GetVersionExA){u32 o=A(0);ST32(o+4,5);ST32(o+8,1);ST32(o+12,2600);ST32(o+16,2);strcpy(S_(o+20),"Service Pack 2");RET(1,1)}
N(GetSystemInfo){u32 o=A(0);int n=pl_ncpu();if(n>31)n=31;memset(GP(o),0,36);ST32(o+4,4096);ST32(o+8,0x10000);ST32(o+12,0x7ffeffff);ST32(o+16,(1u<<n)-1);ST32(o+20,n);ST32(o+24,586);ST32(o+28,65536);ST16(o+32,6);RET(0,1)}
N(IsProcessorFeaturePresent)RET(A(0)==6||A(0)==10||A(0)==2?A(0)==2||A(0)==6:0,1) N(FormatMessageA){say("FormatMessage for error %u",A(2));if(A(0)&0x100){u32 b=sys_malloc(40,16);strcpy(S_(b),"system error");ST32(A(4),b);}else strcpy(S_(A(4)),"error");RET(5,7)} N(LocalFree){sys_free(A(0));RET(0,1)}
N(OutputDebugStringA){static int n;if(n++<300)say("debug: %s",S_(A(0)));RET(0,1)} N(WideCharToMultiByte){const u16*w=GP(A(2));int n=(i32)A(3);if(n<0){n=0;while(w[n])n++;n++;}if(!A(5))RET(n,8)if(n>(i32)A(5))n=A(5);char*o=S_(A(4));for(int i=0;i<n;i++)o[i]=(char)(w[i]<256?w[i]:'?');RET(n,8)}
N(xcpt)RET(0,0) N(ret0_0)RET(0,0) N(ret0_1)RET(0,1) N(ret0_2)RET(0,2) N(ret0_3)RET(0,3) N(ret0_4)RET(0,4) N(ret0_5)RET(0,5) N(ret0_6)RET(0,6) N(ret0_7)RET(0,7) N(ret0_8)RET(0,8) N(ret1_1)RET(1,1) N(ret1_0)RET(1,0)
N(CoCreateInstance){say("CoCreateInstance: no such object here");if(A(4))ST32(A(4),0);RET(0x80004005u,5)} N(VariantInit){ST16(A(0),0);RET(0,1)}
volatile int sys_ending;
N(ExitProcess){sys_ending=1;say("ExitProcess(%u)",A(0));sys_exit((int)A(0));}
void i_DirectInput8Create(CPU*c);void i_DirectSoundCreate8(CPU*c);
#ifdef _WIN32
// HDR of the mod (rt/guest_dxgi.c)
extern int host_hdr;/* host64.ini, off by default: then the mod finds no Direct3D 11 and stays with the ordinary picture */
#define HAVE_D11 (host_hdr?0x70000003:0)
void i_Direct3DCreate9Ex(CPU*c);void i_CreateDXGIFactory1(CPU*c);void i_D3D11CreateDevice(CPU*c);
#define HDR_PROCS {"Direct3DCreate9Ex",i_Direct3DCreate9Ex},{"CreateDXGIFactory1",i_CreateDXGIFactory1},{"D3D11CreateDevice",i_D3D11CreateDevice},
#define HDR_OFF(n) (!host_hdr&&(!strcmp(n,"Direct3DCreate9Ex")||!strcmp(n,"CreateDXGIFactory1")||!strcmp(n,"D3D11CreateDevice")))
#else
#define HAVE_D11 0
#define HDR_PROCS
#define HDR_OFF(n) 0
#endif
static u32 lib;static int has(const char*s,const char*w){size_t n=strlen(w);for(;*s;s++)if(ieq(s,w,n))return 1;return 0;}N(LoadLibraryA){const char*n=S_(A(0));u32 r=mod_load(c,n);if(!r)r=has(n,"d3d11")?HAVE_D11:0x70000002;say("LoadLibrary %s -> %x",n,r);if(!r)lerr=126;RET(r,1)}extern const SYSIMP d3dx_procs[];void i_srand(CPU*c);void i_XInputGetState(CPU*c);void i_XInputSetState(CPU*c);
N(SHGetFolderPathA){if(A(4)){snprintf(S_(A(4)),260,"%s\\userdata",sys_vdir);}RET(0,5)}
void i_nvapi_QueryInterface(CPU*c);N(GetProcAddress){static const struct{const char*n;FN f;}P[]={{"nvapi_QueryInterface",i_nvapi_QueryInterface},{"Direct3DCreate9",i_Direct3DCreate9},HDR_PROCS{"CreateWaitableTimerExW",i_CreateWaitableTimerExW},{"DirectInput8Create",i_DirectInput8Create},{"DebugSetMute",i_ret0_1},{"srand",i_srand},{"SHGetFolderPathA",i_SHGetFolderPathA},{"XInputGetState",i_XInputGetState},{"XInputSetState",i_XInputSetState},{"SetProcessDPIAware",i_ret1_0},{0,0}};const char*n=A(1)>65535?S_(A(1)):"#";u32 r=0;if(A(0)&&mod_at(A(0))==A(0)){r=mod_export(A(0),A(1));if(!r)lerr=127;say("GetProcAddress %s of %s -> %x",n,mod_path(A(0)),r);RET(r,2)}for(int i=0;P[i].n;i++)if(!strcmp(P[i].n,n)&&!HDR_OFF(n))r=sys_code(P[i].f,P[i].n);for(int i=0;!r&&d3dx_procs[i].name;i++)if(!strcmp(d3dx_procs[i].name,n))r=sys_code(d3dx_procs[i].f,d3dx_procs[i].name);say("GetProcAddress %s -> %x",n,r);if(!r)lerr=127;(void)lib;RET(r,2)}
void sys_cpu_info(void);void sys_init(const char*g,const char*w){hm=pl_mutex();hc=pl_cond();
#ifndef _WIN32
 dm=pl_mutex();
#endif
{const char*t=getenv("USM_TICKS");tickb=t?(u32)strtoul(t,0,0):pl_uptime_ms();}tick0=pl_ns();say("clock starts at %u",tickb);snprintf(sys_gdir,600,"%s",g);snprintf(sys_wdir,600,"%s",w);
#ifdef _WIN32
 snprintf(vdir,600,"%s",g);for(char*p=vdir;*p;p++)if(*p=='/')*p='\\';
#else
 strcpy(vdir,"C:\\USM");
#endif
 sys_mem_init();rload();sys_cpu_info();sys_crt_init();}

#include "kern_mod.inc"
