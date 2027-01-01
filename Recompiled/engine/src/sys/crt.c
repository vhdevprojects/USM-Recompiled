// msvcr71 and msvcp71 on guest memory. Behaviour (order of qsort, rand, text formats, error values) follows the DLL; test: sys/test_crt.c
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
u32 sys_realloc(u32 p,u32 n);
#define LC(x) ((u32)(x)-'A'<26u?(x)+32:(x))
#define UC(x) ((u32)(x)-'a'<26u?(x)-32:(x))
#define FRET(v) {const double fv_=(v);*c->ft++=fv_;c->r[4]+=4;return;}
// ---- memory
N(malloc){u32 r=sys_malloc(A(0),16);if(!r)say("malloc of %x fails, called from %x",A(0),LD32(c->r[4]));RET(r,0)} N(free){sys_free(A(0));RET(0,0)} N(realloc)RET(sys_realloc(A(0),A(1)),0) N(msize)RET(sys_size(A(0)),0)
N(aligned_malloc){u32 n=A(0),al=(A(1)>4?A(1):4)-1,p=sys_malloc(n+al+4,16);if(!p)RET(0,0)u32 q=(p+4+al)&~al;ST32(q-4,p);RET(q,0)}// layout of the DLL: the game reads the word before
N(aligned_free){if(A(0))sys_free(LD32((A(0)&~3u)-4));RET(0,0)}
N(memmove){memmove(GP(A(0)),GP(A(1)),A(2));RET(A(0),0)}
// ---- text
N(stricmp){const u8*a=GP(A(0)),*b=GP(A(1));int x,y;do{x=*a++;y=*b++;x=LC(x);y=LC(y);}while(x&&x==y);RET(x<y?-1:x>y,0)}
N(strnicmp){const u8*a=GP(A(0)),*b=GP(A(1));u32 n=A(2);int x=0,y=0;while(n--){x=*a++;y=*b++;x=LC(x);y=LC(y);if(!x||x!=y)break;}RET(x<y?-1:x>y,0)}
N(strncmp){const u8*a=GP(A(0)),*b=GP(A(1));u32 n=A(2);int x=0,y=0;while(n--){x=*a++;y=*b++;if(!x||x!=y)break;}RET(x-y,0)}
N(lstrcmpiA){const u8*a=GP(A(0)),*b=GP(A(1));int x,y;do{x=*a++;y=*b++;x=LC(x);y=LC(y);}while(x&&x==y);RET(x<y?-1:x>y,2)}
N(strlwr){for(u8*s=GP(A(0));*s;s++)*s=(u8)LC(*s);RET(A(0),0)} N(strupr){for(u8*s=GP(A(0));*s;s++)*s=(u8)UC(*s);RET(A(0),0)}
N(strdup){const char*s=S_(A(0));if(!s)RET(0,0)u32 n=(u32)strlen(s)+1,p=sys_malloc(n,16);memcpy(GP(p),s,n);RET(p,0)}
N(strncpy){char*d=S_(A(0));const char*s=S_(A(1));u32 n=A(2);while(n&&*s){*d++=*s++;n--;}if(n)memset(d,0,n);RET(A(0),0)}
N(strncat){char*d=S_(A(0));const char*s=S_(A(1));u32 n=A(2);d+=strlen(d);while(n--&&*s)*d++=*s++;*d=0;RET(A(0),0)}
N(strstr){char*s=S_(A(0)),*r=strstr(s,S_(A(1)));RET(r?A(0)+(u32)(r-s):0,0)} N(strchr){char*s=S_(A(0)),*r=strchr(s,(int)A(1));RET(r?A(0)+(u32)(r-s):0,0)} N(strrchr){char*s=S_(A(0)),*r=strrchr(s,(int)A(1));RET(r?A(0)+(u32)(r-s):0,0)}
N(strcspn)RET(strcspn(S_(A(0)),S_(A(1))),0)
static TLS u32 tokp;N(strtok){u32 p=A(0)?A(0):tokp;const char*d=S_(A(1));if(!p)RET(0,0)while(LD8(p)&&strchr(d,LD8(p)))p++;u32 st=p;while(LD8(p)&&!strchr(d,LD8(p)))p++;if(LD8(p)){ST8(p,0);p++;}tokp=p;RET(p==st?0:st,0)}
#define CT(n,e) N(n){int x=(int)A(0);RET((e),0)}
#define DG(x) ((u32)(x)-'0'<10u)
#define UP(x) ((u32)(x)-'A'<26u)
#define LO(x) ((u32)(x)-'a'<26u)
CT(isalpha,UP(x)?0x101:LO(x)?0x102:0) CT(isdigit,DG(x)?4:0) CT(isspace,(x==32||(u32)x-9<5)?8:0) CT(isalnum,UP(x)?0x101:LO(x)?0x102:DG(x)?4:0) CT(isxdigit,DG(x)||(u32)UC(x)-'A'<6u?0x80:0) CT(tolower,LC(x)) CT(toupper,UC(x)) N(ismbblead)RET(0,0)
// numbers: long is 32 bit
static u32 num(const char*s,const char**e,int b,int sg){const char*o=s;while(*s==32||(u32)(u8)*s-9<5)s++;int neg=0;if(*s=='-'){neg=1;s++;}else if(*s=='+')s++;if(b<0||b==1||b>36){*e=o;return 0;}if(!b)b=*s=='0'?(s[1]=='x'||s[1]=='X'?16:8):10;if(b==16&&*s=='0'&&(s[1]=='x'||s[1]=='X'))s+=2;u64 v=0;int any=0,ov=0;for(;;s++){int d=(u8)*s;if(DG(d))d-='0';else if(UP(UC(d)))d=UC(d)-'A'+10;else break;if(d>=b)break;any=1;v=v*b+d;if(v>>32)ov=1,v&=0xffffffff;}*e=any?s:o;if(!any)return 0;
 if(sg){if(ov||(!neg&&v>0x7fffffff)||(neg&&v>0x80000000u))return neg?0x80000000u:0x7fffffff;}else if(ov)return neg?1:0xffffffffu;return neg?0u-(u32)v:(u32)v;}
N(strtol){const char*s=S_(A(0)),*e;u32 v=num(s,&e,(int)A(2),1);if(A(1))ST32(A(1),A(0)+(u32)(e-s));RET(v,0)} N(strtoul){const char*s=S_(A(0)),*e;u32 v=num(s,&e,(int)A(2),0);if(A(1))ST32(A(1),A(0)+(u32)(e-s));RET(v,0)}
N(atoi){const char*s=S_(A(0));while(*s==32||(u32)(u8)*s-9<5)s++;int neg=*s=='-';if(neg||*s=='+')s++;u32 v=0;while(DG((u8)*s))v=v*10+(*s++-'0');RET(neg?0u-v:v,0)}
// only decimal numbers, as the old DLL: no hex, inf, nan; d is an exponent letter too
static double flt(const char*s,const char**e){char b[400];int n=0,dg=0;const char*o=s;while(*s==32||(u32)(u8)*s-9<5)s++;if(*s=='-'||*s=='+')b[n++]=*s++;while(DG((u8)*s)){if(n<380)b[n++]=*s;s++;dg++;}if(*s=='.'){b[n++]=*s++;while(DG((u8)*s)){if(n<380)b[n++]=*s;s++;dg++;}}if(!dg){*e=o;return 0;}if(*s=='e'||*s=='E'||*s=='d'||*s=='D'){const char*q=s+1;if(*q=='-'||*q=='+')q++;if(DG((u8)*q)){b[n++]='e';s++;if(*s=='-'||*s=='+')b[n++]=*s++;while(DG((u8)*s)){if(n<395)b[n++]=*s;s++;}}}b[n]=0;*e=s;return strtod(b,0);}
N(atof){const char*e;double v=flt(S_(A(0)),&e);FRET(v)} N(strtod){const char*s=S_(A(0)),*e;double v=flt(s,&e);if(A(1))ST32(A(1),A(0)+(u32)(e-s));FRET(v)}
N(itoa){u32 v=A(0),b=A(2);char t[40],*o=S_(A(1));int n=0;if(b==10&&(i32)v<0){*o++='-';v=0u-v;}do{u32 d=v%b;t[n++]=(char)(d<10?'0'+d:'a'+d-10);v/=b;}while(v);while(n)*o++=t[--n];*o=0;RET(A(1),0)}
// ---- printf. Arguments lie in guest memory from ap on. Returns the full length; writes at most cap bytes without an end mark
typedef struct{char*o;size_t cap,n;}OUTB;static void pc(OUTB*b,int ch){if(b->n<b->cap)b->o[b->n]=(char)ch;b->n++;}static void ps(OUTB*b,const char*s,size_t n){while(n--)pc(b,*s++);}
// floating point as the old DLL: 17 digits first, then rounded again on the text; infinite and nan are such texts too
static int rnd(char*d,int n,int k,int*x){if(k<0){n=0;}else if(k<n){int up=d[k]>='5';n=k;while(up&&n){if(d[n-1]=='9'){d[--n]='0';}else{d[n-1]++;up=0;n=k;}}if(up){memmove(d+1,d,k);d[0]='1';++*x;n=k?k:1;}else n=k;}return n;}
static int fdig(char*t,double v,u64 q,int k,int p,int alt){char d[60];int nd,x,n=0,up=k<'a',g=(k|32)=='g',e=(k|32)=='e',z=0;if(v!=v||v-v!=0){const char*c=v==v?"1#INF":(q>>63)&&!(q<<13)?"1#IND":(q>>51&1)?"1#QNAN":"1#SNAN";strcpy(d,c);nd=(int)strlen(d);x=0;}else if(v==0){d[0]='0';nd=1;x=0;z=1;}else{char b[40];snprintf(b,40,"%.16e",v);d[0]=b[0];memcpy(d+1,b+2,16);nd=17;x=atoi(b+19);while(nd>1&&d[nd-1]=='0')nd--;}
 if(g){if(!p)p=1;if(!z)nd=rnd(d,nd,p,&x);int xx=z?-1:x;if(xx<-4||xx>=p){e=1;p--;}else p=p-1-xx;}else if(e){nd=rnd(d,nd,p+1,&x);}else if(!z){int k0=x+1+p;if(k0<0){nd=1;d[0]='0';x=0;}else{int x0=x;nd=rnd(d,nd,k0,&x);if(!nd||(k0==0&&x==x0)){nd=1;d[0]='0';x=0;}}}
#define DD(i) ((i)>=0&&(i)<nd?d[i]:'0')
 int m;if(e){t[n++]=DD(0);m=n;if(p||alt)t[n++]='.';for(int i=1;i<=p&&n<690;i++)t[n++]=DD(i);}else{if(x<0)t[n++]='0';else for(int i=0;i<=x&&n<690;i++)t[n++]=DD(i);m=n;if(p||alt)t[n++]='.';for(int i=1;i<=p&&n<690;i++)t[n++]=DD(x+i);}
 if(g&&!alt){int f=0;for(int i=m;i<n;i++)if(t[i]=='.')f=1;if(f){while(t[n-1]=='0')n--;if(t[n-1]=='.')n--;}}if(e)n+=sprintf(t+n,"%c%c%03d",up?'E':'e',x<0?'-':'+',x<0?-x:x);return n;}
size_t sys_vfmt(char*o,size_t cap,const char*f,u32 ap){OUTB b={o,cap,0};while(*f){if(*f!='%'){pc(&b,*f++);continue;}const char*st=f++;char fl[12];int nf=0,w=-1,p=-1,left=0,zero=0,plus=0,alt=0,sp=0;(void)st;for(;;f++){if(*f=='-')left=1;else if(*f=='0')zero=1;else if(*f=='+')plus=1;else if(*f=='#')alt=1;else if(*f==' ')sp=1;else break;}
  if(*f=='*'){w=(i32)LD32(ap);ap+=4;f++;if(w<0){left=1;w=-w;}}else if(DG(*f)){w=0;while(DG(*f))w=w*10+*f++-'0';}if(*f=='.'){f++;p=0;if(*f=='*'){p=(i32)LD32(ap);ap+=4;f++;}else while(DG(*f))p=p*10+*f++-'0';}
  int sz=0;for(;;){if(*f=='h'){sz=1;f++;}else if(*f=='l'){if(f[1]=='l'){sz=8;f+=2;}else{sz=4;f++;}}else if(*f=='L'){f++;}else if(*f=='w'){sz=4;f++;}else if(*f=='I'&&f[1]=='6'&&f[2]=='4'){sz=8;f+=3;}else if(*f=='I'&&f[1]=='3'&&f[2]=='2')f+=3;else break;}
  int k=*f;if(!k)break;f++;char t[800];const char*s=t;int n=0;char pre[4];int np=0;
  switch(k){
  case 'd':case 'i':case 'u':case 'x':case 'X':case 'o':case 'p':{u64 v;if(k=='p'){v=LD32(ap);ap+=4;k='X';p=8;}else if(sz==8){v=LD64(ap);ap+=8;}else{v=LD32(ap);ap+=4;if(sz==1)v=(k=='d'||k=='i')?(u64)(i64)(i16)v:(u16)v;else if(k=='d'||k=='i')v=(u64)(i64)(i32)v;}
   if(k=='d'||k=='i'){if((i64)v<0){pre[np++]='-';v=0-v;}else if(plus)pre[np++]='+';else if(sp)pre[np++]=' ';}u32 B=k=='x'||k=='X'?16:k=='o'?8:10;if(alt&&v&&B==16){pre[np++]='0';pre[np++]=(char)k;}char r[70];int m=0;while(v){u32 d=(u32)(v%B);r[m++]=(char)(d<10?'0'+d:(k=='X'?'A':'a')+d-10);v/=B;}int mi=p<0?1:p;if(alt&&B==8&&mi<=m)mi=m+1;if(mi>700)mi=700;while(m<mi&&n<mi-m)t[n++]='0';while(m)t[n++]=r[--m];if(p>=0)zero=0;break;}
  case 'c':case 'C':t[0]=(char)LD32(ap);ap+=4;n=1;break;
  case 's':case 'S':{u32 a=LD32(ap);ap+=4;int wide=(k=='S')?sz!=1:sz==4;if(!a){s="(null)";n=6;if(p>=0&&p<n)n=p;}else if(wide){const u16*q=GP(a);while(q[n]&&(p<0||n<p)&&n<799){t[n]=(char)(q[n]<256?q[n]:'?');n++;}}else{s=S_(a);if(p<0)n=(int)strlen(s);else while(n<p&&s[n])n++;}break;}
  case 'e':case 'E':case 'f':case 'g':case 'G':{double v=LDF64(ap);ap+=8;if(p<0)p=6;if(p>300)p=300;u64 q;memcpy(&q,&v,8);if((q>>63)&&q<<1){pre[np++]='-';v=-v;}else if(plus)pre[np++]='+';else if(sp)pre[np++]=' ';
   n=fdig(t,v,q,k,p,alt);break;}
  case 'n':ST32(LD32(ap),(u32)b.n);ap+=4;continue;
  default:pc(&b,k);continue;}
  int pad=w-n-np;if(pad<0)pad=0;if(!left&&!zero)while(pad){pc(&b,' ');pad--;}ps(&b,pre,np);if(!left&&zero)while(pad){pc(&b,'0');pad--;}ps(&b,s,n);while(pad){pc(&b,' ');pad--;}}return b.n;}
N(sprintf){char*o=S_(A(0));size_t n=sys_vfmt(o,~(size_t)0>>1,S_(A(1)),c->r[4]+12);o[n]=0;RET(n,0)} N(vsprintf){char*o=S_(A(0));size_t n=sys_vfmt(o,~(size_t)0>>1,S_(A(1)),A(2));o[n]=0;RET(n,0)}
static u32 snp(u32 o,u32 cap,u32 f,u32 ap){size_t n=sys_vfmt(S_(o),cap,S_(f),ap);if(n<cap)ST8(o+(u32)n,0);return n>cap?0xffffffffu:(u32)n;}
N(snprintf)RET(snp(A(0),A(1),A(2),c->r[4]+16),0) N(vsnprintf)RET(snp(A(0),A(1),A(2),A(3)),0)
N(sscanf){const char*f=S_(A(1));char q[600];int n=0;void*p[20]={0};int np=0;u32 ap=c->r[4]+12;while(*f&&n<580){if(*f!='%'){q[n++]=*f++;continue;}q[n++]=*f++;if(*f=='%'){q[n++]=*f++;continue;}int st=0;if(*f=='*'){st=1;q[n++]=*f++;}while(DG(*f))q[n++]=*f++;int l=0,h=0;while(*f=='l'||*f=='h'||*f=='L'){if(*f=='h')h++;else l++;f++;}if(*f=='I'&&f[1]=='6'){f+=3;l=2;}
  if(strchr("efgEG",*f)){if(l)q[n++]='l';}else if(strchr("diouxX",*f)){if(l>1){q[n++]='l';q[n++]='l';}else if(h)q[n++]='h';}if(*f=='['){q[n++]=*f++;if(*f=='^')q[n++]=*f++;if(*f==']')q[n++]=*f++;while(*f&&*f!=']')q[n++]=*f++;}if(*f)q[n++]=*f++;if(!st&&np<20){p[np++]=GP(LD32(ap));ap+=4;}}q[n]=0;
 int r=sscanf(S_(A(0)),q,p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9],p[10],p[11],p[12],p[13],p[14],p[15],p[16],p[17],p[18],p[19]);RET(r,0)}
// ---- mathematics
N(floor)FRET(floor(LDF64(c->r[4]+4))) N(ceil)FRET(ceil(LDF64(c->r[4]+4))) N(ldexp)FRET(ldexp(LDF64(c->r[4]+4),(int)A(2))) N(frexp){int e;double v=frexp(LDF64(c->r[4]+4),&e);ST32(A(2),e);FRET(v)}
N(finite){double v=LDF64(c->r[4]+4);RET(v-v==0,0)}
N(CIacos){c->ft[-1]=acos(c->ft[-1]);c->r[4]+=4;} N(CIasin){c->ft[-1]=asin(c->ft[-1]);c->r[4]+=4;} N(CIfmod){double y=c->ft[-1],x=c->ft[-2];c->ft--;c->ft[-1]=fmod(x,y);c->r[4]+=4;} N(CIpow){double y=c->ft[-1],x=c->ft[-2];c->ft--;c->ft[-1]=pow(x,y);c->r[4]+=4;}
N(controlfp){static TLS u32 w=0x9001f;w=(w&~A(1))|(A(0)&A(1));RET(w,0)}
static TLS u32 seed=1;N(srand){seed=A(0);RET(0,0)} N(rand){seed=seed*214013u+2531011u;RET((seed>>16)&0x7fff,0)}
// ---- sorting: the same steps as the DLL, so equal elements end in the same order
typedef struct{CPU*c;u32 f,w;}QS;
static int cm(QS*q,u32 a,u32 b){CPU*c=q->c;c->r[4]-=12;ST32(c->r[4]+8,b);ST32(c->r[4]+4,a);ST32(c->r[4],0);ICALL(q->f)c->r[4]+=8;return(int)c->r[0];}
static void sw(QS*q,u32 a,u32 b){if(a==b)return;u8*x=GP(a),*y=GP(b);for(u32 i=0;i<q->w;i++){u8 t=x[i];x[i]=y[i];y[i]=t;}}
N(qsort){u32 base=A(0),num=A(1);QS q={c,A(3),A(2)};u32 w=q.w,sp0=c->r[4];if(num>=2&&w){u32 ls[32],hs[32];int sp=0;u32 lo=base,hi=base+w*(num-1);for(;;){u32 size=(hi-lo)/w+1;if(size<=8){while(hi>lo){u32 m=lo;for(u32 p=lo+w;p<=hi;p+=w)if(cm(&q,p,m)>0)m=p;sw(&q,m,hi);hi-=w;}}
  else{u32 mid=lo+size/2*w,l=lo,h=hi;if(cm(&q,lo,mid)>0)sw(&q,lo,mid);if(cm(&q,lo,hi)>0)sw(&q,lo,hi);if(cm(&q,mid,hi)>0)sw(&q,mid,hi);
   for(;;){if(mid>l)do l+=w;while(l<mid&&cm(&q,l,mid)<=0);if(mid<=l)do l+=w;while(l<=hi&&cm(&q,l,mid)<=0);do h-=w;while(h>mid&&cm(&q,h,mid)>0);if(h<l)break;sw(&q,l,h);if(mid==h)mid=l;}
   h+=w;if(mid<h)do h-=w;while(h>mid&&!cm(&q,h,mid));if(mid>=h)do h-=w;while(h>lo&&!cm(&q,h,mid));
   if(h-lo>=hi-l){if(lo<h){ls[sp]=lo;hs[sp++]=h;}if(l<hi){lo=l;continue;}}else{if(l<hi){ls[sp]=l;hs[sp++]=hi;}if(lo<h){hi=h;continue;}}}
  if(--sp<0)break;lo=ls[sp];hi=hs[sp];}}c->r[4]=sp0;RET(0,0)}
N(bsearch){u32 k=A(0),lo=A(1),n=A(2);QS q={c,A(4),A(3)};u32 w=q.w,hi=lo+(n-1)*w,r=0,sp0=c->r[4];if(n)while(lo<=hi){u32 h=n/2;if(h){u32 mid=lo+(n&1?h:h-1)*w;int x=cm(&q,k,mid);if(!x){r=mid;break;}if(x<0){hi=mid-w;n=n&1?h:h-1;}else{lo=mid+w;n=h;}}else{if(n&&!cm(&q,k,lo))r=lo;break;}}c->r[4]=sp0;RET(r,0)}
// ---- time
static u64 t00;N(clock)RET((pl_ns()-t00)/1000000,0) static i64 uxt(void){return(i64)(pl_unix100ns()/10000000u)-11644473600ll;}
N(time){u32 t=(u32)uxt();if(A(0))ST32(A(0),t);RET(t,0)} N(strdate){int o[8];pl_local(uxt(),o);snprintf(S_(A(0)),9,"%02d/%02d/%02d",o[1],o[3],o[0]%100);RET(A(0),0)} N(strtime){int o[8];pl_local(uxt(),o);snprintf(S_(A(0)),9,"%02d:%02d:%02d",o[4],o[5],o[6]);RET(A(0),0)}
// ---- FILE: the guest sees 32 bytes, _flag at 12 and _file at 16 are kept right
#define NF 128
static struct{FILE*h;u32 g;int text,wr;}F_[NF];static u32 iob;static PLM*fm;
static u32 fnew(FILE*h,int text,int wr){if(!h)return 0;pl_lock(fm);for(int i=3;i<NF;i++)if(!F_[i].h){F_[i].h=h;F_[i].text=text;F_[i].wr=wr;u32 g=i<20?iob+32*i:F_[i].g?F_[i].g:sys_malloc(32,16);F_[i].g=g;memset(GP(g),0,32);ST32(g+12,wr?2:1);ST32(g+16,i);pl_unlock(fm);return g;}pl_unlock(fm);fclose(h);return 0;}
static int fx(u32 g){if(!g)return-1;int i=(int)LD32(g+16);return i>=0&&i<NF&&F_[i].h?i:-1;}
u32 sys_fopen(const char*p,const char*m){char q[1200];int wr=m[0]!='r'||strchr(m,'+')!=0;if(!sys_find(p,q,1200,wr)&&!wr)return 0;if(wr&&!pl_own(q))return 0;char mm[4]={m[0],'b',0,0};if(strchr(m,'+'))mm[2]='+';return fnew(fopen(q,mm),!strchr(m,'b'),wr);}
u32 sys_fwrite(const void*b,u32 n,u32 g){int i=fx(g);if(i<0&&(g==iob+32||g==iob+64))i=g==iob+32?1:2;if(i<0)return 0;if(i==1||i==2){say("%s: %.*s",i==1?"stdout":"stderr",(int)(n>1500?1500:n),(const char*)b);return n;}if(!F_[i].text)return(u32)fwrite(b,1,n,F_[i].h);const char*s=b;for(u32 k=0;k<n;k++){if(s[k]=='\n')fputc('\r',F_[i].h);if(fputc((u8)s[k],F_[i].h)==EOF)return k;}return n;}
N(fopen){u32 h=sys_fopen(S_(A(0)),S_(A(1)));static int n;if(n++<200)say("fopen %s %s -> %x",S_(A(0)),S_(A(1)),h);RET(h,0)}
int sys_fclose(u32 g){int i=fx(g);if(i<3)return-1;fclose(F_[i].h);F_[i].h=0;ST32(g+12,0);return 0;}N(fclose)RET(sys_fclose(A(0)),0)
N(fread){int i=fx(A(3));u32 s=A(1),n=A(2);if(i<3||!s||!n)RET(0,0)u64 w=(u64)s*n,g=0;u8*b=GP(A(0));if(!F_[i].text)g=fread(b,1,(size_t)w,F_[i].h);else while(g<w){int x=fgetc(F_[i].h);if(x==EOF)break;if(x=='\r'){int y=fgetc(F_[i].h);if(y=='\n')x=y;else if(y!=EOF)ungetc(y,F_[i].h);}if(x==26){break;}b[g++]=(u8)x;}if(g<w)ST32(A(3)+12,LD32(A(3)+12)|(ferror(F_[i].h)?0x20:0x10));RET(g/s,0)}
N(fwrite){u32 s=A(1),n=A(2);if(!s||!n)RET(0,0)RET(sys_fwrite(GP(A(0)),s*n,A(3))/s,0)}
N(fseek){int i=fx(A(0));if(i<3)RET(-1,0)ST32(A(0)+12,LD32(A(0)+12)&~0x10u);RET(fseek(F_[i].h,(long)(i32)A(1),A(2)==0?SEEK_SET:A(2)==1?SEEK_CUR:SEEK_END)?-1:0,0)}
N(ftell){int i=fx(A(0));RET(i<3?-1:(i32)ftell(F_[i].h),0)} N(fflush){int i=A(0)?fx(A(0)):-1;if(i>=3)fflush(F_[i].h);RET(0,0)} N(flushall){for(int i=3;i<NF;i++)if(F_[i].h&&F_[i].wr)fflush(F_[i].h);RET(0,0)}
N(fputs){const char*s=S_(A(0));sys_fwrite(s,(u32)strlen(s),A(1));RET(0,0)} static u32 vfp(u32 g,u32 f,u32 ap){char b[8192];size_t n=sys_vfmt(b,8191,S_(f),ap);if(n>8191)n=8191;sys_fwrite(b,(u32)n,g);return(u32)n;}
N(fprintf)RET(vfp(A(0),A(1),c->r[4]+12),0) N(printf)RET(vfp(iob+32,A(0),c->r[4]+8),0)
N(tmpfile)RET(fnew(tmpfile(),0,1),0) N(fstat){int i=(int)A(0);if(i<3||i>=NF||!F_[i].h)RET(-1,0)u8*o=GP(A(1));memset(o,0,36);long p=ftell(F_[i].h);fseek(F_[i].h,0,SEEK_END);long s=ftell(F_[i].h);fseek(F_[i].h,p,SEEK_SET);ST16(A(1)+6,0x81b6);ST16(A(1)+8,1);ST32(A(1)+20,s);RET(0,0)}
N(getcwd){u32 b=A(0);int n=(int)strlen(sys_vdir)+1;if(!b)b=sys_malloc(n>(int)A(1)?n:A(1),16);else if(n>(int)A(1))RET(0,0)memcpy(GP(b),sys_vdir,n);RET(b,0)}
N(chdir){say("chdir %s: ignored",S_(A(0)));RET(0,0)} N(mkdir){char q[1200];if(sys_find(S_(A(0)),q,1200,1))RET(-1,0)RET(pl_mkdir(q)?0:-1,0)}
// ---- start and end
static u32 dfmode,dcommode,dacmdln,dfdiv,dargv,denv,dC;
N(p_fmode)RET(dfmode,0) N(p_commode)RET(dcommode,0) N(zero0)RET(0,0) N(getmainargs){ST32(A(0),1);ST32(A(1),dargv);ST32(A(2),denv);RET(0,0)}
N(initterm){u32 a=A(0),b=A(1);int n=0;for(;a<b;a+=4){u32 f=LD32(a);if(f){n++;c->r[4]-=4;ST32(c->r[4],0);ICALL(f)}}say("start code: %d functions of the table ran",n);RET(0,0)}
N(onexit)RET(A(0),0) N(exit_){sys_ending=1;say("exit(%d)",(int)A(0));for(int i=3;i<NF;i++)if(F_[i].h)fflush(F_[i].h);sys_exit((int)A(0));} N(quit){say("the C runtime was told to stop: %s",sys_name(0)?sys_name(0):"");sys_exit(3);} N(setlocale)RET(dC,0)
N(purecall){rt_trap(c,0,"pure virtual call");} N(throw_){say("C++ exception, object %x type %x",A(0),A(1));rt_trap(c,0,"C++ throw");} N(frameh){rt_trap(c,0,"exception handler called");}
// ---- exception, std::string (28 bytes: allocator, 16 bytes or pointer, length, room), std::ofstream (vbtable, file at 0x5C, ios at 0x60)
static u32 vex,vbt,vsd;N(ex_ctor){u32 t=c->r[1];ST32(t,vex);ST32(t+4,0);ST32(t+8,0);RET(t,0)} N(ex_copy){u32 t=c->r[1],o=A(0);ST32(t,vex);ST32(t+8,LD32(o+8));if(LD32(o+8)&&LD32(o+4)){const char*s=S_(LD32(o+4));u32 n=(u32)strlen(s)+1,p=sys_malloc(n,16);memcpy(GP(p),s,n);ST32(t+4,p);}else ST32(t+4,LD32(o+4));RET(t,1)} N(ex_dtor){u32 t=c->r[1];if(LD32(t+8))sys_free(LD32(t+4));RET(0,0)} N(ti_dtor)RET(0,0)
static void sset(u32 t,const char*s,u32 n){u32 p=t+4,r=15;if(n>15){r=n|15;p=sys_malloc(r+1,16);ST32(t+4,p);}ST32(t+20,n);ST32(t+24,r);memcpy(GP(p),s,n);ST8(p+n,0);}
N(str_ctor){u32 t=c->r[1];const char*s=S_(A(0));sset(t,s,(u32)strlen(s));RET(t,1)} N(str_copy){u32 t=c->r[1],o=A(0);sset(t,S_(LD32(o+24)>15?LD32(o+4):o+4),LD32(o+20));RET(t,1)} N(str_dtor){u32 t=c->r[1];if(LD32(t+24)>15)sys_free(LD32(t+4));ST32(t+24,15);ST32(t+20,0);ST8(t+4,0);RET(0,0)}
N(nomem){say("std::bad_alloc");rt_trap(c,0,"no memory");}
static void osopen(u32 t,const char*p,int m){u32 h=sys_fopen(p,m&8?(m&0x20?"ab":"a"):(m&0x20?"wb":"w"));say("ofstream %s -> %x",p,h);ST32(t+0x5C,h);if(!h)ST32(t+0x68,LD32(t+0x68)|2);}static void osinit(u32 t){memset(GP(t),0,0xA8);ST32(t,vbt);ST32(t+0x60,vsd);}
N(os_ctor0){u32 t=c->r[1];osinit(t);RET(t,1)} N(os_ctor){u32 t=c->r[1];osinit(t);osopen(t,S_(A(0)),(int)A(1));RET(t,4)} N(os_open){osopen(c->r[1],S_(A(0)),(int)A(1));RET(0,3)} static void oscl(u32 t){if(LD32(t+0x5C)){sys_fclose(LD32(t+0x5C));ST32(t+0x5C,0);}} N(os_close){oscl(c->r[1]);RET(0,0)} N(os_put){u32 h=LD32(A(0)+0x5C);const char*s=S_(A(1));if(h)sys_fwrite(s,(u32)strlen(s),h);RET(A(0),0)}
static u32 D(u32 n){return sys_calloc(n,16);}
void sys_crt_init(void){t00=pl_ns();fm=pl_mutex();iob=D(32*20);for(int i=0;i<20;i++){ST32(iob+32*i+16,i);}F_[0].h=stdin;F_[1].h=stdout;F_[2].h=stderr;for(int i=0;i<3;i++)F_[i].g=iob+32*i;
 dfmode=D(4);dcommode=D(4);dfdiv=D(4);dC=D(4);ST8(dC,'C');char q[700];int n=snprintf(q,700,"\"%s\\USM.exe\"",sys_vdir)+1;u32 s=D(n);memcpy(GP(s),q,n);dacmdln=D(4);ST32(dacmdln,s);dargv=D(8);ST32(dargv,s);denv=D(4);vex=D(16);ST32(vex,sys_code(i_ti_dtor,"exception dtor"));ST32(vex+4,sys_code(i_zero0,"exception what"));vsd=D(16);ST32(vsd,sys_code(i_ti_dtor,"ios dtor"));vbt=D(8);ST32(vbt+4,0x60);
 for(SYSIMP*i=sys_imports;i->name;i++)if(!i->f){if(!strcmp(i->name,"_iob"))i->data=iob;else if(!strcmp(i->name,"_acmdln"))i->data=dacmdln;else if(!strcmp(i->name,"_adjust_fdiv"))i->data=dfdiv;}}
#include "crt_mod.inc"
