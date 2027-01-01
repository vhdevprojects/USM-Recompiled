int pl_own(const char*p);
// Libraries around Direct3D that the mod uses: D3DX, D3DCompile, gdiplus (only: write a PNG), DXGI (only: memory of the card).
// D3DX: the game has its own D3DX linked into USM.exe, translated like the rest. The calls go there, so no D3DX DLL is needed.
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include "shaders_baked.h"
#ifdef _WIN32
#define COBJMACROS
#include <windows.h>
#endif
#ifdef _WIN32
#define CC __stdcall
#else
#define CC
#endif
#define EFAIL 0x80004005u
#define D(x) static void x(CPU*c)
static void utf(u32 g,char*o,int cap){int n=0;for(;LD16(g)&&n<cap-4;g+=2){u32 v=LD16(g);if(v>=0xD800&&v<0xDC00&&LD16(g+2)>=0xDC00){v=0x10000+((v-0xD800)<<10)+(LD16(g+2)-0xDC00);g+=2;}if(v<0x80)o[n++]=(char)v;else if(v<0x800){o[n++]=(char)(0xC0|v>>6);o[n++]=(char)(0x80|(v&63));}else if(v<0x10000){o[n++]=(char)(0xE0|v>>12);o[n++]=(char)(0x80|(v>>6&63));o[n++]=(char)(0x80|(v&63));}else{o[n++]=(char)(0xF0|v>>18);o[n++]=(char)(0x80|(v>>12&63));o[n++]=(char)(0x80|(v>>6&63));o[n++]=(char)(0x80|(v&63));}}o[n]=0;}
// ---- textures, surfaces, assembler: same arguments on the stack, the function of the game cleans it
// the file functions in the game are the ANSI ones: the wide name is converted, its slot on the stack belongs to the called function
static void wname(CPU*c,u32 f){u32 w=A(1),n=0;if(!w){ICALL(f);return;}while(LD16(w+2*n))n++;u32 a=sys_malloc(4*n+8,16);
#ifdef _WIN32
 if(!WideCharToMultiByte(CP_ACP,0,(LPCWSTR)GP(w),-1,(char*)GP(a),3*n+1,0,0))ST8(a,0);
#else
 utf(w,(char*)GP(a),3*n+5);
#endif
 ST32(c->r[4]+8,a);ICALL(f);sys_free(a);}
N(D3DXCreateTextureFromFileExW){wname(c,0x7CA22C);} N(D3DXCreateTextureFromFileW){wname(c,0x7CA2C0);} N(D3DXCreateTextureFromFileInMemory){ICALL(0x7CA291);}
N(D3DXLoadSurfaceFromSurface){ICALL(0x7C8F5F);} N(D3DXAssembleShader){ICALL(0x7CA2E8);}
// ---- ID3DBlob = ID3DXBuffer in guest memory: table, count, data, size
D(b_qi){if(A(2)){ST32(A(2),A(0));ST32(A(0)+4,LD32(A(0)+4)+1);}RET(0,3)} D(b_add){u32 p=A(0),n=LD32(p+4)+1;ST32(p+4,n);RET(n,1)}
D(b_rel){u32 p=A(0),n=LD32(p+4)-1;ST32(p+4,n);if(!n){sys_free(LD32(p+8));sys_free(p);}RET(n,1)} D(b_ptr)RET(LD32(A(0)+8),1) D(b_size)RET(LD32(A(0)+12),1)
static u32 blob(const void*d,u32 n){static u32 vt;static const FN f[5]={b_qi,b_add,b_rel,b_ptr,b_size};if(!vt)vt=sys_com("ID3DBlob",f,0,5);u32 p=sys_malloc(16,16),m=sys_malloc(n+16,16);if(!p||!m)return 0;memcpy(GP(m),d,n);ST8(m+n,0);ST32(p,vt);ST32(p+4,1);ST32(p+8,m);ST32(p+12,n);return p;}
// ---- HLSL. First the shaders compiled in advance (same text, same entry, same set of defines), then the compiler of the system (Windows).
typedef struct{const char*n,*v;}MAC;static int macros(u32 g,MAC*m,int max){int n=0;for(;g&&LD32(g)&&n<max-1;g+=8,n++){m[n].n=S_(LD32(g));m[n].v=LD32(g+4)?S_(LD32(g+4)):0;}m[n].n=m[n].v=0;return n;}
#ifdef _WIN32
typedef HRESULT(WINAPI*COMP)(const void*,SIZE_T,const char*,const void*,void*,const char*,const char*,UINT,UINT,IUnknown**,IUnknown**);
static u32 bl(IUnknown*b){if(!b)return 0;void**v=*(void***)b;const void*p=((void*(WINAPI*)(void*))v[3])(b);SIZE_T n=((SIZE_T(WINAPI*)(void*))v[4])(b);u32 g=blob(p,(u32)n);IUnknown_Release(b);return g;}
#endif
static u32 compile(const char*t,u32 n,const char*src,const MAC*m,int nm,const char*e,const char*prof,u32 f1,u32 f2,u32 out,u32 err){static int baked,built;if(out)ST32(out,0);if(err)ST32(err,0);
 int dots=nm==1&&!strcmp(m[0].n,"DOTS");if((!nm||dots)&&strstr(prof,"_3_0")){u32 h=baked_hash(t,n);for(size_t i=0;i<sizeof BAKED/sizeof*BAKED;i++){const struct baked_shader*b=BAKED+i;if(b->text_hash==h&&b->dots==dots&&!strcmp(b->entry,e)){if(!baked++)say("shaders: %s taken from the ready made ones",e);if(out)ST32(out,blob(b->code,b->bytes));return 0;}}}
#ifdef _WIN32
 static COMP f;static int k;if(!k){k=1;HMODULE l=LoadLibraryA("d3dcompiler_47.dll");f=l?(COMP)(void*)GetProcAddress(l,"D3DCompile"):0;if(!f)say("shaders: d3dcompiler_47.dll is not there");}
 if(f){IUnknown*o=0,*er=0;HRESULT r=f(t,n,src,nm?(const void*)m:0,0,e,prof,f1,f2,&o,&er);u32 go=bl(o),ge=bl(er);if(out)ST32(out,go);if(err)ST32(err,ge);if(built++<80||r<0)say("shader %s %s of %s (%u bytes, text %08x): compiled now -> %x%s%s",e,prof,src?src:"-",n,baked_hash(t,n),(u32)r,r<0&&ge?": ":"",r<0&&ge?S_(LD32(ge+8)):"");return(u32)r;}
#endif
 static const char no[]="this shader was not compiled in advance";if(err)ST32(err,blob(no,sizeof no));say("shader %s %s of %s (%u bytes, text %08x) is not among the ready made ones",e,prof,src?src:"-",n,baked_hash(t,n));(void)built;(void)f1;(void)f2;return EFAIL;}
N(D3DCompile){MAC m[32];int n=macros(A(3),m,32);if(A(4))say("D3DCompile: include handler is ignored");u32 r=compile((const char*)GP(A(0)),A(1),A(2)?S_(A(2)):0,m,n,S_(A(5)),S_(A(6)),A(7),A(8),A(9),A(10));RET(r,11)}
N(D3DXCompileShaderFromFileA){char q[1200];u32 r=EFAIL;if(A(5))ST32(A(5),0);if(A(6))ST32(A(6),0);if(A(7))ST32(A(7),0);if(A(8))ST32(A(8),0);FILE*h=sys_find(S_(A(0)),q,1200,0)?fopen(q,"rb"):0;if(!h)say("shader file %s is not there",S_(A(0)));else{fseek(h,0,SEEK_END);long n=ftell(h);rewind(h);char*t=(char*)malloc(n+1);n=(long)fread(t,1,n,h);t[n]=0;fclose(h);MAC m[32];int k=macros(A(1),m,32);
  // 9 arguments: file, defines, include, entry, profile, flags, code, errors, constants
  r=compile(t,(u32)n,S_(A(0)),m,k,S_(A(3)),S_(A(4)),0,0,A(6),A(7));free(t);}RET(r,9)}
N(D3DXDisassembleShader){say("D3DXDisassembleShader is not there");if(A(3))ST32(A(3),0);RET(EFAIL,4)}
N(D3DXSaveTextureToFileA){say("D3DXSaveTextureToFile %s is not there",S_(A(0)));RET(EFAIL,4)}
// ---- PNG. Own deflate: matches within 32 KB, fixed code tables.
typedef struct{u8*o;size_t n,cap;u32 b;int k;}BW;static void put(BW*w,u32 v,int n){w->b|=v<<w->k;w->k+=n;while(w->k>=8){if(w->n>=w->cap){w->cap=w->cap*2+65536;w->o=(u8*)realloc(w->o,w->cap);}w->o[w->n++]=(u8)w->b;w->b>>=8;w->k-=8;}}
static u32 rev(u32 v,int n){u32 r=0;while(n--){r=r<<1|(v&1);v>>=1;}return r;}static void lit(BW*w,u32 s){if(s<144)put(w,rev(48+s,8),8);else if(s<256)put(w,rev(400+s-144,9),9);else if(s<280)put(w,rev(s-256,7),7);else put(w,rev(192+s-280,8),8);}
static void deflate_(BW*w,const u8*d,size_t n){static const u16 lb[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},db[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};static const u8 le[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
 i64*hd=(i64*)malloc(65536*8);for(int i=0;i<65536;i++)hd[i]=-1;put(w,1,1);put(w,1,2);for(size_t i=0;i<n;){int L=0;size_t D_=0;if(i+4<=n){u32 v;memcpy(&v,d+i,4);u32 h=(v*2654435761u)>>16;i64 p=hd[h];hd[h]=(i64)i;if(p>=0&&i-(size_t)p<=32768){while(L<258&&i+L<n&&d[p+L]==d[i+L])L++;D_=i-(size_t)p;}}
  if(L<4){lit(w,d[i++]);continue;}int a=28;while(lb[a]>L)a--;lit(w,257+a);put(w,L-lb[a],le[a]);int b=29;while(db[b]>D_)b--;put(w,rev(b,5),5);put(w,(u32)(D_-db[b]),b<2?0:b/2-1);i+=L;}lit(w,256);if(w->k)put(w,0,8-w->k);free(hd);}
static u32 crct[256];static u32 crc(u32 c,const u8*p,size_t n){if(!crct[1])for(u32 i=0;i<256;i++){u32 k=i;for(int j=0;j<8;j++)k=k&1?0xEDB88320u^k>>1:k>>1;crct[i]=k;}while(n--)c=crct[(c^*p++)&255]^c>>8;return c;}
static void be(u8*p,u32 v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}static int chunk(FILE*f,const char*t,const u8*d,size_t n){u8 b[8],e[4];be(b,(u32)n);memcpy(b+4,t,4);be(e,~crc(crc(~0u,b+4,4),d,n));return fwrite(b,1,8,f)==8&&fwrite(d,1,n,f)==n&&fwrite(e,1,4,f)==4;}
// px: blue, green, red (bpp 3 or 4, alpha is dropped)
int sys_png(const char*path,int w,int h,int stride,int bpp,const u8*px){if(!pl_own(path))return 0;FILE*f=fopen(path,"wb");if(!f)return 0;size_t row=(size_t)w*3+1;u8*r=(u8*)malloc(row*h),*cur=(u8*)malloc(row*2),*pr=cur+row;memset(pr,0,row);for(int y=0;y<h;y++){const u8*s=px+(ptrdiff_t)y*stride;u8*o=r+row*y;for(int x=0;x<w;x++,s+=bpp){cur[3*x]=s[2];cur[3*x+1]=s[1];cur[3*x+2]=s[0];}
  o[0]=4;for(int x=0;x<3*w;x++){int a=x>2?cur[x-3]:0,b=pr[x],c_=x>2?pr[x-3]:0,p=a+b-c_,pa=abs(p-a),pb=abs(p-b),pc=abs(p-c_);o[x+1]=(u8)(cur[x]-(pa<=pb&&pa<=pc?a:pb<=pc?b:c_));}memcpy(pr,cur,row);}
 BW z={0};put(&z,0x78,8);put(&z,0x01,8);deflate_(&z,r,row*h);u32 a=1,b=0;for(size_t i=0;i<row*h;){size_t e=i+5000<row*h?i+5000:row*h;for(;i<e;i++){a+=r[i];b+=a;}a%=65521;b%=65521;}u8 ad[4];be(ad,b<<16|a);for(int i=0;i<4;i++)put(&z,ad[i],8);
 u8 hd[13]={0};be(hd,w);be(hd+4,h);hd[8]=8;hd[9]=2;int ok=fwrite("\x89PNG\r\n\x1a\n",1,8,f)==8&&chunk(f,"IHDR",hd,13)&&chunk(f,"IDAT",z.o,z.n)&&chunk(f,"IEND",hd,0);ok=!fclose(f)&&ok;free(z.o);free(r);free(cur);return ok;}
// ---- gdiplus as photo.cpp needs it: a picture 24 or 32 bit from memory, saved as PNG
N(GdiplusStartup){if(A(0))ST32(A(0),1);RET(0,3)} N(GdiplusShutdown)RET(0,1)
N(GdipCreateBitmapFromScan0){u32 f=A(3),b=f==0x21808?3:(f==0x22009||f==0x26200A)?4:0;if(!b||!A(4)){say("GdipCreateBitmapFromScan0: format %x is not there",f);RET(2,6)}u32 o=sys_malloc(24,16);ST32(o,A(0));ST32(o+4,A(1));ST32(o+8,A(2));ST32(o+12,b);ST32(o+16,A(4));ST32(A(5),o);RET(0,6)}
N(GdipSaveImageToFile){u32 o=A(0);char p[1200],q[1200];
#ifdef _WIN32
 {const u16*s=(const u16*)GP(A(1));if(!WideCharToMultiByte(CP_ACP,0,(LPCWSTR)s,-1,p,1200,0,0))p[0]=0;}
#else
 utf(A(1),p,1200);
#endif
 sys_find(p,q,1200,1);if(LD32(A(2))!=0x557CF406)say("GdipSaveImageToFile: always PNG");int ok=sys_png(q,LD32(o),LD32(o+4),(i32)LD32(o+8),LD32(o+12),(const u8*)GP(LD32(o+16)));say("picture %s %d x %d -> %s",p,LD32(o),LD32(o+4),ok?"written":"failed");RET(ok?0:7,4)}
N(GdipDisposeImage){sys_free(A(0));RET(0,1)}
// ---- DXGI: list of the cards with their memory (quality.cpp). Direct3D 11 (HDR output) is not there.
D(x_qi){ST32(A(2),0);RET(0x80004002u,3)} D(x_rel)RET(1,1) D(x_no3)RET(EFAIL,3) D(x_no4)RET(EFAIL,4) D(x_no2)RET(EFAIL,2) D(x_no5)RET(EFAIL,5) static u32 card[16][73];static int cards=-1;static u32 vA;
D(x_desc){memcpy(GP(A(1)),card[LD32(A(0)+4)&15],292);RET(0,2)}
D(x_enum){u32 i=A(1);if((int)i>=cards||i>15){ST32(A(2),0);RET(0x887A0002u,3)}static const FN f[10]={x_qi,x_rel,x_rel,x_no4,x_no3,x_no4,x_no3,x_no3,x_desc,x_no3};if(!vA)vA=sys_com("IDXGIAdapter",f,0,10);static u32 o[16];if(!o[i]){o[i]=sys_malloc(16,16);ST32(o[i],vA);ST32(o[i]+4,i);}ST32(A(2),o[i]);RET(0,3)}
static void listcards(void){cards=0;
#ifdef _WIN32
 HMODULE l=LoadLibraryA("dxgi.dll");typedef HRESULT(WINAPI*CF)(const GUID*,void**);CF f=l?(CF)(void*)GetProcAddress(l,"CreateDXGIFactory"):0;static const GUID G={0x7b7166ec,0x21c7,0x44ae,{0xb2,0x1a,0xc9,0xae,0x32,0x1a,0xe3,0x69}};void*o=0;if(!f||f(&G,&o)<0||!o)return;void**v=*(void***)o;
 for(UINT i=0;i<16;i++){void*a=0;if(((HRESULT(WINAPI*)(void*,UINT,void**))v[7])(o,i,&a)<0||!a)break;struct{WCHAR d[128];UINT ven,dev,sub,rev;SIZE_T m[3];LUID id;}q={0};void**w=*(void***)a;if(((HRESULT(WINAPI*)(void*,void*))w[8])(a,&q)>=0){u32*t=card[cards++];memcpy(t,&q,272);for(int k=0;k<3;k++)t[68+k]=q.m[k]>0xffffffffu?0xffffffffu:(u32)q.m[k];memcpy(t+71,&q.id,8);}((ULONG(WINAPI*)(void*))w[2])(a);}((ULONG(WINAPI*)(void*))v[2])(o);
#endif
}
N(CreateDXGIFactory){static u32 vF,o;static const FN f[12]={x_qi,x_rel,x_rel,x_no4,x_no3,x_no4,x_no3,x_enum,x_no3,x_no2,x_no4,x_no3};if(cards<0)listcards();if(!vF){vF=sys_com("IDXGIFactory",f,0,12);o=sys_malloc(16,16);ST32(o,vF);}ST32(A(1),o);RET(0,2)}
// for GetProcAddress
const SYSIMP d3dx_procs[]={{0,"D3DCompile",i_D3DCompile},{0,"GdiplusStartup",i_GdiplusStartup},{0,"GdiplusShutdown",i_GdiplusShutdown},{0,"GdipCreateBitmapFromScan0",i_GdipCreateBitmapFromScan0},{0,"GdipSaveImageToFile",i_GdipSaveImageToFile},{0,"GdipDisposeImage",i_GdipDisposeImage},{0,"CreateDXGIFactory",i_CreateDXGIFactory},{0}};
