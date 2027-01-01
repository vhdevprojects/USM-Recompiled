// The DLL of a mod inside the translated game: its own code is translated too (gm/), it lies as an image at its own guest address and
// changes the code and data of the game in memory as always. The translated game looks at the changeable places (live_places).
#include "rt.h"
#include <stdio.h>
#include <stdlib.h>
#include "sys.h"
#include "host.h"
// one slot of 16 MB for each mod: base = slot << 24
u32 g_modbase=0x1000000,g_modsize;typedef struct{u32 t0,n;u16*mi;FN*MF;u32 size,entry;int m,started;char path[600];}SLOT;static SLOT SL[17];
static u8*text0;static u8*cover;static u8 isentry[(TX1-TX0)/8+1];static struct{u32 a,f;}EN[800];static int nen;
// both lists are sorted by address
static u32 owner_e(u32 a){int l=0,h=nen-1;while(l<h){int m=(l+h+1)>>1;if(EN[m].a<=a)l=m;else h=m-1;}return nen&&EN[l].a==a?EN[l].f:1;}
static u32 owner_s(u32 a){u32 l=0,h=live_count-1;while(l<h){u32 m=(l+h)>>1;if(live_places[m].a<a)l=m+1;else h=m;}for(;l<live_count&&live_places[l].a==a;l++)if(live_places[l].k=='j')return live_places[l].f;return 0;}
#define GO(to) ICALL(to)
int mod_call(CPU*c,u32 a){const SLOT*l=&SL[a>>24<16?a>>24:16];u32 k=a-l->t0;if(k>=l->n)return 0;u32 i=l->mi[k];FN*MF=l->MF;if(!i){say("mod: no function at %x",a);rt_trap(c,a,"call into the mod");}
#ifdef CHECK
 u32 b[8];memcpy(b,c->r,32);MF[i](c);static int n;static u32 told[60];static const char*N[]={"","","","ebx","esp","ebp","esi","edi"};for(int k=3;k<8;k++)if(c->left!=2&&(k==4?c->r[4]-b[4]-4>64:c->r[k]!=b[k])){int j=0;for(;j<n&&told[j]!=a;j++);if(j==n&&n<60){told[n++]=a;say("KEPT? %s after the mod function %x: %x -> %x, left %u, called from %x",N[k],a,b[k],c->r[k],c->left,LD32(b[4]));}}
#else
 MF[i](c);
#endif
 return 1;}
// a hook that is left with "push address; ret": either on in the same function (left=2) or the rest of the function runs here
void rt_goto(CPU*c,u32 a){if(a-TX0>=TX1-TX0){ICALL(a)return;}u32 i=a-TX0<TX1-TX0?fn_index[a-TX0]:0;if(!i){void unknown_entry(u32);unknown_entry(a);rt_trap(c,a,"a hook goes on at an unknown place");}if(c->owner&&isentry[(a-TX0)>>3]>>((a-TX0)&7)&1&&owner_e(a)==c->owner&&a-c->owner>=20){c->left=2;c->to=a;return;}FT[i](c);}
void rt_site(CPU*c,u32 at,int depth){const u32 oo=c->owner;c->left=0;u8 op=LD8(at);u32 to=at+5+LD32(at+1);
 if(op==0xe8){c->owner=0;c->r[4]-=4;ST32(c->r[4],at+5);GO(to)c->left=c->left==3?2:0;}/* 3: the hook has changed its return address, on at c->to */
 else if(op==0xe9){c->owner=owner_s(at);GO(to)if(c->left!=2)c->left=1;}
 else{say("changed code %02x at %x is not known",op,at);rt_trap(c,at,"unknown change");}c->owner=oo;}
int rt_head(CPU*c,u32 at){if(c->skip==at){c->skip=0;return 0;}const u32 oo=c->owner;c->owner=0;u32 to=at+5+LD32(at+1);GO(to)c->left=0;c->owner=oo;return 1;}
// code a mod has written into fresh memory: a jump, or the first instructions of a function of the game and a jump behind them
// (the usual way to call the original of a replaced function). The original then runs without its replacement
int mod_tramp(CPU*c,u32 a){static struct{u32 a,h,n;}Q[64];const u32 qi=(a>>4^a>>16)&63;if(Q[qi].a==a&&LD8(a+Q[qi].n)==0xe9&&a+Q[qi].n+5+LD32(a+Q[qi].n+1)==Q[qi].h+Q[qi].n){const u32 h=Q[qi].h,oo=c->owner;c->owner=0;if(LD8(h)==0xe9)c->skip=h;FT[fn_index[h-TX0]](c);c->left=0;c->owner=oo;return 1;}
 u32 n=0;while(n<24&&LD8(a+n)!=0xe9)n++;if(n==24)return 0;u32 to=a+n+5+LD32(a+n+1);if(!n){ICALL(to)return 1;}u32 h=to-n;if(n<5||h-TX0>=TX1-TX0||!fn_index[h-TX0]||!text0)return 0;
 for(u32 i=0;i<n;i++)if(LD8(a+i)!=text0[h-TX0+i]&&LD8(a)!=0xe8&&!(i>=6&&LD8(a+5)==0xe8))return 0;Q[qi].h=h;Q[qi].n=n;Q[qi].a=a;const u32 oo=c->owner;c->owner=0;if(LD8(h)==0xe9)c->skip=h;FT[fn_index[h-TX0]](c);c->left=0;c->owner=oo;return 1;}
// what the translation does not know yet, for the launcher (x64/tr/addplaces.js): "code ADDRESS BYTES" or "entry ADDRESS", hexadecimal. Then the mod is built once more
static void unknown(const char*k,u32 a,u32 n){char q[700];snprintf(q,700,"%s/userdata/changed_places.txt",sys_wdir);FILE*f=fopen(q,"ab");if(!f)return;fprintf(f,"%s %x",k,a);if(n)fputc(' ',f);for(u32 i=0;i<n;i++)fprintf(f,"%02x",LD8(a+i));fputc('\n',f);fclose(f);}
void unknown_entry(u32 a){unknown("entry",a,0);}
void mod_check(const char*when){static u8*told;if(!text0)return;if(!told)told=(u8*)calloc(1,TX1-TX0);u8*p=(u8*)G(TX0);int n=0;for(u32 i=0;i<TX1-TX0;i++)if(p[i]!=text0[i]&&!cover[i]&&!told[i]){told[i]=1;if(n++<40)say("NOT COVERED: code at %x changed %02x -> %02x (%s)",TX0+i,text0[i],p[i],when);}if(n){static u8*wr;if(!wr)wr=(u8*)calloc(1,TX1-TX0);for(u32 i=0;i<TX1-TX0;i++)if(told[i]&&!wr[i]){u32 k=i;while(k<TX1-TX0&&told[k])wr[k++]=1;unknown("code",TX0+i,k-i);i=k;}}for(u32 i=0;i<live_count;i++){const LIVEP p=live_places[i];if(p.k!='s'&&p.k!='j')continue;const u8 op=LD8(p.a);if(op==text0[p.a-TX0]||told[p.a-TX0])continue;u32 an=0;for(u32 k=i?i-1:0;k<i+2&&k<live_count;k++)if(live_places[k].k=='a'&&live_places[k].a==p.a)an=live_places[k].n;int bad=0;if(op!=0xe8&&op!=0xe9&&op!=0x90)bad=!an;else for(u32 k=p.n;k<an;k++)if(LD8(p.a+k)!=text0[p.a+k-TX0])bad=1;if(bad){told[p.a-TX0]=1;n++;say("BAD PLACE: code at %x changed %02x -> %02x in a way the translation does not know (%s)",p.a,text0[p.a-TX0],op,when);}}
 say("changes of the code checked (%s): %d bytes unknown to the translation",when,n);}
// file: head of 16 words (magic, base, size, entry, text, text size, imports), import list (iat, index in names), image
static int map1(int m,const char*dir){const MODT*M=&mods[m];char q[700];snprintf(q,700,"%s%s",dir,M->img);FILE*f=fopen(q,"rb");if(!f){say("no mod: %s",q);return 0;}u32 h[16]={0};fread(h,4,16,f);if(h[0]!=0x31444F4D||h[1]!=M->base||h[2]>0x1000000){say("%s is not an image of a mod",q);fclose(f);return 0;}
 SLOT*l=&SL[M->base>>24];l->size=h[2];l->entry=h[3];{int pl_map(u32,u32);if(!pl_map(M->base,h[2])){say("mod: %x is not free",M->base);fclose(f);return 0;}}u32 n=h[6];u32*im=(u32*)malloc(4*n+4);fread(im,4,n,f);fread(G(M->base),1,h[2],f);fclose(f);
 u32 id=5381;for(u32 i=0;i+4<=h[2];i+=4)id=id*33^LD32(M->base+i);if(id!=*M->id){say("%s belongs to another build of this program",q);free(im);return 0;}
 l->mi=(u16*)calloc(h[5],2);l->MF=(FN*)calloc(*M->count+1,sizeof(FN));for(u32 i=0;i<*M->count;i++){l->mi[M->e[i].a-h[4]]=(u16)(i+1);l->MF[i+1]=M->e[i].f;xi_set(M->e[i].a,M->e[i].f,M->e[i].g);}
 for(u32 i=0;i<n&&M->imp[i].name;i++)ST32(im[i],M->imp[i].f?sys_code(M->imp[i].f,M->imp[i].name):M->imp[i].data);free(im);l->t0=h[4];l->n=h[5];l->m=m+1;if(M->base+h[2]-g_modbase>g_modsize)g_modsize=M->base+h[2]-g_modbase;
 say("mod %s at %x, %x bytes, %u functions, %u imports",M->dll,M->base,h[2],*M->count,n);return 1;}
// DIR: folder of the images with a separator at the end. All mods or none: they import from each other. Returns their number.
int mod_map(const char*dir){int n=0;for(;mods[n].dll;n++)if(!map1(n,dir)){memset(SL,0,sizeof SL);g_modsize=0;return 0;}return n;}
static int ieq_(const char*a,const char*b){for(;*a&&(*a|32)==(*b|32);a++,b++);return *a==*b;}
u32 mod_at(u32 a){u32 s=a>>24;return s<16&&SL[s].m&&a-(s<<24)<SL[s].size?s<<24:0;}
u32 mod_named(const char*p){const char*b=p;for(const char*s=p;*s;s++)if(*s=='/'||*s=='\\')b=s+1;for(int i=0;i<16;i++)if(SL[i].m){const char*d=mods[SL[i].m-1].dll;if(ieq_(b,d))return(u32)i<<24;size_t n=strlen(d);if(strlen(b)+4==n&&!strncmp(d+n-4,".dll",4)){char q[300];snprintf(q,300,"%s.dll",b);if(ieq_(q,d))return(u32)i<<24;}}return 0;}
const char*mod_path(u32 base){return SL[base>>24&15].path;}
static u32 start_(CPU*c,u32 base){SLOT*l=&SL[base>>24];if(l->started)return 1;l->started=1;u32 a[3]={base,1,0};u32 r=sys_call(c,l->entry,3,a,0,0);say("mod %s started -> %u",mods[l->m-1].dll,r);return r;}
// LoadLibrary: the base of a mod of this name, started at its first load; 0 = none
u32 mod_load(CPU*c,const char*p){u32 b=mod_named(p);if(!b)return 0;SLOT*l=&SL[b>>24];if(!l->path[0]||!l->started)snprintf(l->path,600,"%s",p);return start_(c,b)?b:0;}
// GetProcAddress by the export table in the image. name below 65536: ordinal
u32 mod_export(u32 b,u32 nm){u32 e=LD32(b+LD32(b+60)+120);if(!e)return 0;e+=b;u32 n=LD32(e+24),f=b+LD32(e+28),na=b+LD32(e+32),od=b+LD32(e+36);if(nm<65536){u32 k=nm-LD32(e+16);return k<LD32(e+20)?b+LD32(f+4*k):0;}for(u32 i=0;i<n;i++)if(!strcmp((char*)G(b+LD32(na+4*i)),(char*)G(nm)))return b+LD32(f+4*LD16(od+2*i));return 0;}
void mod_start(CPU*c){text0=(u8*)malloc(TX1-TX0);memcpy(text0,G(TX0),TX1-TX0);cover=(u8*)calloc(1,TX1-TX0+16);
 for(u32 i=0;i<live_count;i++){LIVEP p=live_places[i];if(p.k=='e')EN[nen].a=p.a,EN[nen++].f=p.f,isentry[(p.a-TX0)>>3]|=1<<((p.a-TX0)&7);else for(u32 k=0;k<p.n+(p.k=='h'?2:0);k++)cover[p.a-TX0+k]=1;}
 if(SL[1].m){extern const char*sys_vdir;snprintf(SL[1].path,600,"%s\\%s",sys_vdir,mods[SL[1].m-1].dll);start_(c,0x1000000);}/* the base; the others when it loads them */{const char*p=getenv("PEEK");while(p&&*p){char*e;u32 a_=strtoul(p,&e,16);say("PEEK %x: %x %x %x %x",a_,LD32(a_),LD32(a_+4),LD32(a_+8),LD32(a_+12));p=*e?e+1:0;}}mod_check("start");}

NOINL void rt_middle(CPU*c,u32 a){static int n;if(n++<30)say("MIDDLE of a function entered from outside: %x",a);}

void rt_keep(CPU*c,u32 a,u32 b,u32 d,u32 s,u32 e){static u32 seen[4000],n;for(u32 i=0;i<n;i++)if(seen[i]==a)return;if(n<4000)seen[n++]=a;say("KEEP %x:%s%s%s%s",a,b!=c->r[3]?" ebx":"",d!=c->r[5]?" ebp":"",s!=c->r[6]?" esi":"",e!=c->r[7]?" edi":"");}
