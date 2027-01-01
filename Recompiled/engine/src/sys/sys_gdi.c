// GDI32 text, controllers for the mod (XInput) and the device lists it asks for. The drawing is the same on both systems; only the letters come
// from Windows (GetGlyphOutline) or from FreeType with free fonts (folder fonts/ beside the program, then those of the system).
#ifdef _WIN32
#include <windows.h>
#undef GetGlyphOutline
#else
#define _GNU_SOURCE
#include <unistd.h>
#include <dirent.h>
#endif
#include "sdl.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
int sys_focus(void);
typedef struct{int w,h,x,y,adv;}GM;                 // black box, origin (y up from the base line), way to the next letter
typedef struct{int asc,desc,h,intl,ave,max;}TM;
static PLM*lk;static void lock(void){if(!lk)lk=pl_mutex();pl_lock(lk);}static void unlock(void){pl_unlock(lk);}
static const u16 c1252[32]={0x20AC,0x81,0x201A,0x192,0x201E,0x2026,0x2020,0x2021,0x2C6,0x2030,0x160,0x2039,0x152,0x8D,0x17D,0x8F,0x90,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x2DC,0x2122,0x161,0x203A,0x153,0x9D,0x17E,0x178};
static u32 uni(u32 ch){ch&=255;return ch>=0x80&&ch<0xA0?c1252[ch-0x80]:ch;}
#ifdef _WIN32
// ---- letters from Windows
typedef struct{HFONT f;char face[64];}FNT;static HDC mdc(void){static HDC d;if(!d)d=CreateCompatibleDC(0);return d;}
static const MAT2 same={{0,1},{0,0},{0,0},{0,1}};
static int f_open(FNT*o,const char*name,int h,int weight,int it){WCHAR w[32]={0};MultiByteToWideChar(CP_UTF8,0,name,-1,w,31);
 o->f=CreateFontW(h,0,0,0,weight,it,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,w);if(!o->f)return 0;SelectObject(mdc(),o->f);WCHAR q[64]={0};GetTextFaceW(mdc(),64,q);WideCharToMultiByte(CP_UTF8,0,q,-1,o->face,64,0,0);return 1;}
static void f_close(FNT*o){SelectObject(mdc(),GetStockObject(SYSTEM_FONT));DeleteObject(o->f);}
static void f_tm(FNT*o,TM*t){TEXTMETRICW m;SelectObject(mdc(),o->f);GetTextMetricsW(mdc(),&m);t->asc=m.tmAscent;t->desc=m.tmDescent;t->h=m.tmHeight;t->intl=m.tmInternalLeading;t->ave=m.tmAveCharWidth;t->max=m.tmMaxCharWidth;}
// how 0: only measures, 6: 65 grey steps, lines filled up to 4 bytes, 2: outline as TTPOLYGONHEADER. Gives the bytes needed, -1 = no such letter
static i32 f_glyph(FNT*o,u32 ch,int how,GM*g,void*to,u32 cap){GLYPHMETRICS m;memset(&m,0,sizeof m);SelectObject(mdc(),o->f);DWORD r=GetGlyphOutlineW(mdc(),ch,how?(UINT)how:GGO_METRICS,&m,to?cap:0,to,&same);if(r==GDI_ERROR)return -1;g->w=m.gmBlackBoxX;g->h=m.gmBlackBoxY;g->x=m.gmptGlyphOrigin.x;g->y=m.gmptGlyphOrigin.y;g->adv=m.gmCellIncX;return(i32)r;}
static int CALLBACK found1(const LOGFONTW*a,const TEXTMETRICW*b,DWORD t,LPARAM p){(void)a;(void)b;(void)t;*(int*)p=1;return 0;}
static int f_exists(const char*name){LOGFONTW l;memset(&l,0,sizeof l);l.lfCharSet=DEFAULT_CHARSET;MultiByteToWideChar(CP_UTF8,0,name,-1,l.lfFaceName,31);int r=0;EnumFontFamiliesExW(mdc(),&l,found1,(LPARAM)&r,0);return r;}
#else
// ---- letters from FreeType. The public structures, their order is fixed since version 2.0
typedef struct{void*d;void(*f)(void*);}FG;typedef struct{long x,y;}FV;typedef struct{unsigned rows,width;int pitch;u8*b;u16 grays;u8 mode,pal;void*p;}FB;typedef struct{long w,h,hx,hy,ha,vx,vy,va;}FM;
typedef struct{short nc,np;FV*p;u8*tag;u16*end;int flags;}FO;
typedef struct{void*lib,*face,*next;unsigned ix;FG g;FM m;long lh,lv;FV adv;int fmt;FB bm;int left,top;FO o;}FS;
typedef struct{long n,ix,ff,sf,ng;char*fam,*sty;int nfs;void*fs;int ncm;void*cm;FG g;long box[4];u16 upm;short asc,desc,height,maxw,maxh,up,ut;FS*slot;}FF;
static struct{void*lib;int(*init)(void**);int(*nf)(void*,const char*,long,FF**);int(*size)(FF*,unsigned,unsigned);int(*load)(FF*,unsigned long,int);int(*done)(FF*);int(*bold)(FO*,long);int(*render)(FS*,int);}ft;
static int ft_up(void){static int st;if(st)return st>0;st=-1;void*h=lib_near("libfreetype.so.6");if(!h){say("FreeType is not there: no text");return 0;}
 *(void**)&ft.init=pl_sym(h,"FT_Init_FreeType");*(void**)&ft.nf=pl_sym(h,"FT_New_Face");*(void**)&ft.size=pl_sym(h,"FT_Set_Pixel_Sizes");*(void**)&ft.load=pl_sym(h,"FT_Load_Char");*(void**)&ft.done=pl_sym(h,"FT_Done_Face");*(void**)&ft.bold=pl_sym(h,"FT_Outline_Embolden");*(void**)&ft.render=pl_sym(h,"FT_Render_Glyph");
 if(!ft.init||!ft.nf||!ft.size||!ft.load||!ft.done||!ft.bold||!ft.render||ft.init(&ft.lib)){say("FreeType does not start");return 0;}st=1;return 1;}
typedef struct{FF*f;int px,fat;char face[64];}FNT;
// name in Windows -> files, the first one that is there. ~ after the name of a file: it is not bold by itself
static const struct{const char*n;const char*f[7];}FN_[]={
 {"Bahnschrift Condensed",{"BarlowCondensed-Bold.ttf","DejaVuSansCondensed-Bold.ttf","RobotoCondensed-Bold.ttf","LiberationSansNarrow-Bold.ttf"}},{"Arial Narrow",{"BarlowCondensed-Bold.ttf","LiberationSansNarrow-Bold.ttf"}},
 {"Bahnschrift SemiBold",{"Barlow-SemiBold.ttf","DejaVuSans-Bold.ttf","NotoSans-Bold.ttf"}},{"Bahnschrift",{"Barlow-Bold.ttf","DejaVuSans-Bold.ttf","NotoSans-Bold.ttf","LiberationSans-Bold.ttf"}},
 {"Impact",{"Anton-Regular.ttf","DejaVuSansCondensed-Bold.ttf","DejaVuSans-Bold.ttf"}},{"",{"Barlow-Bold.ttf","LiberationSans-Bold.ttf","DejaVuSans-Bold.ttf","NotoSans-Bold.ttf","Roboto-Bold.ttf","DejaVuSans.ttf~"}}};
static int look(const char*dir,const char*f,char*o,int depth){DIR*d=opendir(dir);if(!d)return 0;struct dirent*e;int r=0;while(!r&&(e=readdir(d))){if(e->d_name[0]=='.')continue;char q[1100];snprintf(q,1100,"%s/%s",dir,e->d_name);if(!strcmp(e->d_name,f)){strcpy(o,q);r=1;}else if(depth>0&&(e->d_type==DT_DIR||e->d_type==DT_LNK||e->d_type==DT_UNKNOWN))r=look(q,f,o,depth-1);}closedir(d);return r;}
static int file_of(const char*name,char*o,int*fat,int exact){static struct{char n[40],p[1100];int fat,ok;}C[16];static int nc;int k=0;const int last=sizeof FN_/sizeof*FN_-1;while(k<last&&strcasecmp(FN_[k].n,name))k++;if(k==last&&exact)return 0;
 for(int i=0;i<nc;i++)if(!strcmp(C[i].n,name)){strcpy(o,C[i].p);*fat=C[i].fat;return C[i].ok;}
 char own[1100]="";ssize_t z=readlink("/proc/self/exe",own,1000);if(z>0){own[z]=0;strcpy(strrchr(own,'/'),"/fonts");}char user[1100];snprintf(user,1100,"%s/.local/share/fonts",getenv("HOME")?getenv("HOME"):"");const char*dirs[]={own,"/usr/share/fonts",user,"/usr/local/share/fonts","/run/host/fonts"};
 int ok=0;*fat=0;for(int i=0;i<7&&FN_[k].f[i]&&!ok;i++){char f[80];snprintf(f,80,"%s",FN_[k].f[i]);char*t=strchr(f,'~');if(t)*t=0;for(int d=0;d<5&&!ok;d++)if(look(dirs[d],f,o,4)){ok=1;*fat=t!=0;}}
 if(!ok)*o=0;say("font %s -> %s",name,ok?o:"none");if(nc<16){snprintf(C[nc].n,40,"%s",name);strcpy(C[nc].p,o);C[nc].fat=*fat;C[nc++].ok=ok;}return ok;}
static int f_open(FNT*o,const char*name,int h,int weight,int it){(void)it;if(!ft_up())return 0;char p[1100];int fat;if(!file_of(name,p,&fat,0)&&!file_of("",p,&fat,0))return 0;if(ft.nf(ft.lib,p,0,&o->f))return 0;o->fat=fat&&weight>=600;
 if(h<0)o->px=-h;else{if(!h)h=16;o->px=(int)((i64)h*o->f->upm/(o->f->asc-o->f->desc?o->f->asc-o->f->desc:1));}if(o->px<1)o->px=1;snprintf(o->face,64,"%s",*name?name:"Arial");return 1;}
static void f_close(FNT*o){ft.done(o->f);}
static void f_tm(FNT*o,TM*t){double k=(double)o->px/o->f->upm;t->asc=(int)ceil(o->f->asc*k);t->desc=(int)ceil(-o->f->desc*k);t->h=t->asc+t->desc;t->intl=t->h-o->px;t->ave=(int)(o->px*0.5);t->max=(int)ceil(o->f->maxw*k);}
static u8*pp;static u32 pn,pc;static void pw(const void*d,u32 n){if(pp&&pn+n<=pc)memcpy(pp+pn,d,n);pn+=n;}static void pt_(FV v){i32 q[2]={(i32)v.x<<10,(i32)v.y<<10};pw(q,8);}static FV mid(FV a,FV b){FV r={(a.x+b.x)/2,(a.y+b.y)/2};return r;}
static void prim(int type,int n,const FV*p){u16 q[2]={(u16)type,(u16)n};pw(q,4);for(int i=0;i<n;i++)pt_(p[i]);}
static i32 poly(FO*o,void*to,u32 cap){pp=to;pn=0;pc=cap;int a=0;for(int c=0;c<o->nc;c++){int b=o->end[c],n=b-a+1;const FV*p=o->p+a;const u8*t=o->tag+a;a=b+1;if(n<2)continue;
  int s=0;FV st;if(t[0]&1){st=p[0];s=1;}else if(t[n-1]&1){st=p[n-1];n--;}else st=mid(p[0],p[n-1]);u32 at=pn;u32 hd[2]={0,24};pw(hd,8);pt_(st);FV cur=st;int i=s;
  while(i<n){if(t[i]&1){prim(1,1,p+i);cur=p[i++];}else if(t[i]&2){FV q[8],p1=p[i],p2=i+1<n?p[i+1]:st,p3=i+2<n?p[i+2]:st;for(int k=1;k<=8;k++){double u=k/8.0,v=1-u;q[k-1].x=(long)(v*v*v*cur.x+3*v*v*u*p1.x+3*v*u*u*p2.x+u*u*u*p3.x);q[k-1].y=(long)(v*v*v*cur.y+3*v*v*u*p1.y+3*v*u*u*p2.y+u*u*u*p3.y);}prim(1,8,q);cur=p3;i+=3;}
   else{FV q[66];int m=0;while(i<n&&!(t[i]&1)&&m<64)q[m++]=p[i++];if(i<n&&(t[i]&1))q[m++]=p[i++];else if(i<n)q[m++]=mid(p[i-1],p[i]);else q[m++]=st;prim(2,m,q);cur=q[m-1];}}
  if(pp&&at+4<=pc){u32 z=pn-at;memcpy(pp+at,&z,4);}}return(i32)pn;}
static i32 f_glyph(FNT*o,u32 ch,int how,GM*g,void*to,u32 cap){if(ft.size(o->f,0,o->px)||ft.load(o->f,ch,2|8))return -1;FS*s=o->f->slot;long adv=s->adv.x;if(o->fat){long e=o->px*64/24;ft.bold(&s->o,e);adv+=e;}g->adv=(int)((adv+32)>>6);
 if(how==2&&s->fmt!=0x6f75746c)return -1;i32 r=how==2?poly(&s->o,to,cap):0;if(ft.render(s,0))return -1;g->w=s->bm.width;g->h=s->bm.rows;g->x=s->left;g->y=s->top;if(how==2)return r;int l=(g->w+3)&~3;r=l*g->h;if(!g->w||!g->h){g->w=g->h=1;r=0;}
 if(how==6&&to&&r)for(int y=0;y<g->h;y++)for(int x=0;x<l;x++){u32 at=y*l+x;if(at<cap)((u8*)to)[at]=x<g->w?(u8)((s->bm.b[y*s->bm.pitch+x]*64+127)/255):0;}return r;}
static int f_exists(const char*name){char p[1100];int fat;return ft_up()&&file_of(name,p,&fat,1);}
#endif
// ---- objects. A handle is a number of our own, never an address
enum{O_NONE,O_DC,O_FONT,O_BMP};typedef struct{int k;FNT f;u32 bits;int w,h,up;u32 font,bmp,color,back;int solid;}OBJ;
static OBJ*ob[4096];
#define OH 0x0A100000u
#define ST_FONT 0x0A000010u
#define ST_BMP 0x0A000020u
static OBJ*obj(u32 h,int k){u32 i=(h-OH)>>2;return h>=OH&&i<4096&&ob[i]&&ob[i]->k==k?ob[i]:0;}
static u32 onew(int k){for(u32 i=1;i<4096;i++)if(!ob[i]){ob[i]=(OBJ*)calloc(1,sizeof(OBJ));ob[i]->k=k;return OH+i*4;}say("GDI: no handle free");return 0;}
static u32 odel(u32 h){u32 i=(h-OH)>>2;if(h<OH||i>=4096||!ob[i])return h==ST_FONT||h==ST_BMP;OBJ*o=ob[i];if(o->k==O_FONT)f_close(&o->f);if(o->k==O_BMP)sys_free(o->bits);free(o);ob[i]=0;return 1;}
static FNT*font_of(OBJ*d){OBJ*o=obj(d->font,O_FONT);if(o)return&o->f;static FNT sf;static int st;if(!st)st=f_open(&sf,"Arial",-13,400,0)?1:-1;return st>0?&sf:0;}
N(CreateCompatibleDC){lock();u32 h=onew(O_DC);OBJ*o=obj(h,O_DC);if(o){o->font=ST_FONT;o->bmp=ST_BMP;o->back=0xffffff;o->solid=1;}unlock();RET(h,1)}
N(DeleteDC){lock();u32 r=obj(A(0),O_DC)?odel(A(0)):0;unlock();RET(r,1)} N(DeleteObject){lock();u32 r=obj(A(0),O_DC)?0:odel(A(0));unlock();RET(r,1)}
N(CreateDIBSection){u32 b=A(1),r=0;int w=(int)LD32(b+4),h=(int)LD32(b+8),bpp=LD32(b+12)>>16;if(A(3))ST32(A(3),0);if(w>0&&h&&bpp==32&&w<=16384&&abs(h)<=16384){u32 p=sys_calloc((u32)w*(u32)abs(h)*4u,16);if(p){lock();r=onew(O_BMP);OBJ*o=obj(r,O_BMP);if(o){o->bits=p;o->w=w;o->h=abs(h);o->up=h>0;if(A(3))ST32(A(3),p);}else sys_free(p);unlock();}}else say("CreateDIBSection %d x %d with %d bits is not there",w,h,bpp);RET(r,6)}
static u32 mkfont(int h,int wt,int it,const char*n){lock();u32 r=onew(O_FONT);OBJ*o=obj(r,O_FONT);if(o&&!f_open(&o->f,n,h,wt,it)){ob[(r-OH)>>2]=0;free(o);r=0;}unlock();return r;}
static void to8(const char*s,char*o,int cap){int k=0;for(;*s&&k<cap-3;s++){u32 u=uni((u8)*s);if(u<128)o[k++]=(char)u;else if(u<0x800){o[k++]=(char)(0xC0|u>>6);o[k++]=(char)(0x80|(u&63));}else{o[k++]=(char)(0xE0|u>>12);o[k++]=(char)(0x80|((u>>6)&63));o[k++]=(char)(0x80|(u&63));}}o[k]=0;}
static void w8(u32 g,char*o,int cap,int max){int k=0;for(int i=0;i<max&&k<cap-3;i++){u32 u=LD16(g+2*i);if(!u)break;if(u<128)o[k++]=(char)u;else if(u<0x800){o[k++]=(char)(0xC0|u>>6);o[k++]=(char)(0x80|(u&63));}else{o[k++]=(char)(0xE0|u>>12);o[k++]=(char)(0x80|((u>>6)&63));o[k++]=(char)(0x80|(u&63));}}o[k]=0;}
N(CreateFontA){char n[128]="";if(A(13))to8(S_(A(13)),n,128);RET(mkfont((int)A(0),(int)A(4),A(5)!=0,n),14)} N(CreateFontW){char n[128]="";if(A(13))w8(A(13),n,128,32);RET(mkfont((int)A(0),(int)A(4),A(5)!=0,n),14)}
N(SelectObject){lock();OBJ*d=obj(A(0),O_DC);u32 h=A(1),r=0;if(d){if(h==ST_FONT||obj(h,O_FONT)){r=d->font;d->font=h;}else if(h==ST_BMP||obj(h,O_BMP)){r=d->bmp;d->bmp=h;}}unlock();RET(r,2)}
N(SetBkMode){OBJ*d=obj(A(0),O_DC);u32 r=0;if(d){r=d->solid?2:1;d->solid=A(1)==2;}RET(r,2)} N(SetTextColor){OBJ*d=obj(A(0),O_DC);u32 r=0xffffffff;if(d){r=d->color;d->color=A(1)&0xffffff;}RET(r,2)} N(GdiFlush)RET(1,0)
static int width(FNT*f,const u32*s,int n){int w=0;GM g;for(int i=0;i<n;i++)if(f_glyph(f,s[i],0,&g,0,0)>=0)w+=g.adv;return w;}
static u32*row(OBJ*b,int y){return(u32*)GP(b->bits)+(size_t)(b->up?b->h-1-y:y)*b->w;}
// Windows draws light text heavier than its coverage; measured with white on black (test/gdi.c), 64 steps -> 255
static const u8 heavy[65]={0,0,0,0,0,0,25,69,90,105,113,119,123,126,128,133,138,143,145,148,152,155,158,160,162,163,165,168,173,176,180,183,189,191,194,197,200,203,205,206,207,209,212,215,218,220,222,223,226,227,230,231,232,234,236,239,242,245,247,248,249,251,254,255,255};
static int text(OBJ*d,int x,int y,const u32*s,int n){FNT*f=font_of(d);OBJ*b=obj(d->bmp,O_BMP);if(!f)return 0;if(!b)return 1;TM t;f_tm(f,&t);u32 cr=d->color&255,cg=d->color>>8&255,cb=d->color>>16&255,light=cr+cg+cb>=600;
 if(d->solid){int w=width(f,s,n);u32 k=(d->back&255)<<16|(d->back&0xff00)|(d->back>>16&255);for(int yy=y<0?0:y;yy<y+t.h&&yy<b->h;yy++)for(int xx=x<0?0:x;xx<x+w&&xx<b->w;xx++)row(b,yy)[xx]=k;}
 for(int i=0;i<n;i++){GM g;i32 z=f_glyph(f,s[i],6,&g,0,0);if(z<0)continue;if(z>0){u8*m=(u8*)malloc(z);if(!m)return 0;f_glyph(f,s[i],6,&g,m,z);int l=(g.w+3)&~3;for(int yy=0;yy<g.h;yy++){int py=y+t.asc-g.y+yy;if(py<0||py>=b->h)continue;u32*o=row(b,py);for(int xx=0;xx<g.w;xx++){int px=x+g.x+xx;u32 a=m[yy*l+xx];a=light?heavy[a>64?64:a]:(a*255+32)/64;if(!a||px<0||px>=b->w)continue;u32 v=o[px],r_=v>>16&255,g_=v>>8&255,b_=v&255;
   r_=(r_*(255-a)+cr*a+127)/255;g_=(g_*(255-a)+cg*a+127)/255;b_=(b_*(255-a)+cb*a+127)/255;o[px]=(v&0xff000000)|r_<<16|g_<<8|b_;}}free(m);}x+=g.adv;}return 1;}
static int wide(u32 g,int n,u32*o,int cap){int k=0;for(int i=0;i<n&&k<cap;i++){u32 u=LD16(g+2*i);if(u>=0xD800&&u<0xDC00&&i+1<n){u=0x10000+((u-0xD800)<<10)+(LD16(g+2*i+2)-0xDC00);i++;}o[k++]=u;}return k;}
N(TextOutW){u32 s[2048];int n=wide(A(3),(int)A(4),s,2048);lock();OBJ*d=obj(A(0),O_DC);u32 r=d?text(d,(int)A(1),(int)A(2),s,n):0;unlock();RET(r,5)}
N(GetTextExtentPoint32W){u32 s[2048];int n=wide(A(1),(int)A(2),s,2048);lock();OBJ*d=obj(A(0),O_DC);FNT*f=d?font_of(d):0;if(f){TM t;f_tm(f,&t);ST32(A(3),width(f,s,n));ST32(A(3)+4,t.h);}unlock();RET(f!=0,4)}
N(GetTextMetricsW){lock();OBJ*d=obj(A(0),O_DC);FNT*f=d?font_of(d):0;if(f){TM t;f_tm(f,&t);u32 p=A(1);memset(GP(p),0,60);u32 v[11]={t.h,t.asc,t.desc,t.intl,0,t.ave,t.max,700,0,96,96};for(int i=0;i<11;i++)ST32(p+4*i,v[i]);ST16(p+44,32);ST16(p+46,255);ST16(p+48,31);ST16(p+50,32);ST8(p+55,0x27);}unlock();RET(f!=0,2)}
N(GetTextFaceA){lock();OBJ*d=obj(A(0),O_DC);FNT*f=d?font_of(d):0;u32 r=0;if(f){r=(u32)strlen(f->face)+1;if(A(2)&&(int)A(1)>0){snprintf(S_(A(2)),A(1),"%s",f->face);r=(u32)strlen(S_(A(2)))+1;}}unlock();RET(r,3)}
N(GetGlyphOutlineA){lock();OBJ*d=obj(A(0),O_DC);FNT*f=d?font_of(d):0;GM g;memset(&g,0,sizeof g);u32 how=A(2)&15;i32 r=-1;if(f&&(how==0||how==2||how==6)){r=f_glyph(f,uni(A(1)),(int)how,&g,A(5)?GP(A(5)):0,A(5)?A(4):0);if(r>=0){u32 p=A(3);ST32(p,g.w);ST32(p+4,g.h);ST32(p+8,g.x);ST32(p+12,g.y);ST16(p+16,g.adv);ST16(p+18,0);}}else if(f)say("GetGlyphOutline format %u is not there",how);unlock();RET(r,7)}
N(EnumFontFamiliesExW){char n[128]="";if(A(1))w8(A(1)+28,n,128,32);u32 r=1;if(*n){lock();int e=f_exists(n);unlock();if(e){u32 b=sys_calloc(1024,16);memcpy(GP(b),GP(A(1)),92);ST32(b,16);ST32(b+16,700);ST32(b+512,16);ST32(b+516,13);u32 v[4]={b,b+512,4,A(3)};r=sys_call(c,A(2),4,v,0,0);sys_free(b);}}RET(r,5)}
N(DrawTextA){const char*q=S_(A(1));int n=(int)A(2);u32 f=A(4),s[1024];int k=0;if(n<0)n=(int)strlen(q);for(int i=0;i<n&&k<1024;i++){if(q[i]=='&'&&!(f&0x800)){if(i+1<n&&q[i+1]=='&')i++;else continue;}if((q[i]=='\n'||q[i]=='\r')&&(f&0x20))continue;s[k++]=uni((u8)q[i]);}
 lock();OBJ*d=obj(A(0),O_DC);FNT*o=d?font_of(d):0;u32 r=0;if(o){TM t;f_tm(o,&t);u32 p=A(3);int L=(int)LD32(p),T=(int)LD32(p+4),R=(int)LD32(p+8),B=(int)LD32(p+12),w=width(o,s,k);r=t.h;if(f&0x400){ST32(p+8,L+w);ST32(p+12,T+t.h);}else{int x=f&1?L+(R-L-w)/2:f&2?R-w:L,y=T;if(f&0x20)y=f&4?T+(B-T-t.h)/2:f&8?B-t.h:T;text(d,x,y,s,k);}}unlock();RET(r,5)}
// ---- letters of the code page 1252 in capitals
static u32 up8(u32 u){return(u>='a'&&u<='z')||(u>=0xE0&&u<=0xFE&&u!=0xF7)?u-32:u==0xFF?0x9F:u==0x9A||u==0x9C||u==0x9E?u-16:u;}static u32 up16(u32 u){return(u>='a'&&u<='z')||(u>=0xE0&&u<=0xFE&&u!=0xF7)?u-32:u==0xFF?0x178:(u>=0x100&&u<0x138)||(u>=0x14A&&u<0x178)?(u==0x131?'I':u&~1u):(u>=0x139&&u<0x149)||(u>=0x179&&u<0x17F)?(u&1?u:u-1):(u>=0x3B1&&u<=0x3C9&&u!=0x3C2)||(u>=0x430&&u<=0x44F)?u-32:u>=0x450&&u<=0x45F?u-80:u;}
N(CharUpperA){u32 p=A(0);if(p<65536)RET(up8(p&255),1)for(u8*s=(u8*)GP(p);*s;s++)*s=(u8)up8(*s);RET(p,1)} N(CharUpperBuffA){u8*s=(u8*)GP(A(0));for(u32 i=0;i<A(1);i++)s[i]=(u8)up8(s[i]);RET(A(1),2)} N(CharUpperBuffW){u32 p=A(0);for(u32 i=0;i<A(1);i++)ST16(p+2*i,up16(LD16(p+2*i)));RET(A(1),2)}
N(EqualRect){RET(!memcmp(GP(A(0)),GP(A(1)),16),2)}
// ---- controllers: as XInput. PlayStation and Switch controllers have a way of their own: hidpad.c
int hid_hides(int);
N(XInputGetState){SYSPAD p;static u32 n[4];static SYSPAD old[4];u32 i=A(0),o=A(1);if(i>3)RET(160,2)if(hid_hides((int)i)||!sys_pad((int)i,&p))RET(1167,2)if(memcmp(&p,&old[i],sizeof p)){old[i]=p;n[i]++;}ST32(o,n[i]);ST16(o+4,p.buttons);ST8(o+6,p.lt);ST8(o+7,p.rt);ST16(o+8,p.lx);ST16(o+10,p.ly);ST16(o+12,p.rx);ST16(o+14,p.ry);RET(0,2)}
N(XInputSetState){SYSPAD p;u32 i=A(0);if(i>3)RET(160,2)if(hid_hides((int)i)||!sys_pad((int)i,&p))RET(1167,2)sys_rumble((int)i,LD16(A(1)),LD16(A(1)+2));RET(0,2)}
// ---- screens and graphics card. HDR is off, so the way to the brightness of the desktop may fail
#ifndef _WIN32 /* Windows: rt/guest_dxgi.c */
N(GetDisplayConfigBufferSizes)RET(50,3) N(QueryDisplayConfig)RET(50,6) N(DisplayConfigGetDeviceInfo)RET(50,1) N(MonitorFromWindow)RET(0x10001,2)
#endif
void sys_desk(int*w,int*h,int*hz);void sys_regset(const char*key,const char*name,u32 type,const void*d,u32 n);
#define VKEY "System\\CurrentControlSet\\Control\\Video\\{USM}\\0000"
static void card(char*name,char*id,u64*mem){*mem=0;strcpy(name,"Graphics card");*id=0;
#ifdef _WIN32
 DISPLAY_DEVICEA d;for(DWORD i=0;;i++){memset(&d,0,sizeof d);d.cb=sizeof d;if(!EnumDisplayDevicesA(0,i,&d,0))return;if(d.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE)break;}strcpy(name,d.DeviceString);strcpy(id,d.DeviceID);
 const char*r="\\Registry\\Machine\\";DWORD n=8;if(!_strnicmp(d.DeviceKey,r,strlen(r)))if(RegGetValueA(HKEY_LOCAL_MACHINE,d.DeviceKey+strlen(r),"HardwareInformation.qwMemorySize",RRF_RT_ANY,0,mem,&n))*mem=0;
#else
 for(int i=0;i<8;i++){char p[200],l[64];unsigned v=0,e=0;snprintf(p,200,"/sys/class/drm/card%d/device/vendor",i);FILE*f=fopen(p,"r");if(!f)continue;if(fgets(l,64,f))v=(unsigned)strtoul(l,0,16);fclose(f);snprintf(p,200,"/sys/class/drm/card%d/device/device",i);if((f=fopen(p,"r"))){if(fgets(l,64,f))e=(unsigned)strtoul(l,0,16);fclose(f);}
  u64 m=0;snprintf(p,200,"/sys/class/drm/card%d/device/mem_info_vram_total",i);if((f=fopen(p,"r"))){if(fgets(l,64,f))m=strtoull(l,0,10);fclose(f);}if(*id&&m<=*mem)continue;*mem=m;snprintf(id,128,"PCI\\VEN_%04X&DEV_%04X",v,e);snprintf(name,128,"%s %04X",v==0x1002?"AMD graphics":v==0x10DE?"NVIDIA graphics":v==0x8086?"Intel graphics":"Graphics card",e);}
#endif
}
N(EnumDisplayDevicesA){u32 p=A(2);if(A(0)||A(1))RET(0,4)static char name[128],id[128];static u64 mem;static int once;if(!once){once=1;card(name,id,&mem);if(mem)sys_regset("HKLM\\" VKEY,"HardwareInformation.qwMemorySize",11,&mem,8);say("graphics card %s, %s, %u MB",name,id,(u32)(mem>>20));}
 memset(GP(p+4),0,420);strcpy(S_(p+4),"\\\\.\\DISPLAY1");strcpy(S_(p+36),name);ST32(p+164,5);strcpy(S_(p+168),id);strcpy(S_(p+296),"\\Registry\\Machine\\" VKEY);RET(1,4)}
void sys_ask_screen(int*w,int*h,int*hz){
#ifdef _WIN32
 DEVMODEA m;memset(&m,0,sizeof m);m.dmSize=sizeof m;if(EnumDisplaySettingsA(0,ENUM_CURRENT_SETTINGS,&m)&&m.dmPelsWidth&&m.dmPelsHeight){*w=m.dmPelsWidth;*h=m.dmPelsHeight;if(m.dmDisplayFrequency>1)*hz=m.dmDisplayFrequency;}
#else
 (void)w;(void)h;(void)hz;/* only X11 or Wayland know it, and they belong to the thread of the window */
#endif
}
N(EnumDisplaySettingsA){int w=0,h=0,hz=60,n=0;SDLT*s=sdl();i32 k=(i32)A(1);u32 p=A(2);if(k<0)sys_desk(&w,&h,&hz);else if(s){int a_,b_,z_;sys_desk(&a_,&b_,&z_);/* starts the video part if it does not run yet, else the list is empty */SDL_DisplayMode**m=s->GetFullscreenDisplayModes(s->GetPrimaryDisplay(),&n);if(m){if(k<n){w=m[k]->w;h=m[k]->h;hz=m[k]->refresh_rate>1?(int)(m[k]->refresh_rate+0.5f):60;}s->free(m);}if(!n&&!k)sys_desk(&w,&h,&hz);}
 if(!w)RET(0,3)memset(GP(p),0,156);strcpy(S_(p),"usm");ST16(p+36,156);ST32(p+40,0x5C0000);ST32(p+104,32);ST32(p+108,w);ST32(p+112,h);ST32(p+120,hz);RET(1,3)}
N(GetMonitorInfoA){int w,h,z;sys_desk(&w,&h,&z);u32 p=A(1);ST32(p+4,0);ST32(p+8,0);ST32(p+12,w);ST32(p+16,h);ST32(p+20,0);ST32(p+24,0);ST32(p+28,w);ST32(p+32,h);ST32(p+36,1);if(LD32(p)>=72)strcpy(S_(p+40),"\\\\.\\DISPLAY1");RET(1,2)}
