// The Universal C Runtime for the DLL of a mod. Included at the end of crt.c, uses its files.
#define D_(i) LDF64(c->r[4]+4+4*(i))
#define F_1(i) LDF32(c->r[4]+4+4*(i))
#define W_(a) ((u16*)GP(a))
#define R64c(v) {u64 q_=(u64)(v);c->r[0]=(u32)q_;c->r[2]=(u32)(q_>>32);c->r[4]+=4;return;}
void i_CreateThread(CPU*c);void i_ExitThread(CPU*c);u32 sys_cmdline(void);
N(ucrt_asin)FRET(asin(D_(0))) N(ucrt_atan2)FRET(atan2(D_(0),D_(2))) N(ucrt_cos)FRET(cos(D_(0))) N(ucrt_sin)FRET(sin(D_(0))) N(ucrt_tan)FRET(tan(D_(0))) N(ucrt_exp)FRET(exp(D_(0))) N(ucrt_fmod)FRET(fmod(D_(0),D_(2))) N(ucrt_hypot)FRET(hypot(D_(0),D_(2)))
N(ucrt_pow)FRET(pow(D_(0),D_(2))) N(ucrt_sqrt)FRET(sqrt(D_(0))) N(ucrt_log2f)FRET(log2f(F_1(0))) N(ucrt_roundf)FRET(roundf(F_1(0))) N(ucrt_remainderf)FRET(remainderf(F_1(0),F_1(1))) N(ucrt_lround)RET((i32)llround(D_(0)),0) N(ucrt_lroundf)RET((i32)llround((double)F_1(0)),0)
// memory and text
N(m_calloc){u64 n=(u64)A(0)*A(1);RET(n>>31?0:sys_calloc((u32)n,16),0)} N(m_memcpy){memmove(GP(A(0)),GP(A(1)),A(2));RET(A(0),0)} N(m_memset){memset(GP(A(0)),A(1),A(2));RET(A(0),0)} N(m_memcmp){RET(A(2)?memcmp(GP(A(0)),GP(A(1)),A(2)):0,0)}
N(m_memchr){void*p=A(2)?memchr(GP(A(0)),A(1),A(2)):0;RET(GA(p),0)} N(m_strlen)RET(strlen(S_(A(0))),0) N(m_strcmp)RET(strcmp(S_(A(0)),S_(A(1))),0) N(m_strcpy){strcpy(S_(A(0)),S_(A(1)));RET(A(0),0)} N(m_strcat){strcat(S_(A(0)),S_(A(1)));RET(A(0),0)}
N(m_strnlen){const char*s=S_(A(0));u32 n=0;while(n<A(1)&&s[n])n++;RET(n,0)} N(m_strxfrm){u32 n=(u32)strlen(S_(A(1)));if(A(0)&&A(2)>n)strcpy(S_(A(0)),S_(A(1)));RET(n,0)}
N(m_wcslen){const u16*s=W_(A(0));u32 n=0;while(s[n])n++;RET(n,0)} N(m_wcsnlen){const u16*s=W_(A(0));u32 n=0;while(n<A(1)&&s[n])n++;RET(n,0)} N(m_wcscoll){const u16*a=W_(A(0)),*b=W_(A(1));while(*a&&*a==*b)a++,b++;RET(*a<*b?-1:*a>*b,0)}
N(m_wcsxfrm){const u16*s=W_(A(1));u32 n=0;while(s[n])n++;if(A(0)&&A(2)>n)memcpy(GP(A(0)),s,2*n+2);RET(n,0)}
static u32 lowc(u32 x){return x-'A'<26||(x-0xc0<31&&x!=0xd7)?x+32:x;}static u32 upc(u32 x){return x-'a'<26||(x-0xe0<31&&x!=0xf7)?x-32:x;}N(m_towlower)RET(lowc(A(0)&0xffff),0) N(m_towupper)RET(upc(A(0)&0xffff),0)
// class bits: 1 upper 2 lower 4 digit 8 space 16 punct 32 control 64 blank 128 hex 256 alpha
static u32 cls_(u32 x){if(x>255)return 0x103;u32 r=0;if(x-'A'<26)r|=1|256;if(x-'a'<26)r|=2|256;if(x-'0'<10)r|=4|128;if((x|32)-'a'<6)r|=128;if(x==32||x-9<5)r|=8;if(x==32||x==9)r|=64;if(x<32||x==127)r|=32;else if(x>32&&x<127&&!(r&(256|4)))r|=16;if(x>=0xc0&&x!=0xd7&&x!=0xf7)r|=256|(x<0xdf?1:2);return r;}
N(m_iswctype)RET(cls_(A(0)&0xffff)&A(1),0) N(m_wctype){static const struct{const char*n;u32 m;}K[]={{"alnum",0x107},{"alpha",0x103},{"cntrl",32},{"digit",4},{"graph",0x117},{"lower",2},{"print",0x157},{"punct",16},{"space",8},{"upper",1},{"xdigit",128},{"blank",64},{0,0}};u32 r=0;for(int i=0;K[i].n;i++)if(!strcmp(K[i].n,S_(A(0))))r=K[i].m;RET(r,0)}
N(m_mbrtowc){const u8*s=GP(A(1));if(!s)RET(0,0)if(!A(2))RET(-2,0)if(A(0))ST16(A(0),*s);RET(*s!=0,0)} N(m_wcrtomb){if(!A(0))RET(1,0)ST8(A(0),A(1)<256?A(1):'?');RET(1,0)} N(m_mbrlen){const u8*s=GP(A(0));RET(s&&A(1)&&*s,0)}
N(m_mbsrtowcs){const u8*s=GP(LD32(A(1)));u32 n=0;for(;;n++){if(A(0)){if(n>=A(2)){ST32(A(1),LD32(A(1))+n);break;}ST16(A(0)+2*n,s[n]);}if(!s[n]){if(A(0))ST32(A(1),0);break;}}RET(n,0)}
static u32 lconv;N(m_localeconv){if(!lconv){lconv=sys_calloc(96,16);u32 e=sys_calloc(16,16);strcpy(S_(e+4),".");for(int i=0;i<10;i++)ST32(lconv+4*i,e);ST32(lconv,e+4);memset(GP(lconv+40),127,8);u32 w=e+8;ST16(w,'.');for(int i=12;i<20;i++)ST32(lconv+4*i,e);ST32(lconv+48,w);}RET(lconv,0)}
N(m_one)RET(1,0) N(m_cp)RET(1252,0) N(m_errno)RET(c->fsbase+0x7f0,0) static u32 serr;N(m_strerror){if(!serr)serr=sys_malloc(64,16);snprintf(S_(serr),64,"error %d",(int)A(0));RET(serr,0)}
static char*wn(u32 w,char*o,int cap){const u16*s=W_(w);int i=0;for(;s[i]&&i<cap-1;i++)o[i]=(char)(s[i]<256?s[i]:'?');o[i]=0;return o;}
N(m_strtoll){char*e;const char*s=S_(A(0));long long v=strtoll(s,&e,A(2));if(A(1))ST32(A(1),A(0)+(u32)(e-s));R64c(v)} N(m_strtoull){char*e;const char*s=S_(A(0));u64 v=strtoull(s,&e,A(2));if(A(1))ST32(A(1),A(0)+(u32)(e-s));R64c(v)}
N(m_wcstoll){char b[200],*e;long long v=strtoll(wn(A(0),b,200),&e,A(2));if(A(1))ST32(A(1),A(0)+2*(u32)(e-b));if(1)R64c(v)} N(m_wcstol){char b[200],*e;long long v=strtoll(wn(A(0),b,200),&e,A(2));if(A(1))ST32(A(1),A(0)+2*(u32)(e-b));if(v>0x7fffffff)v=0x7fffffff;if(v<-0x7fffffffll-1)v=-0x7fffffffll-1;RET(v,0)} N(m_wcstoul){char b[200],*e;u64 v=strtoull(wn(A(0),b,200),&e,A(2));if(A(1))ST32(A(1),A(0)+2*(u32)(e-b));RET(v,0)}
N(m_rands){static u64 s;if(!s)s=pl_ns()|1;s^=s<<13;s^=s>>7;s^=s<<17;ST32(A(0),(u32)(s>>16));RET(0,0)}
// formatted output: every value is fetched from the 32 bit list and printed by the host
size_t sys_ufmt(char*o,size_t cap,const char*f,u32 ap){size_t n=0;
#define PUT(p,l) {const char*p_=(p);size_t l_=(l);for(size_t i_=0;i_<l_;i_++){if(n<cap)o[n]=p_[i_];n++;}}
 while(*f){if(*f!='%'){const char*e=strchr(f,'%');size_t l=e?(size_t)(e-f):strlen(f);PUT(f,l)f+=l;continue;}if(f[1]=='%'){PUT("%",1)f+=2;continue;}
  char sp[40]="%",b[600];int k=1;f++;while(strchr("-+ #0",*f)&&*f&&k<8)sp[k++]=*f++;int wd=-1,pr=-1;if(*f=='*'){wd=(i32)LD32(ap);ap+=4;f++;if(wd<0){sp[k++]='-';wd=-wd;}}else if(*f>='0'&&*f<='9')wd=strtol(f,(char**)&f,10);if(*f=='.'){f++;if(*f=='*'){pr=(i32)LD32(ap);ap+=4;f++;}else pr=strtol(f,(char**)&f,10);}
  int l=0;for(;;){if(*f=='l'){l++;f++;}else if(*f=='h'){l--;f++;}else if(*f=='z'||*f=='t'||*f=='w'){if(*f=='w')l=1;f++;}else if(*f=='j'||*f=='L'){l=2;f++;}else if(*f=='I'){if(f[1]=='6'){l=2;f+=3;}else if(f[1]=='3')f+=3;else f++;}else break;}
  char t=*f;if(!t)break;f++;if(wd>=0)k+=snprintf(sp+k,12,"%d",wd);if(pr>=0)k+=snprintf(sp+k,12,".%d",pr);
  if(strchr("diuxXo",t)){i64 v;if(l>=2){v=(i64)LD64(ap);ap+=8;}else{u32 u=LD32(ap);ap+=4;int sg=t=='d'||t=='i';if(l==-1)u=sg?(u32)(i16)u:(u16)u;if(l<=-2)u=sg?(u32)(i8)u:(u8)u;v=sg?(i64)(i32)u:(i64)u;}strcpy(sp+k,"ll");sp[k+2]=t;sp[k+3]=0;int m=snprintf(b,600,sp,(long long)v);if(m>599)m=599;PUT(b,m)}
  else if(strchr("eEfFgGaA",t)){double v=LDF64(ap);ap+=8;sp[k]=t;sp[k+1]=0;int m=snprintf(b,600,sp,v);if(m>599)m=599;PUT(b,m)}
  else if(t=='c'||t=='C'){char ch=(char)LD32(ap);ap+=4;for(int i=1;i<wd&&!strchr(sp,'-');i++)PUT(" ",1)PUT(&ch,1)for(int i=1;i<wd&&strchr(sp,'-');i++)PUT(" ",1)}
  else if(t=='s'||t=='S'){u32 a=LD32(ap);ap+=4;int w=t=='S'||l==1;size_t m=0;const char*s=a?S_(a):"(null)";if(!a)w=0;if(w){while(W_(a)[m]&&(pr<0||m<(size_t)pr))m++;}else while((pr<0||m<(size_t)pr)&&s[m])m++;int left=strchr(sp,'-')!=0;size_t pad=wd>(int)m?wd-m:0;if(!left)for(size_t i=0;i<pad;i++)PUT(" ",1)if(w)for(size_t i=0;i<m;i++){char ch=(char)(W_(a)[i]<256?W_(a)[i]:'?');PUT(&ch,1)}else PUT(s,m)if(left)for(size_t i=0;i<pad;i++)PUT(" ",1)}
  else if(t=='p'){int m=snprintf(b,600,"%08X",LD32(ap));ap+=4;PUT(b,m)}else if(t=='n'){ST32(LD32(ap),n);ap+=4;}}
 return n;}
N(m_vsprintf){u32 o=A(2),cap=A(3);size_t n=sys_ufmt(S_(o),o?cap:0,S_(A(4)),A(6));if(o&&cap)ST8(o+(u32)(n<cap?n:cap-1),0);RET(!o||n<cap||(A(0)&2)?(i32)n:(A(0)&1)&&n==cap?(i32)n:-1,0)}
N(m_vfprintf){char*b=malloc(65536);size_t n=sys_ufmt(b,65535,S_(A(3)),A(5));sys_fwrite(b,(u32)(n>65535?65535:n),A(2));free(b);RET(n,0)} N(m_vfwprintf){char*f=malloc(8192),*b=malloc(65536);u32 g=sys_malloc(8192,16);strcpy(S_(g),wn(A(3),f,8192));size_t n=sys_ufmt(b,65535,S_(g),A(5));sys_fwrite(b,(u32)(n>65535?65535:n),A(2));free(b);free(f);sys_free(g);RET(n,0)}
// files
N(m_iob)RET(iob+32*A(0),0) N(m_wfopen){char p[1200],m[20];RET(sys_fopen(wn(A(0),p,1200),wn(A(1),m,20)),0)} static int getc1(u32 g){int i=fx(g);if(i<3)return-1;int x=fgetc(F_[i].h);if(F_[i].text&&x=='\r'){int y=fgetc(F_[i].h);if(y=='\n')return y;if(y!=EOF)ungetc(y,F_[i].h);}if(x==EOF)ST32(g+12,LD32(g+12)|0x10);return x;}
N(m_getc)RET(getc1(A(0)),0) N(m_fgets){u32 o=A(0);int n=(i32)A(1),k=0;while(k<n-1){int x=getc1(A(2));if(x<0)break;ST8(o+k++,x);if(x=='\n')break;}if(!k)RET(0,0)ST8(o+k,0);RET(o,0)} N(m_putc){char x=(char)A(0);RET(sys_fwrite(&x,1,A(1))?(u8)x:-1,0)} N(m_ungetc){int i=fx(A(1));RET(i<3?-1:ungetc(A(0),F_[i].h),0)}
#ifdef _WIN32
#define FS64 _fseeki64
#define FT64 _ftelli64
#else
#define FS64 fseeko
#define FT64 ftello
#endif
static i64 seek64(int i,i64 o,u32 w){if(i<3||i>=NF||!F_[i].h)return-1;return FS64(F_[i].h,o,w==0?SEEK_SET:w==1?SEEK_CUR:SEEK_END)?-1:FT64(F_[i].h);}
N(m_fseeki64)RET(seek64(fx(A(0)),(i64)LD64(c->r[4]+8),A(3))<0?-1:0,0) N(m_ftelli64){int i=fx(A(0));i64 v=i<3?-1:FT64(F_[i].h);R64c(v)} N(m_lseeki64){i64 v=seek64((int)A(0),(i64)LD64(c->r[4]+8),A(3));R64c(v)} N(m_fileno)RET(fx(A(0)),0) N(m_zero)RET(0,0) N(m_minus)RET(-1,0)
N(m_read){int i=(int)A(0);RET(i<3||i>=NF||!F_[i].h?-1:(i32)fread(GP(A(1)),1,A(2),F_[i].h),0)} N(m_write){int i=(int)A(0);if(i==1||i==2)RET(sys_fwrite(GP(A(1)),A(2),iob+32*i),0)RET(i<3||i>=NF||!F_[i].h?-1:(i32)fwrite(GP(A(1)),1,A(2),F_[i].h),0)}
N(m_fstat64){int i=(int)A(0);u8*o=GP(A(1));memset(o,0,56);if(i>=0&&i<3){ST16(A(1)+6,0x2000);RET(0,0)}if(i>=NF||i<0||!F_[i].h)RET(-1,0)i64 p=FT64(F_[i].h);FS64(F_[i].h,0,SEEK_END);i64 s=FT64(F_[i].h);FS64(F_[i].h,p,SEEK_SET);ST16(A(1)+6,0x81b6);ST16(A(1)+8,1);ST64(A(1)+24,s);RET(0,0)}
// time, start, threads
N(m_time64){i64 t=uxt();if(A(0))ST64(A(0),t);R64c(t)} static struct tm tmof(u32 a){struct tm t;memset(&t,0,sizeof t);for(int i=0;i<9;i++)((int*)&t)[i]=(i32)LD32(a+4*i);return t;}N(m_strftime){struct tm t=tmof(A(3));RET(strftime(S_(A(0)),A(1),S_(A(2)),&t),0)} N(m_wcsftime){char f[300],b[600];struct tm t=tmof(A(3));size_t n=strftime(b,600,wn(A(2),f,300),&t);if(n>=A(1))RET(0,0)for(size_t i=0;i<=n;i++)ST16(A(0)+2*(u32)i,(u8)b[i]);RET(n,0)}
N(m_assert){char a[400],b[400];say("assert: %s in %s line %u",wn(A(0),a,400),wn(A(1),b,400),A(2));sys_exit(75);} N(m_abort){say("abort");rt_trap(c,0,"abort of the mod");} static u32 acm;N(m_acmdln){if(!acm){acm=sys_malloc(16,16);ST32(acm,sys_cmdline());}RET(acm,0)}
N(m_onexit_init){memset(GP(A(0)),0,12);RET(0,0)} N(m_beginthreadex){u32 r=c->r[4];i_CreateThread(c);c->r[4]=r+4;} N(m_setjmp3){static int n;if(n++<3)say("setjmp in the mod: a jump back is not possible");RET(0,0)}
N(m_getenv){static u32 g[40];static char nm[40][40];const char*v=getenv(S_(A(0)));if(!v)RET(0,0)int i=0;for(;i<39&&nm[i][0]&&strcmp(nm[i],S_(A(0)));i++);snprintf(nm[i],40,"%s",S_(A(0)));if(!g[i])g[i]=sys_malloc(2000,16);snprintf(S_(g[i]),2000,"%s",v);RET(g[i],0)}
