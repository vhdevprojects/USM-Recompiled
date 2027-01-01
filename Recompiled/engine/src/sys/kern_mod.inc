// KERNEL32 for the DLL of a mod (what the game itself does not use). Included at the end of kern.c, uses its handles and paths.
#define R64(v,n) {u64 q_=(u64)(v);c->r[0]=(u32)q_;c->r[2]=(u32)(q_>>32);c->r[4]+=4+4*(n);return;}
extern u32 g_modbase,g_modsize;
static char*wpath(u32 w,char*o){const u16*s=GP(w);int i=0;for(;s&&s[i]&&i<1190;i++)o[i]=(char)(s[i]<256?s[i]:'?');o[i]=0;return o;}
static u32 tlsn;N(TlsAlloc){pl_lock(hm);u32 i=tlsn++;pl_unlock(hm);RET(i<96?i:0xffffffffu,0)} N(TlsGetValue){lerr=0;RET(A(0)<96?LD32(c->fsbase+0x800+4*A(0)):0,1)} N(TlsSetValue){if(A(0)<96)ST32(c->fsbase+0x800+4*A(0),A(1));RET(A(0)<96,2)}
N(AcquireSRWLockExclusive){u32 p=A(0);for(int i=0;CMPXCHG32(p,0,1);i++){if(i<200)_mm_pause();else if(i<400)pl_yield();else pl_sleep(1);}RET(0,1)} N(ReleaseSRWLockExclusive){XCHG32(A(0),0);RET(0,1)} N(TryAcquireSRWLockExclusive)RET(CMPXCHG32(A(0),0,1)==0,1)
N(TryEnterCriticalSection){u32 p=A(0),id=pl_tid();if(LD32(p+12)==id){ST32(p+8,LD32(p+8)+1);RET(1,1)}if(CMPXCHG32(p+12,0,id))RET(0,1)ST32(p+8,1);RET(1,1)}
N(CreateSemaphoreA){u32 h=hnew(K_SEM);HX(h)->sig=A(1);RET(h,4)} N(ReleaseSemaphore){HO*o=HX(A(0));if(!o||o->k!=K_SEM)RET(0,3)pl_lock(hm);if(A(2))ST32(A(2),o->sig);o->sig+=A(1);pl_wake(hc);pl_unlock(hm);RET(1,3)}
N(ResetEvent)RET(setev(A(0),0),1)
N(WaitForMultipleObjects){u32 n=A(0),v=A(1),all=A(2),ms=A(3);u64 end=pl_ns()+(u64)ms*1000000u;pl_lock(hm);for(;;){u32 k=0;if(!all){for(;k<n;k++){HO*o=HX(LD32(v+4*k));if(o&&take(o)){pl_unlock(hm);RET(k,4)}}}else{for(;k<n;k++){HO*o=HX(LD32(v+4*k));if(o&&!(o->k==K_THREAD?o->t->done:o->k==K_MUTEX?!o->own||o->own==pl_tid():o->sig))break;}if(k==n){for(k=0;k<n;k++){HO*o=HX(LD32(v+4*k));if(o)take(o);}pl_unlock(hm);RET(0,4)}}
  u32 w=0xffffffffu;if(ms!=w){u64 t=pl_ns();if(t>=end){pl_unlock(hm);RET(0x102,4)}w=(u32)((end-t+999999)/1000000u);}pl_wait(hc,hm,w);}}
N(GetCurrentThread)RET(-2,0) N(GetThreadPriority)RET(0,1) N(DuplicateHandle){u32 s=A(1),h=s;if(s==0xfffffffeu){h=hnew(K_THREAD);HX(h)->t=me();}else if(HX(s)&&HX(s)->k==K_THREAD){h=hnew(K_THREAD);HX(h)->t=HX(s)->t;}if(A(3))ST32(A(3),h);RET(1,7)}
N(GetExitCodeThread){HO*o=HX(A(0));if(!o||!o->t)RET(0,2)ST32(A(1),o->t->done?o->t->code:259);RET(1,2)} N(TerminateProcess){say("TerminateProcess(%u)",A(1));sys_exit((int)A(1));}
N(GetProcessAffinityMask){int n=pl_ncpu();u32 m=n>31?0xffffffffu:(1u<<n)-1;ST32(A(1),m);ST32(A(2),m);RET(1,3)}
N(GetEnvironmentVariableA){const char*v=getenv(S_(A(0)));if(!v){lerr=203;RET(0,3)}u32 n=(u32)strlen(v);if(n>=A(2))RET(n+1,3)strcpy(S_(A(1)),v);RET(n,3)}
N(SetEnvironmentVariableA){
#ifdef _WIN32
 _putenv_s(S_(A(0)),A(1)?S_(A(1)):"");
#else
 if(A(1))setenv(S_(A(0)),S_(A(1)),1);else unsetenv(S_(A(0)));
#endif
 RET(1,2)}
N(GetTickCount64)R64((pl_ns()-tick0)/1000000u,0)
#ifdef _WIN32
__declspec(dllimport) int __stdcall GlobalMemoryStatusEx(void*);
#else
#include <unistd.h>
#endif
N(GlobalMemoryStatusEx){u8*o=GP(A(0));
#ifdef _WIN32
 GlobalMemoryStatusEx(o);
#else
 memset(o+4,0,60);const u64 pg=(u64)sysconf(_SC_PAGESIZE);u64 v[7]={(u64)sysconf(_SC_PHYS_PAGES)*pg,(u64)sysconf(_SC_AVPHYS_PAGES)*pg,0,0,4ull<<30,3ull<<30,0};{FILE*f=fopen("/proc/meminfo","r");char l[200];unsigned long long k;while(f&&fgets(l,200,f))if(sscanf(l,"MemAvailable: %llu",&k)==1)v[1]=k<<10;if(f)fclose(f);}v[2]=v[0];v[3]=v[1];memcpy(o+8,v,56);
#endif
 RET(1,1)}
N(GetProcessHeaps){if(A(0))ST32(A(1),0x1000);RET(1,2)} N(GetProcessHandleCount){ST32(A(1),200);RET(1,2)}
N(GetProcessTimes){u64 z=0,u=(pl_ns()-tick0)/100;for(int i=1;i<5;i++)memcpy(GP(A(i)),i==4?&u:&z,8);RET(1,5)}
// ---- files
N(CreateDirectoryW){char w[1200],q[1200];if(sys_find(wpath(A(0),w),q,1200,1)){lerr=183;RET(0,2)}RET(pl_mkdir(q),2)}
N(DeleteFileW){char w[1200],q[1200];if(!sys_find(wpath(A(0),w),q,1200,0)){lerr=2;RET(0,1)}RET(pl_del(q),1)}
static u32 attr(const char*g,PLD*d){char q[1200];memset(d,0,sizeof*d);if(!sys_find(g,q,1200,0)||!pl_stat(q,d)){lerr=2;return 0xffffffffu;}return d->dir?16:d->ro?33:32;}
N(GetFileAttributesW){char w[1200];PLD d;RET(attr(wpath(A(0),w),&d),1)}
N(GetFileAttributesExA){PLD d;u32 a=attr(S_(A(0)),&d),o=A(2);if(a==0xffffffffu)RET(0,3)ST32(o,a);ST64(o+4,d.ctime);ST64(o+12,d.atime);ST64(o+20,d.mtime);ST32(o+28,(u32)(d.size>>32));ST32(o+32,(u32)d.size);RET(1,3)}
static int copyfile(const char*a,const char*b){FILE*f=fopen(a,"rb"),*g=f?fopen(b,"wb"):0;if(!g){if(f)fclose(f);return 0;}static char t[65536];size_t n;int ok=1;pl_lock(hm);while((n=fread(t,1,65536,f)))if(fwrite(t,1,n,g)!=n)ok=0;pl_unlock(hm);fclose(f);if(fclose(g))ok=0;return ok;}
static int mvfile(const char*a,const char*b,u32 fl){char p[1200],q[1200];if(!sys_find(a,p,1200,0)){lerr=2;return 0;}int there=sys_find(b,q,1200,1);if(there&&!(fl&1)){lerr=183;return 0;}if(!strcmp(p,q))return 1;if(there)pl_del(q);if(!rename(p,q))return 1;int ok=copyfile(p,q);if(ok)pl_del(p);return ok;}
N(MoveFileExA)RET(mvfile(S_(A(0)),S_(A(1)),A(2)),3) N(MoveFileExW){char a[1200],b[1200];RET(mvfile(wpath(A(0),a),wpath(A(1),b),A(2)),3)}
N(ReplaceFileA){char q[1200];if(A(2)){if(sys_find(S_(A(0)),q,1200,0))mvfile(S_(A(0)),S_(A(2)),1);}RET(mvfile(S_(A(1)),S_(A(0)),1),6)}
N(FlushFileBuffers)RET(1,1) N(CompareFileTime){u64 a=LD64(A(0)),b=LD64(A(1));RET(a<b?-1:a>b,2)} N(GetFinalPathNameByHandleA)RET(0,4)
N(WritePrivateProfileStringA_mod){if(!A(0))RET(0,4)// (section, key, value, file)
 char q[1200],t[1200];int have=sys_find(S_(A(3)),q,1200,1);snprintf(t,1200,"%s.new",q);FILE*f=have?fopen(q,"rb"):0,*g=fopen(t,"wb");if(!g){if(f)fclose(f);RET(0,4)}const char*sc=S_(A(0)),*k=A(1)?S_(A(1)):0,*v=A(2)?S_(A(2)):0;char l[4000];int in=0,done=0;
 while(f&&fgets(l,4000,f)){char*p=l;while(*p==32||*p==9)p++;if(*p=='['){char*e=strchr(p,']');if(in&&!done&&k&&v){fprintf(g,"%s=%s\r\n",k,v);done=1;}in=e&&(size_t)(e-p-1)==strlen(sc)&&ieq(p+1,sc,strlen(sc));if(in&&!k)continue;}else if(in){if(!k)continue;char*e=strchr(p,'=');if(e&&*p!=';'&&!done){char*w=e;while(w>p&&(w[-1]==32||w[-1]==9))w--;if((size_t)(w-p)==strlen(k)&&ieq(p,k,strlen(k))){if(v)fprintf(g,"%.*s=%s\r\n",(int)(w-p),p,v);done=1;continue;}}}fputs(l,g);}
 if(!done&&k&&v){if(!in)fprintf(g,"[%s]\r\n",sc);fprintf(g,"%s=%s\r\n",k,v);}if(f)fclose(f);fclose(g);if(have)pl_del(q);RET(rename(t,q)==0,4)}
// ---- text
static u32 utf8(const char*s,int n,u16*o,u32 cap){u32 k=0;for(int i=0;i<n;){u32 b=(u8)s[i++];if(b>=0xc0){int m=b>=0xf0?3:b>=0xe0?2:1;b&=0x3f>>m;while(m--&&i<n&&((u8)s[i]&0xc0)==0x80)b=b<<6|((u8)s[i++]&63);}if(b>0xffff){if(cap){if(k+2>cap)return 0;o[k]=(u16)(0xd7c0+(b>>10));o[k+1]=(u16)(0xdc00|(b&1023));}k+=2;}else{if(cap){if(k>=cap)return 0;o[k]=(u16)b;}k++;}}return k;}
static const u16 W1252[32]={0x20ac,0x81,0x201a,0x192,0x201e,0x2026,0x2020,0x2021,0x2c6,0x2030,0x160,0x2039,0x152,0x8d,0x17d,0x8f,0x90,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,0x2dc,0x2122,0x161,0x203a,0x153,0x9d,0x17e,0x178};
N(MultiByteToWideChar){const char*s=S_(A(2));int n=(i32)A(3);if(n<0)n=(int)strlen(s)+1;u16*o=GP(A(4));u32 cap=A(5);if(A(0)==65001)RET(utf8(s,n,o,cap),6)if(!cap)RET(n,6)if((u32)n>cap)RET(0,6)for(int i=0;i<n;i++){u8 b=(u8)s[i];o[i]=b>=0x80&&b<0xa0?W1252[b-0x80]:b;}RET(n,6)}
N(WideCharToMultiByte_mod){const u16*w=GP(A(2));int n=(i32)A(3);if(n<0){n=0;while(w[n])n++;n++;}char*o=S_(A(4));u32 cap=A(5),k=0;for(int i=0;i<n;i++){char t[4];int m=0;u32 b=w[i];if(A(0)==65001){if(b>=0xd800&&b<0xdc00&&i+1<n){b=0x10000+((b-0xd800)<<10)+(w[++i]-0xdc00);}if(b<0x80)t[m++]=(char)b;else if(b<0x800){t[m++]=(char)(0xc0|b>>6);t[m++]=(char)(0x80|(b&63));}else if(b<0x10000){t[m++]=(char)(0xe0|b>>12);t[m++]=(char)(0x80|(b>>6&63));t[m++]=(char)(0x80|(b&63));}else{t[m++]=(char)(0xf0|b>>18);t[m++]=(char)(0x80|(b>>12&63));t[m++]=(char)(0x80|(b>>6&63));t[m++]=(char)(0x80|(b&63));}}
  else{t[0]='?';m=1;if(b<0x80||(b>=0xa0&&b<256))t[0]=(char)b;else for(int j=0;j<32;j++)if(W1252[j]==b)t[0]=(char)(0x80+j);}
  if(cap){if(k+m>cap){lerr=122;RET(0,8)}memcpy(o+k,t,m);}k+=m;}RET(k,8)}
N(lstrcmpW){const u16*a=GP(A(0)),*b=GP(A(1));while(*a&&*a==*b)a++,b++;RET(*a<*b?-1:*a>*b,2)} N(lstrcpynW){u16*d=GP(A(0));const u16*s=GP(A(1));int n=(i32)A(2);while(--n>0&&*s)*d++=*s++;*d=0;RET(A(0),3)}
// ---- modules, process
static int modpath(u32 h,char*q){return mod_at(h)==h&&h?snprintf(q,700,"%s",mod_path(h)):snprintf(q,700,"%s\\USM.exe",vdir);}
N(LoadLibraryExA){const char*n=S_(A(0));u32 r=mod_load(c,n);say("LoadLibraryEx %s -> %x",n,r);if(!r)lerr=126;RET(r,3)}
N(GetModuleFileNameA_mod){char q[700];int n=modpath(A(0),q);if((u32)n>=A(2))n=A(2)-1;q[n]=0;strcpy(S_(A(1)),q);RET(n,3)} N(GetModuleFileNameW){char q[700];int n=modpath(A(0),q);if((u32)n>=A(2))n=A(2)-1;u16*o=GP(A(1));for(int i=0;i<n;i++)o[i]=(u8)q[i];o[n]=0;RET(n,3)}
N(GetModuleHandleExA){u32 a=A(1),r=0;if(A(0)&4)r=mod_at(a)?mod_at(a):a-0x400000<0x591000?0x400000:a>=0xffe00000u?0x70000001:0;else r=a?(mod_named(S_(a))?mod_named(S_(a)):0x70000001):0x400000;ST32(A(2),r);RET(r!=0,3)}
N(RaiseException){say("RaiseException %x",A(0));if(A(0)!=0x406D1388)sys_exit(76);RET(0,4)} N(AddVectoredExceptionHandler)RET(1,2) N(VirtualProtect){if(A(3))ST32(A(3),0x40);RET(1,4)}
static u32 cmdl,cmdw;static void cmds(void){if(!cmdl){const char*s="USM.exe -x";cmdw=sys_malloc(64,16);for(int i=0;i<=(int)strlen(s);i++)ST16(cmdw+2*i,s[i]);cmdl=sys_malloc(32,16);strcpy(S_(cmdl),s);}}
N(GetCommandLineA){cmds();RET(cmdl,0)} N(GetCommandLineW){cmds();RET(cmdw,0)} u32 sys_cmdline(void){cmds();return cmdl;}
N(GetLogicalProcessorInformation){int n=pl_ncpu(),k=n>1?n/2:1;u32 need=24*k;if(!A(0)||LD32(A(1))<need){ST32(A(1),need);lerr=122;RET(0,2)}memset(GP(A(0)),0,need);for(int i=0;i<k;i++){ST32(A(0)+24*i,n>1&&i<16?3u<<(2*i):1);ST8(A(0)+24*i+8,1);}ST32(A(1),need);RET(1,2)}
N(CreateProcessW){u32 p=sys_restart(),i=A(9);say("the program starts anew: %u",p);if(i){ST32(i,0);ST32(i+4,0);ST32(i+8,p);ST32(i+12,0);}lerr=p?0:5;RET(p!=0,10)}

// what the mod asks the registry about the processor
#ifdef _MSC_VER
#include <intrin.h>
#define CPUID_(r,l) __cpuid(r,(int)(l))
#else
#include <cpuid.h>
#define CPUID_(r,l) __cpuid(l,r[0],r[1],r[2],r[3])
#endif
#ifdef _WIN32
__declspec(dllimport) long __stdcall RegGetValueA(void*,const char*,const char*,unsigned long,unsigned long*,void*,unsigned long*);
#endif
void sys_cpu_info(void){static const char K_[]="HKLM\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";char b[49]={0};for(u32 i=0;i<3;i++){int r[4]={0};CPUID_(r,0x80000002u+i);memcpy(b+16*i,r,16);}int n=(int)strlen(b);while(n&&b[n-1]==32)b[--n]=0;char*s=b;while(*s==32)s++;sys_regset(K_,"ProcessorNameString",1,s,(u32)strlen(s)+1);u32 mhz=0;
#ifdef _WIN32
 unsigned long z=4;RegGetValueA((void*)(intptr_t)(int)0x80000002,K_+5,"~MHz",0x10,0,&mhz,&z);
#else
 FILE*f=fopen("/proc/cpuinfo","r");char l[300];while(f&&fgets(l,300,f))if(!strncmp(l,"cpu MHz",7)&&strchr(l,':')){u32 v=(u32)atof(strchr(l,':')+1);if(v>mhz)mhz=v;}if(f)fclose(f);
#endif
 sys_regset(K_,"~MHz",4,&mhz,4);}
// readers count in steps of 16, a writer is 1
N(AcquireSRWLockShared){u32 p=A(0);for(int i=0;;i++){u32 v=LD32(p);if(!(v&1)&&CMPXCHG32(p,v,v+16)==v)break;if(i<200)_mm_pause();else if(i<400)pl_yield();else pl_sleep(1);}RET(0,1)}
N(ReleaseSRWLockShared){u32 p=A(0);for(;;){u32 v=LD32(p);if(CMPXCHG32(p,v,v-16)==v)break;}RET(0,1)}
N(CopyFileA){char p[1200],q[1200];if(!sys_find(S_(A(0)),p,1200,0)){lerr=2;RET(0,3)}int there=sys_find(S_(A(1)),q,1200,1);if(there&&A(2)){lerr=80;RET(0,3)}RET(!strcmp(p,q)||copyfile(p,q),3)}
N(GetPrivateProfileSectionNamesA){char q[1200],l[2000];u32 o=A(0),cap=A(1),n=0;if(cap<2)RET(0,3)FILE*h=sys_find(S_(A(2)),q,1200,0)?fopen(q,"r"):0;while(h&&fgets(l,2000,h)){char*p=l;while(*p==32||*p==9)p++;char*e=*p=='['?strchr(p,']'):0;if(!e)continue;u32 k=(u32)(e-p-1);if(n+k+2>cap){n=cap-2;break;}memcpy(GP(o+n),p+1,k);ST8(o+n+k,0);n+=k+1;}if(h)fclose(h);if(!n){ST8(o,0);}ST8(o+n,0);RET(n?n-1:0,3)}
