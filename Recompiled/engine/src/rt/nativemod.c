// nativemod.c: does a mod that is on bring a renderer of its own? The program itself has none and names none: without such a mod it stays the original game.
// Asked is mods\*\mod.json with "native": {"win64": "world/x.dll", "api": 1, "dxvk": true, "off_when": {"file","section","key","is","old_key","old_is"}}; "On" = its DLL is one of
// the mods this program was built with (mods[] in mkmods.js, the launcher builds that anew at every change). Paths only inside of the folder of the mod.
// "setup": {"out": "built/city.bin"}: what the launcher makes on the PC of the player; without that file the renderer is not started
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sys/sys.h"
#include "nativemod.h"
void say(const char*f,...);extern char g_gamedir[];u32 mod_named(const char*);
#ifdef _WIN32
#define DS "\\"
#define NATIVE_KEY "native.win64"
#else
#include <strings.h>
#include <sys/stat.h>
#include <dirent.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define DS "/"
#define NATIVE_KEY "native.linux64"
#endif
typedef struct{char k[96],v[400];}KV;typedef struct{const char*p;KV*o;int n,bad;}J;enum{MAXKV=200};
static void ws(J*j){while(*j->p==' '||*j->p=='\n'||*j->p=='\r'||*j->p=='\t')j->p++;}
static void str(J*j,char*o,int m){int n=0;if(*j->p!='"'){j->bad=1;*o=0;return;}j->p++;while(*j->p&&*j->p!='"'){char c=*j->p++;if(c=='\\'){c=*j->p;if(!c)break;j->p++;if(c=='n')c='\n';else if(c=='u'){for(int i=0;i<4&&*j->p&&*j->p!='"';i++)j->p++;c='?';}}if(n<m-1)o[n++]=c;}o[n]=0;if(*j->p=='"')j->p++;else j->bad=1;}
static void val(J*j,const char*k,int deep){ws(j);if(j->bad||deep>12){j->bad=1;return;}const char c=*j->p;if(c=='{'||c=='['){const char e=c=='{'?'}':']';j->p++;ws(j);if(*j->p==e){j->p++;return;}for(int i=0;!j->bad;i++){char q[96],w[96];ws(j);
  if(c=='{'){str(j,w,sizeof w);ws(j);if(*j->p!=':'){j->bad=1;return;}j->p++;}else snprintf(w,sizeof w,"%d",i);snprintf(q,sizeof q,"%s%s%s",k,*k?".":"",w);val(j,q,deep+1);ws(j);if(*j->p==','){j->p++;continue;}if(*j->p==e){j->p++;return;}j->bad=1;}return;}
 KV t;snprintf(t.k,sizeof t.k,"%s",k);if(c=='"')str(j,t.v,sizeof t.v);else{int n=0;while(*j->p&&!strchr(",}] \r\n\t",*j->p)&&n<60)t.v[n++]=*j->p++;t.v[n]=0;if(!n)j->bad=1;}if(j->n<MAXKV)j->o[j->n++]=t;}
static const char*get(const J*j,const char*k){for(int i=0;i<j->n;i++)if(!strcmp(j->o[i].k,k))return j->o[i].v;return 0;}
static int inside(const char*p){if(!*p||*p=='/')return 0;for(const char*s=p;*s;s++)if(strchr("\\:*?\"<>|",*s)||(unsigned char)*s<32)return 0;for(const char*s=p;s;){const char*e=strchr(s,'/');size_t n=e?(size_t)(e-s):strlen(s);if(!n||(n==1&&*s=='.')||(n==2&&s[0]=='.'&&s[1]=='.'))return 0;s=e?e+1:0;}return 1;}
#ifdef _WIN32
static int there(const char*p){const DWORD a=GetFileAttributesA(p);return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);}
#else
static int there(const char*p){struct stat s;return !stat(p,&s)&&S_ISREG(s.st_mode);}
#endif
// value of a key in an ini file beside the game. 1: found and not empty, not "auto"
static int ini(const char*file,const char*sec,const char*key,char*o,int m){char q[1400],l[500],s[80]="";int hit=0;snprintf(q,sizeof q,"%s" DS "%s",g_gamedir,file);FILE*f=fopen(q,"r");while(f&&!hit&&fgets(l,sizeof l,f)){char*a=l;if(!strncmp(a,"\xEF\xBB\xBF",3))a+=3;a+=strspn(a," \t");if(*a=='['){sscanf(a+1,"%79[^]]",s);continue;}if(*a==';'||_stricmp(s,sec))continue;char*e=strchr(a,'=');if(!e)continue;
  char*b=e;while(b>a&&strchr(" \t",b[-1]))b--;if((size_t)(b-a)!=strlen(key)||_strnicmp(a,key,b-a))continue;e++;e+=strspn(e," \t");e[strcspn(e,";\r\n")]=0;size_t n=strlen(e);while(n&&strchr(" \t",e[n-1]))e[--n]=0;snprintf(o,m,"%s",e);hit=1;}if(f)fclose(f);return hit&&*o&&_stricmp(o,"auto");}
static nativemod N;
static int one(const char*name){char q[1400];snprintf(q,sizeof q,"%s" DS "mods" DS "%s" DS "mod.json",g_gamedir,name);FILE*f=fopen(q,"rb");if(!f)return 0;static char t[65537];size_t n=fread(t,1,65536,f);fclose(f);t[n]=0;if(n==65536)return 0;
 J j={t,(KV*)malloc(MAXKV*sizeof(KV)),0,0};if(!strncmp(t,"\xEF\xBB\xBF",3))j.p+=3;val(&j,"",0);int r=0;const char*d=get(&j,NATIVE_KEY),*m=get(&j,"dll.win32"),*a=get(&j,"native.api"),*o=get(&j,"setup.out");if(!m)m=get(&j,"dll");
 if(!d)goto out;if(j.bad){say("[native] %s: mod.json cannot be read",name);goto out;}if(!m||!mod_named(m)){say("[native] %s: the mod is not on",name);goto out;}if(!inside(d)||(o&&!inside(o))){say("[native] %s: a path leaves the folder of the mod",name);goto out;}
 r=1;memset(&N,0,sizeof N);snprintf(N.folder,sizeof N.folder,"%s" DS "mods" DS "%s",g_gamedir,name);snprintf(N.dll,sizeof N.dll,"%.500s" DS "%.190s",N.folder,d);for(char*s=N.dll+strlen(g_gamedir);*s;s++)if(*s=='/')*s=DS[0];const char*x=get(&j,"native.dxvk");N.dxvk=x&&!strcmp(x,"true");
 {const char*F=get(&j,"native.off_when.file"),*S=get(&j,"native.off_when.section"),*K=get(&j,"native.off_when.key"),*I=get(&j,"native.off_when.is"),*K0=get(&j,"native.off_when.old_key"),*I0=get(&j,"native.off_when.old_is");char v[200];
  if(F&&inside(F)&&S&&K&&I){if(ini(F,S,K,v,sizeof v))N.off=!strcmp(v,I);else if(K0&&I0&&ini(F,S,K0,v,sizeof v))N.off=!strcmp(v,I0);}}
 if(!a||atoi(a)!=1)N.why="this renderer belongs to another version of the program";else if(!there(N.dll))N.why="the renderer file is missing";else if(o){snprintf(q,sizeof q,"%s" DS "%s",N.folder,o);if(!there(q))N.why="city data is missing";}
out:free(j.o);return r;}
const nativemod*native_mod(void){static int st;if(!st){st=1;char q[700];
#ifdef _WIN32
  snprintf(q,sizeof q,"%s\\mods\\*",g_gamedir);WIN32_FIND_DATAA w;HANDLE h=FindFirstFileA(q,&w);int n=0;if(h!=INVALID_HANDLE_VALUE){do{if(!(w.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||w.cFileName[0]=='.'||w.cFileName[0]=='_')continue;
  nativemod k=N;if(one(w.cFileName)){if(n++){N=k;say("[native] %s: another mod already brings a renderer",w.cFileName);}}}while(FindNextFileA(h,&w));FindClose(h);}
#else
  int n=0;snprintf(q,sizeof q,"%s/mods",g_gamedir);DIR*h=opendir(q);for(struct dirent*w;h&&(w=readdir(h));){if(w->d_name[0]=='.'||w->d_name[0]=='_')continue;nativemod k=N;if(one(w->d_name)){if(n++){N=k;say("[native] %s: another mod already brings a renderer",w->d_name);}}}if(h)closedir(h);
#endif
 if(n){st=2;say("[native] %s: %s",N.dll,N.off?"switched off in the settings":N.why?N.why:"wanted");}}return st==2?&N:0;}
