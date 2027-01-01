// Runs the scripts of the translator without Node: QuickJS-ng plus the few functions prelude.js builds on.
// usm-translator SCRIPT.js [arguments]      the current folder is the one the scripts expect (work/tr)
#include "quickjs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <wchar.h>
#else
#include <dirent.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#endif
static const char prelude[]={
#embed "prelude.js"
,0};
#define FN(n) static JSValue n(JSContext*c,JSValueConst self,int argc,JSValueConst*v)
static JSValue err(JSContext*c,const char*w,const char*p){return JS_ThrowPlainError(c,"%s: %s",w,p);}
#ifdef _WIN32
static wchar_t*W(const char*s){int n=MultiByteToWideChar(CP_UTF8,0,s,-1,0,0);wchar_t*r=malloc(n*2);MultiByteToWideChar(CP_UTF8,0,s,-1,r,n);return r;}
static FILE*op(const char*p,int wr){wchar_t*w=W(p);FILE*f=_wfopen(w,wr?L"wb":L"rb");free(w);return f;}
static int kind(const char*p){wchar_t*w=W(p);DWORD a=GetFileAttributesW(w);free(w);return a==INVALID_FILE_ATTRIBUTES?0:a&FILE_ATTRIBUTE_DIRECTORY?2:1;}
static void mk(const char*p){wchar_t*w=W(p);CreateDirectoryW(w,0);free(w);}
static void rmf(const char*p){wchar_t*w=W(p);DeleteFileW(w);free(w);}
static int mv(const char*a,const char*b){wchar_t*x=W(a),*y=W(b);int ok=0;for(int i=0;i<40&&!ok;i++){ok=MoveFileExW(x,y,MOVEFILE_REPLACE_EXISTING);if(!ok)Sleep(50);}free(x);free(y);return ok;}
static double now(void){LARGE_INTEGER a,f;QueryPerformanceCounter(&a);QueryPerformanceFrequency(&f);return a.QuadPart*1000.0/f.QuadPart;}
#else
static FILE*op(const char*p,int wr){return fopen(p,wr?"wb":"rb");}
static int kind(const char*p){struct stat s;return stat(p,&s)?0:S_ISDIR(s.st_mode)?2:1;}
static void mk(const char*p){mkdir(p,0755);}
static void rmf(const char*p){unlink(p);}
static int mv(const char*a,const char*b){return!rename(a,b);}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
#endif
static JSValue buf(JSContext*c,char*b,size_t n){JSValue r=JS_NewArrayBufferCopy(c,(uint8_t*)b,n);free(b);return r;}
static char*slurp(const char*p,size_t*n){FILE*f=op(p,0);if(!f)return 0;fseek(f,0,SEEK_END);long l=ftell(f);if(l<0){fclose(f);return 0;}fseek(f,0,SEEK_SET);char*b=malloc(l+1);*n=fread(b,1,l,f);b[*n]=0;fclose(f);return b;}
FN(h_read){const char*p=JS_ToCString(c,v[0]);size_t n;char*b=kind(p)==1?slurp(p,&n):0;JSValue r=b?buf(c,b,n):err(c,"cannot read",p);JS_FreeCString(c,p);return r;}
#ifdef _WIN32
#define PID GetCurrentProcessId
#else
#define PID getpid
#endif
FN(h_write){const char*p=JS_ToCString(c,v[0]);size_t n;uint8_t*b=JS_GetArrayBuffer(c,&n,v[1]);int64_t o=0,l=-1;JS_ToInt64(c,&o,v[2]);JS_ToInt64(c,&l,v[3]);if(l<0)l=n-o;
 char*t=malloc(strlen(p)+20);sprintf(t,"%s.%u.new",p,(unsigned)PID());// complete first, then in the place of the old one
 FILE*f=op(t,1);int ok=f&&(!l||fwrite(b+o,1,l,f)==(size_t)l);if(f&&fclose(f))ok=0;ok=ok&&mv(t,p);free(t);JSValue r=ok?JS_UNDEFINED:err(c,"cannot write",p);JS_FreeCString(c,p);return r;}
FN(h_decode){size_t n;uint8_t*b=JS_GetArrayBuffer(c,&n,v[0]);int64_t o,l;JS_ToInt64(c,&o,v[1]);JS_ToInt64(c,&l,v[2]);if(!JS_ToBool(c,v[3]))return JS_NewStringLen(c,(char*)b+o,l);
 char*t=malloc(l*2+1),*q=t;for(int64_t i=0;i<l;i++){uint8_t x=b[o+i];if(x<128)*q++=x;else{*q++=0xc0|x>>6;*q++=0x80|(x&63);}}JSValue r=JS_NewStringLen(c,t,q-t);free(t);return r;}
FN(h_encode){size_t n;const char*s=JS_ToCStringLen(c,&n,v[0]);char*t=malloc(n+1);size_t k=0;if(JS_ToBool(c,v[1])){for(size_t i=0;i<n;i++){uint8_t x=s[i];if(x<128)t[k++]=x;else if(x<0xe0){t[k++]=(x&3)<<6|(s[i+1]&63);i++;}else{t[k++]='?';while(i+1<n&&(s[i+1]&0xc0)==0x80)i++;}}}else{memcpy(t,s,n);k=n;}JS_FreeCString(c,s);return buf(c,t,k);}
FN(h_kind){const char*p=JS_ToCString(c,v[0]);int k=kind(p);JS_FreeCString(c,p);return JS_NewInt32(c,k);}
FN(h_size){const char*p=JS_ToCString(c,v[0]);FILE*f=op(p,0);long l=0;if(f){fseek(f,0,SEEK_END);l=ftell(f);fclose(f);}JS_FreeCString(c,p);return JS_NewInt64(c,l);}
FN(h_mkdir){const char*p=JS_ToCString(c,v[0]);char*t=strdup(p);for(char*q=t+1;*q;q++)if((*q=='/'||*q=='\\')&&q[-1]!=':'){char k=*q;*q=0;mk(t);*q=k;}mk(t);JSValue r=kind(p)==2?JS_UNDEFINED:err(c,"cannot create folder",p);free(t);JS_FreeCString(c,p);return r;}
FN(h_unlink){const char*p=JS_ToCString(c,v[0]);rmf(p);JS_FreeCString(c,p);return JS_UNDEFINED;}
FN(h_list){const char*p=JS_ToCString(c,v[0]);JSValue a=JS_NewArray(c);uint32_t k=0;
#ifdef _WIN32
 char q[2048];snprintf(q,sizeof q,"%s/*",p);wchar_t*w=W(q);WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW(w,&d);free(w);if(h!=INVALID_HANDLE_VALUE){do{char n[1024];WideCharToMultiByte(CP_UTF8,0,d.cFileName,-1,n,sizeof n,0,0);if(strcmp(n,".")&&strcmp(n,".."))JS_SetPropertyUint32(c,a,k++,JS_NewString(c,n));}while(FindNextFileW(h,&d));FindClose(h);}
#else
 DIR*d=opendir(p);if(d){struct dirent*e;while((e=readdir(d)))if(strcmp(e->d_name,".")&&strcmp(e->d_name,".."))JS_SetPropertyUint32(c,a,k++,JS_NewString(c,e->d_name));closedir(d);}
#endif
 JS_FreeCString(c,p);return a;}
FN(h_print){size_t n;const char*s=JS_ToCStringLen(c,&n,v[0]);fwrite(s,1,n,stdout);fflush(stdout);JS_FreeCString(c,s);return JS_UNDEFINED;}
FN(h_env){const char*s=JS_ToCString(c,v[0]);
#ifdef _WIN32
 wchar_t*w=W(s),b[4096];DWORD n=GetEnvironmentVariableW(w,b,4096);free(w);JSValue r=JS_UNDEFINED;if(n&&n<4096){char t[12288];WideCharToMultiByte(CP_UTF8,0,b,-1,t,sizeof t,0,0);r=JS_NewString(c,t);}
#else
 const char*e=getenv(s);JSValue r=e?JS_NewString(c,e):JS_UNDEFINED;
#endif
 JS_FreeCString(c,s);return r;}
FN(h_now){return JS_NewFloat64(c,now());}
FN(h_exit){int k=0;JS_ToInt32(c,&k,v[0]);fflush(stdout);_Exit(k);}
FN(h_eval){size_t n;const char*s=JS_ToCStringLen(c,&n,v[0]),*f=JS_ToCString(c,v[1]);JSValue r=JS_Eval(c,s,n,f,JS_EVAL_TYPE_GLOBAL);JS_FreeCString(c,s);JS_FreeCString(c,f);return r;}
static int run(int argc,char**argv){
 if(argc<2){puts("usm-translator SCRIPT.js [arguments]");return 2;}
 JSRuntime*r=JS_NewRuntime();JS_SetMaxStackSize(r,24<<20);JS_SetGCThreshold(r,(size_t)-1);// everything is freed at the end anyway
 JSContext*c=JS_NewContext(r);JSValue h=JS_NewObject(c),a=JS_NewArray(c),g=JS_GetGlobalObject(c);
 for(int i=1;i<argc;i++)JS_SetPropertyUint32(c,a,i-1,JS_NewString(c,argv[i]));JS_SetPropertyStr(c,h,"args",a);
#define A(n,k) JS_SetPropertyStr(c,h,#n,JS_NewCFunction(c,h_##n,#n,k));
 A(read,1)A(write,4)A(decode,4)A(encode,2)A(kind,1)A(size,1)A(mkdir,1)A(unlink,1)A(list,1)A(print,1)A(env,1)A(now,0)A(exit,1)A(eval,2)
 JS_SetPropertyStr(c,g,"__h",h);JSValue v=JS_Eval(c,prelude,strlen(prelude),"prelude.js",JS_EVAL_TYPE_GLOBAL);int bad=0;
 if(JS_IsException(v)){JSValue e=JS_GetException(c);const char*s=JS_ToCString(c,e);fprintf(stderr,"%s\n",s?s:"error");JSValue k=JS_GetPropertyStr(c,e,"stack");const char*q=JS_ToCString(c,k);if(q)fprintf(stderr,"%s\n",q);bad=1;}
 fflush(stdout);fflush(stderr);_Exit(bad);}
#ifdef _WIN32
struct a{int n;char**v;};static DWORD WINAPI th(void*p){struct a*x=p;run(x->n,x->v);return 0;}
int wmain(int n,wchar_t**w){char**v=malloc((n+1)*sizeof*v);for(int i=0;i<n;i++){int k=WideCharToMultiByte(CP_UTF8,0,w[i],-1,0,0,0,0);v[i]=malloc(k);WideCharToMultiByte(CP_UTF8,0,w[i],-1,v[i],k,0,0);}
 struct a x={n,v};if(n<2)return run(n,v);WaitForSingleObject(CreateThread(0,32<<20,th,&x,STACK_SIZE_PARAM_IS_A_RESERVATION,0),INFINITE);return 1;}
#else
#include <pthread.h>
struct a{int n;char**v;};static void*th(void*p){struct a*x=p;run(x->n,x->v);return 0;}
int main(int n,char**v){struct a x={n,v};pthread_t t;pthread_attr_t a;pthread_attr_init(&a);pthread_attr_setstacksize(&a,32<<20);pthread_create(&t,&a,th,&x);pthread_join(t,0);return 1;}
#endif
