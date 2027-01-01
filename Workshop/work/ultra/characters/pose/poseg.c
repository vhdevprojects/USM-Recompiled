// Runs the original pose code of USM.exe as a library (32-bit, no Windows, no game start).
// pose <USM.exe> <skeleton> <anim> <anim skeleton or -> <out> <count> [retarget]
typedef unsigned u; typedef unsigned char b8;
static int sc(int n,int a,int b,int c){int r;__asm__ volatile("int $0x80":"=a"(r):"0"(n),"b"(a),"c"(b),"d"(c):"memory");return r;}
static void put(const char*s){int n=0;while(s[n])n++;sc(4,2,(int)s,n);}
static void hexs(u v){char t[10];for(int i=0;i<8;i++){int d=(v>>(28-4*i))&15;t[i]=d<10?'0'+d:'a'+d-10;}t[8]=' ';t[9]=0;put(t);}
static void die(const char*s){put(s);put("\n");sc(1,1,0,0);}
void*memcpy(void*d,const void*s,u n){b8*a=d;const b8*c=s;while(n--)*a++=*c++;return d;}
void*memset(void*d,int v,u n){b8*a=d;while(n--)*a++=v;return d;}
static b8*map(u addr,u size){struct{u a,l,p,f,fd,o;}m={addr,size,7,0x22|(addr?0x10:0),-1,0};int r=sc(90,(int)&m,0,0);if(r<0&&r>-4096)die("mmap");return(b8*)r;}
static b8*heap;static u hp;
static void* my_alloc(u size,u align,u f){(void)f;if(align<16)align=16;hp=(hp+align-1)&~(align-1);void*p=heap+hp;hp+=size;if(hp>0x8000000)die("heap");return p;}
static void* my_new(u size){return my_alloc(size,16,0);}
static void my_free(void*p){(void)p;}
static int my_zero(void){return 0;}
static b8*load(const char*n){int fd=sc(5,(int)n,0,0);if(fd<0){put(n);die(" open");}u e=sc(19,fd,0,2);sc(19,fd,0,0);b8*p=my_alloc(e+64,64,0);u at=0;while(at<e){int r=sc(3,fd,(int)(p+at),e-at);if(r<=0)die("read");at+=r;}sc(6,fd,0,0);return p;}
static void jump(u at,void*to){b8*p=(b8*)at;p[0]=0xE9;*(u*)(p+1)=(u)to-at-5;}
#define U(p,o) (*(u*)((b8*)(p)+(o)))
#define TC __attribute__((thiscall))
struct user_desc{u entry,base,limit,flags;};
static u rs_=12345;static int my_rimLine(void){rs_=rs_*214013+2531011;return (rs_>>16)&0x7fff;}
static char*my_ncpy(char*d,const char*s,u n){u i=0;for(;i<n&&s[i];i++)d[i]=s[i];for(;i<n;i++)d[i]=0;return d;}
static int my_alpha(int c){c|=32;return c>=97&&c<=122;}
static int my_lower(int c){return c>=65&&c<=90?c+32:c;}
static char*my_strlwr(char*s){for(char*p=s;*p;p++)if(*p>=65&&*p<=90)*p+=32;return s;}
static double my_floor(double x){int i=(int)x;return i>x?i-1:i;}
static double my_ceil(double x){int i=(int)x;return i<x?i+1:i;}
static void missing(void){put("import ");u*f=__builtin_frame_address(0);hexs(f[1]);die("");}
void ci_acos(void);void ci_asin(void);
__asm__("ci_acos: fld %st(0); fmul %st(0),%st; fld1; fsubp; fabs; fsqrt; fxch; fpatan; ret\nci_asin: fld %st(0); fmul %st(0),%st; fld1; fsubp; fabs; fsqrt; fpatan; ret\n");
static void*my_move(void*d,const void*s,u n){b8*a=d;const b8*c=s;if(a<=c)while(n--)*a++=*c++;else while(n--)a[n]=c[n];return d;}
static u fsblock[64];
static u atou(const char*s){u v=0;while(*s)v=v*10+*s++-'0';return v;}
static void segv(int s){u*c=(u*)(&s+1);put("SIGSEGV eip ");hexs(c[14]);put("esp ");hexs(c[7]);put("eax ecx edx esi edi ");hexs(c[11]);hexs(c[10]);hexs(c[9]);hexs(c[5]);hexs(c[4]);u*k=(u*)c[7];put("\nstack ");for(int i=0;i<40;i++)if(k[i]>0x401000&&k[i]<0x86f000)hexs(k[i]);die("");}
__attribute__((force_align_arg_pointer)) void cmain(u*sp){
 char**av=(char**)(sp+1);u ac=sp[0];if(ac<7)die("args");
 static b8 alt[65536];u ss[3]={(u)alt,0,65536};sc(186,(int)ss,0,0);u sa[4]={(u)segv,0,0x08000000,0};sc(67,11,(int)sa,0);
 struct user_desc d={-1u,(u)fsblock,0xfffff,0x51};if(sc(243,(int)&d,0,0)<0)die("tls");
 u sel=d.entry*8+3;__asm__ volatile("mov %w0,%%fs"::"r"(sel));
 heap=map(0,0x8000000);
 b8*x=load(av[1]);map(0x400000,0x900000);u pe=U(x,0x3c);u n=*(unsigned short*)(x+pe+6);b8*s=x+pe+24+*(unsigned short*)(x+pe+20);
 for(u i=0;i<n;i++,s+=40){u vs=U(s,8),va=U(s,12),rs=U(s,16),ro=U(s,20);u c=rs<vs?rs:vs;if(va+c<0x900000)memcpy((void*)(0x400000+va),x+ro,c);}

 for(u i=0x86f000;i<0x86f700;i+=4)U(i,0)=(u)missing;
 U(0x86f25c,0)=(u)my_strlwr;U(0x86f2e8,0)=(u)my_rimLine;U(0x86f2d8,0)=(u)my_ncpy;U(0x86f2dc,0)=(u)my_lower;U(0x86f2e0,0)=(u)my_alpha;U(0x86f320,0)=(u)my_ceil;U(0x86f2c4,0)=(u)my_floor;U(0x86f314,0)=(u)my_move;U(0x86f318,0)=(u)ci_acos;U(0x86f31c,0)=(u)ci_asin;
 jump(0x74a5c0,my_alloc);jump(0x74a600,my_free);jump(0x82206b,my_new);jump(0x822046,my_new);jump(0x82207c,my_free);jump(0x82209a,my_free);jump(0x822293,my_zero);
 static const u I[]={0x853300,0x853320,0x853340,0x853360,0x853380,0x8533b0,0x8533d0,0x8533f0,0x853410,0x8534d0,0x8534f0,0x853510,0x853530,0x853550};for(u i=0;i<14;i++)((void(*)(void))I[i])();
 U(0x96a698,0)=0x3a800000;*(b8*)0x959561=1;for(u i=0;i<4;i++)U(0x9771c0+i*20,0)=0x3f800000;U(0x97718c,0)=0x3f800000;
 u sk=(u)load(av[2]);u an=(u)load(av[3]);u as=sk;
 if(av[4][0]!='-')as=(u)load(av[4]);
 (void)as;u ped=*(u*)(sk+0x2c)==0x646570,gen=*(u*)(sk+0x2c)==0x656e6567;u SV=gen?0x8bd3d0:ped?0x892010:0x891f88,AV=gen?0x8bd408:ped?0x892048:0x891fd0;
 // "generic" skeletons (Eddie Brock with the coat): the kinds of their components are entered as at the start of the game (nalInitListInit)
 if(gen){((void TC(*)(u))0x749ff0)(0x9770e8);((void TC(*)(u))0x749ff0)(0x977100);for(u a=0x864830;a<=0x864ad0;a+=0x20)((void(*)(void))a)();for(u a=0x84b710;a<=0x84b770;a+=0x20)((void(*)(void))a)();((void(*)(u))0x783cf0)(0);}
 U(sk,0)=SV;((void TC(*)(u))U(SV,ped?8:8))(sk);
 U(an,0)=AV;U(an,0x30)=sk;U(an,0x3c)=0;U(an,4)=0;if(gen)((void TC(*)(u))U(AV,4))(an);else if(!ped)((void TC(*)(u))0x5ec3c0)(an);else ((void TC(*)(u))0x5ef3a0)(an);
 if(gen)put("anim ok\n");u inst=((u TC(*)(u,u))U(AV+16,0))(an,sk);
 if(gen)put("inst ok\n");u pose=((u TC(*)(u))U(SV,ped?0x28:0x28))(sk);u def=gen?sk+0xcc:ped?sk+0x60:((u TC(*)(u))0x743820)(sk);
 if(gen){hexs(inst);hexs(pose);hexs(def);hexs(U(inst,0));hexs(U(inst,12));hexs(U(inst,16));hexs(an);hexs(sk);hexs(U(inst,0x14));hexs(U(inst,0x18));hexs(U(def,0));hexs(U(def,4));hexs(U(pose,0));hexs(U(pose,4));put("\n");}u cnt=atou(av[6]);u bones=gen?U(sk,0x60):ped?21:((u TC(*)(u))0x5fb510)(sk);
 int fd=sc(5,(int)av[5],0x241,0644);if(fd<0)die("out");float*m=my_alloc(64*bones+4096,16,0);
 u head[4]={bones,cnt,U(an,0x50),U(an,0x38)};sc(4,fd,(int)head,16);float last=0;
 for(u i=0;i<cnt;i++){float t=cnt>1?(float)i/(cnt-1):0;((void TC(*)(u,float,float,u,u))(gen?0x7946a0:U(U(inst,0),4)))(inst,t,last,pose,def);if(gen&&!i)put("pose ok\n");last=t;memset(m,0,64*bones);((void TC(*)(u,u,float*))U(SV,0x18))(sk,pose,m);sc(4,fd,(int)m,64*bones);}
 sc(6,fd,0,0);sc(1,0,0,0);
}
__asm__(".globl _start\n_start: mov %esp,%eax; and $-16,%esp; push %eax; push %eax; push %eax; push %eax; call cmain\n");
