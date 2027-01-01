// Guest heap below 4 GB. Boundary tags, size classes, joined on free. 16 bytes in front of every block.
#include "plat.h"
#include <stdio.h>
#ifndef HEAP_LO
#define HEAP_LO 0x10000000u
#endif
#ifndef HEAP_HI
#define HEAP_HI 0x7ff00000u
#endif
typedef struct{u32 size,prev,want,mag;}H;                   // size incl. header, bit 0: in use. prev: size of the block before (0 = first)
typedef struct{H h;u32 nx,pv;}FB;
#define NB 128
#define MU 0x5553414Du
#define MF 0x45455246u
#define HD(a) ((H*)G(a))
#define FR(a) ((FB*)G(a))
static u32 lo,top,com,bin[NB];static u64 bits[2];static PLM*mx;static u32 used,peak;
void sys_bad_ga(const void*p){say("host pointer %p has no guest address",p);sys_exit(80);}
static int cls(u32 s){if(s<1024)return s>>4;int b=(int)BSR(s);int k=64+(b-10)*4+((s>>(b-2))&3);return k>=NB?NB-1:k;}
static int low(u64 v){int n=0;if(!(u32)v){n=32;v>>=32;}return n+(int)BSF((u32)v);}
static void add(u32 a){H*h=HD(a);h->mag=MF;int k=cls(h->size);FB*f=FR(a);f->nx=bin[k];f->pv=0;if(bin[k])FR(bin[k])->pv=a;bin[k]=a;bits[k>>6]|=1ull<<(k&63);}
static void del(u32 a){FB*f=FR(a);int k=cls(f->h.size);if(f->nx)FR(f->nx)->pv=f->pv;if(f->pv)FR(f->pv)->nx=f->nx;else{bin[k]=f->nx;if(!f->nx)bits[k>>6]&=~(1ull<<(k&63));}}
void sys_mem_init(void){if(mx)return;mx=pl_mutex();u32 h=HEAP_HI;lo=HEAP_LO;
#if MEM_BASE==0
 if(sizeof(void*)==4){lo=0;for(u32 n=0x50000000;n>=0x10000000&&!lo;n-=0x8000000)for(u32 a=0x20000000;a<0x60000000;a+=0x4000000)if(a+n<0x7fe00000&&pl_reserve(a,n)){lo=a;h=a+n;break;}com=lo;top=lo;}else
#endif
 if(!pl_reserve(lo,h-lo)){fprintf(stderr,"guest heap %x-%x cannot be reserved\n",lo,h);say("guest heap %x-%x cannot be reserved",lo,h);sys_exit(81);}
 com=top=lo;pl_commit(lo,0x100000);com+=0x100000;HD(lo)->size=1;HD(lo)->prev=0;}// top: end mark, size 0 in use
static u32 grow(u32 n){n=(n+0xfffff)&~0xfffffu;while((u64)top+16+n>com){u32 g=n>0x1000000?n:0x1000000;if((u64)com+g>HEAP_HI&&sizeof(void*)>4)g=HEAP_HI-com;if(g<0x10000||!pl_commit(com,g)){say("guest heap is full, %u MB in use, %u wanted",used>>20,n);return 0;}com+=g;}
 u32 a=top,p=HD(a)->prev;HD(a)->size=n;top+=n;HD(top)->size=1;HD(top)->prev=n;if(p&&!(HD(a-p)->size&1)){del(a-p);HD(a-p)->size+=n;a-=p;HD(top)->prev=HD(a)->size;}return a;}
static void split(u32 a,u32 n){H*h=HD(a);u32 r=h->size-n;if(r>=48){h->size=n;H*b=HD(a+n);b->size=r;b->prev=n;HD(a+n+r)->prev=r;add(a+n);}}
u32 sys_malloc(u32 n,u32 al){if(n>0x7fffff00u)return 0;if(al<16)al=16;u32 w=((n?n:1)+16+15)&~15u,q=al>16?w+al+48:w;if(q<32)q=32;if(w<32)w=32;pl_lock(mx);u32 a=0;int k=cls(q);
 for(u32 t=bin[k],i=0;t&&i<64;t=FR(t)->nx,i++)if(HD(t)->size>=q){a=t;break;}
 if(!a){int j=k+1;u64 m=j<64?bits[0]&(~0ull<<j):0;if(m)j=low(m);else{m=bits[1]&(j<=64?~0ull:j<128?~0ull<<(j-64):0);j=m?64+low(m):0;}if(m){if(j==NB-1){for(u32 t=bin[j];t;t=FR(t)->nx)if(HD(t)->size>=q){a=t;break;}}else a=bin[j];}}
 if(a)del(a);else a=grow(q);if(!a){pl_unlock(mx);return 0;}
 if(al>16){u32 u=(a+16+al-1)&~(al-1);u32 g=u-16-a;if(g&&g<48){u+=al>48?al:48;while(u&(al-1))u+=16;g=u-16-a;}if(g){H*h=HD(a);u32 r=h->size-g;h->size=g;H*b=HD(a+g);b->size=r;b->prev=g;HD(a+g+r)->prev=r;add(a);a+=g;}}
 split(a,w);H*h=HD(a);used+=h->size;if(used>peak)peak=used;h->size|=1;h->want=n;h->mag=MU;pl_unlock(mx);return a+16;}
// FREELOG=1 : the last freed blocks, for the report of a crash
extern u32 g_sp(void);extern u32 g_frame(void);
static struct{u32 p,n,r[6],t;}*fl_;static u32 fln;extern u32 g_modbase,g_modsize;void sys_freelog(u32 a){if(!fl_)return;int k=0;for(u32 i=fln;i&&i+0x40000>fln&&k<6;i--){u32 q=(i-1)&0x3ffff;if(a-fl_[q].p<fl_[q].n&&fl_[q].n>0x100){k++;say("   (picture %u, now %u) %x was freed %u frees ago: block %x size %x by %x %x %x %x %x %x",fl_[q].t,g_frame(),a,fln-i,fl_[q].p,fl_[q].n,fl_[q].r[0],fl_[q].r[1],fl_[q].r[2],fl_[q].r[3],fl_[q].r[4],fl_[q].r[5]);}}}
void sys_free(u32 p){if(!p)return;{static int on=-1;if(on<0){on=getenv("FREELOG")!=0;if(on)fl_=calloc(0x40000,sizeof*fl_);}if(on){u32 i=fln++&0x3ffff,sp=g_sp();fl_[i].p=p;fl_[i].t=g_frame();fl_[i].n=HD(p-16)->size;int k=0;for(int j=0;sp&&j<120&&k<6;j++){u32 v=LD32(sp+4*j);if((v>0x401005&&v<0x86e000&&(LD8(v-5)==0xe8||LD8(v-2)==0xff||LD8(v-3)==0xff))||(v-g_modbase-0x1000<0x456000&&g_modsize&&(LD8(v-5)==0xe8||LD8(v-2)==0xff||LD8(v-3)==0xff)))fl_[i].r[k++]=v;}}}u32 a=p-16;H*h=HD(a);if(a<lo||a>=top||h->mag!=MU||!(h->size&1)){static int n;if(n++<20)say("free of %x: not a block of the heap",p);return;}
 pl_lock(mx);h->size&=~1u;used-=h->size;u32 s=h->size,nx=a+s;if(!(HD(nx)->size&1)){del(nx);s+=HD(nx)->size;}if(h->prev&&!(HD(a-h->prev)->size&1)){u32 b=a-h->prev;del(b);s+=HD(b)->size;h->mag=0;a=b;}HD(a)->size=s;HD(a+s)->prev=s;add(a);pl_unlock(mx);}
u32 sys_size(u32 p){H*h=p?HD(p-16):0;return h&&h->mag==MU?h->want:0;}
u32 sys_calloc(u32 n,u32 al){u32 a=sys_malloc(n,al);if(a)memset(G(a),0,n);return a;}
u32 sys_realloc(u32 p,u32 n){if(!p)return sys_malloc(n,16);if(!n){sys_free(p);return 0;}H*h=HD(p-16);if(h->mag!=MU)return 0;if(n+16<=(h->size&~1u)&&n>=h->want/2){h->want=n;return p;}u32 q=sys_malloc(n,16);if(q){memcpy(G(q),G(p),n<h->want?n:h->want);sys_free(p);}return q;}
int sys_heap_check(void){int bad=0;pl_lock(mx);u32 pr=0;for(u32 a=lo;a<top;){H*h=HD(a);u32 s=h->size&~1u;if(!s||(s&15)||h->prev!=pr||(h->mag!=MU&&h->mag!=MF)){say("heap damaged at %x (size %x prev %x, expected prev %x, mark %x)",a,h->size,h->prev,pr,h->mag);bad=1;break;}pr=s;a+=s;}pl_unlock(mx);return!bad;}
u32 sys_heap_used(u32*pk){if(pk)*pk=peak;return used;}
u32 sys_com(const char*nm,const FN*f,const char*const*nn,int n){u32 v=sys_malloc(4*n,16);for(int i=0;i<n;i++)ST32(v+4*i,sys_code(f[i],nn?nn[i]:nm));return v;}
