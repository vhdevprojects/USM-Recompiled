// USER32 and the window through SDL3. The game sees one window whose client area is the "screen": screen and client coordinates are the same.
#include "sdl.h"
#include <stdio.h>
#include <stdlib.h>
SDLT*sdl(void){static SDLT t;static int st;if(st)return st>0?&t:0;st=-1;const char*n=getenv("USM_SDL");void*h=n&&!strcmp(n,"none")?0:lib_near(n?n:
#ifdef _WIN32
 "SDL3.dll"
#else
 "libSDL3.so.0"
#endif
 );if(!h){say("SDL3 is not there: no window, no keys, no sound");/* going on without a window helps nobody; USM_SDL=none asks for it (tests) */if(!n||strcmp(n,"none"))pl_fatal("SDL3 (SDL3.dll, on Linux libSDL3.so.0) is missing. It belongs into the folder of the program.\n\nWithout it there is no window, no input and no sound. Please copy it back or run the launcher again.");return 0;}int bad=0;
#define X(n) if(!(*(void**)&t.n=pl_sym(h,"SDL_" #n))){say("SDL_" #n " is missing");bad=1;}
 SDLF(X)
#undef X
 if(bad)return 0;st=1;return&t;}
#define HWN 0x30010u
static u32 wthread;static SDL_Window*W_;static int lw=800,lh=600,vw=1920,vh=1080,cx=400,cy=300,rx_,ry_,rz,mb,focus=1,vid,quit;static u32 wproc,wclass_proc[16],wstyle,wdata;static char wname[16][64];static int ncls;
static u32 vthread;void sys_video(void);static u8 dik[256],vks[256],vka[256];static u8 vkc[256];void(*sys_keys)(u8 d[256]);
void*sys_hwnd(u32 h){(void)h;if(!W_)return 0;
#ifdef _WIN32
 return sdl()->GetPointerProperty(sdl()->GetWindowProperties(W_),SDL_PROP_WINDOW_WIN32_HWND_POINTER,0);
#else
 return W_;
#endif
}u32 sys_hwnd_g(void*w){return w?HWN:0;}
void sys_mouse(int*x,int*y,int*z,int*b){*x=rx_;*y=ry_;*z=rz;*b=mb;rx_=ry_=rz=0;}int sys_focus(void){return focus;}void sys_view(int*w,int*h){*w=lw;*h=lh;}
// ---- keys: USB scancode -> DIK, virtual key
static const u8 sd[]={0,0,0,0,30,48,46,32,18,33,34,35,23,36,37,38,50,49,24,25,16,19,31,20,22,47,17,45,21,44,2,3,4,5,6,7,8,9,10,11,28,1,14,15,57,12,13,26,27,43,43,39,40,41,51,52,53,58,59,60,61,62,63,64,65,66,67,68,87,88,0xB7,70,0xC5,0xD2,0xC7,0xC9,0xD3,0xCF,0xD1,0xCD,0xCB,0xD0,0xC8,69,0xB5,55,74,78,0x9C,79,80,81,75,76,77,71,72,73,82,83,0x56,0xDD};
static const u8 sv[]={0,0,0,0,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,49,50,51,52,53,54,55,56,57,48,13,27,8,9,32,0xBD,0xBB,0xDB,0xDD,0xDC,0xDC,0xBA,0xDE,0xC0,0xBC,0xBE,0xBF,0x14,0x70,0x71,0x72,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7A,0x7B,0x2C,0x91,0x13,0x2D,0x24,0x21,0x2E,0x23,0x22,0x27,0x25,0x28,0x26,0x90,0x6F,0x6A,0x6D,0x6B,0x0D,0x61,0x62,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x60,0x6E,0xE2,0x5D};
static int todik(u32 s){if(s<sizeof sd)return sd[s];switch(s){case 224:return 29;case 225:return 42;case 226:return 56;case 227:return 0xDB;case 228:return 0x9D;case 229:return 54;case 230:return 0xB8;case 231:return 0xDC;case 104:return 0x64;case 105:return 0x65;case 106:return 0x66;}return 0;}
static int chr(u32 s){if(s>=sizeof sv||s<4)return 0;SDLT*q=sdl();u32 k=q&&vid?q->GetKeyFromScancode((SDL_Scancode)s,0,0):0;if(k>=32&&k<256)return k>='a'&&k<='z'?k-32:k>=0xe0&&k!=0xf7?k-32:k;if(k==13||k==27||k==8||k==9)return k;if(k)return 0;int v=sv[s];return v>=48&&v<=90?v:v==0xBD?'-':v==0xBB?'=':v==0xBC?',':v==0xBE?'.':v==0xBF?'/':v==0xBA?';':v==32||v==13||v==27||v==8||v==9?v:0;}
static int tovk(u32 s){if(s<sizeof sv){int v=sv[s];if(s>=4&&s<=29){int c=chr(s);if(c>='A'&&c<='Z')v=c;}return v;}switch(s){case 224:case 228:return 0x11;case 225:case 229:return 0x10;case 226:case 230:return 0x12;case 227:return 0x5B;case 231:return 0x5C;}return 0;}
N(MapVirtualKeyA){u32 a=A(0),r=0;if(A(1)==1||A(1)==3){for(u32 s=4;s<232;s++)if(todik(s)==(int)a&&a){r=tovk(s);if(r)vkc[r]=(u8)chr(s);break;}}else if(A(1)==0){for(u32 s=4;s<232;s++)if(tovk(s)==(int)a&&a){r=todik(s)&0x7f;break;}}else if(A(1)==2)r=a<256?vkc[a]?vkc[a]:(a>=48&&a<=90)||a==32||a==13||a==27||a==8||a==9?a:0:0;RET(r,2)}
// ---- messages
typedef struct{u32 m,w,l;}MS;static MS mq[256];static u32 mr,mw;static void post(u32 m,u32 w,u32 l){if(mw-mr>=256)return;if(m==0x200&&mw!=mr&&mq[(mw-1)&255].m==0x200)mw--;MS q={m,w,l};mq[mw++&255]=q;}
static u32 proc(CPU*c,u32 m,u32 w,u32 l){if(!wproc)return 0;u32 v[4]={HWN,m,w,l};return sys_call(c,wproc,4,v,0,0);}
static u32 xy(void){return(u32)(cx&0xffff)|((u32)cy<<16);}static u32 mk_(void){return(mb&1?1:0)|(mb&2?2:0)|(mb&4?16:0)|(dik[42]||dik[54]?4:0)|(dik[29]||dik[0x9D]?8:0);}
static int excl;static SDL_Gamepad*gp[4];SDL_Gamepad*sys_gp(int i){return gp[i];}void hid_gone(SDL_JoystickID);static u32 last_in;static struct{u32 id,ms,fn,own;u64 due;}tm_[16];
static void timers(void){u64 n=pl_ns()/1000000u;for(int i=0;i<16;i++)if(tm_[i].id&&n>=tm_[i].due){tm_[i].due=n+tm_[i].ms;int k=0;for(u32 q=mr;q!=mw;q++)if(mq[q&255].m==0x113&&mq[q&255].w==tm_[i].id)k=1;if(!k)post(0x113,tm_[i].id,tm_[i].fn);}}
static void setfocus(int f){if(f==focus)return;focus=f;post(0x1C,f,0);post(6,f,0);post(f?7:8,0,0);if(!f){memset(dik,0,256);memset(vks,0,256);mb=0;}SDLT*s=sdl();if(s&&W_)s->SetWindowRelativeMouseMode(W_,f!=0);}
static void pump(void){timers();SDLT*s=sdl();if(!s||!vid)return;SDL_Event e;while(s->PollEvent(&e)){if(e.type>=SDL_EVENT_KEY_DOWN&&e.type<=SDL_EVENT_MOUSE_WHEEL)last_in=(u32)(pl_ns()/1000000u);switch(e.type){
 case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:quit++;/* only a wish: the game asks first */post(0x10,0,0);break;
 case SDL_EVENT_WINDOW_FOCUS_GAINED:setfocus(1);break;case SDL_EVENT_WINDOW_FOCUS_LOST:if(!getenv("USM_BACKGROUND"))setfocus(0);break;
 case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:{int d=e.type==SDL_EVENT_KEY_DOWN,k=todik(e.key.scancode),v=tovk(e.key.scancode);if(!excl&&d&&!e.key.repeat&&k==28&&dik[56]){int full=(s->GetWindowFlags(W_)&SDL_WINDOW_FULLSCREEN)!=0;s->SetWindowFullscreen(W_,!full);break;}if(k)dik[k]=d?0x80:0;if(v){if(d&&!vks[v])vka[v]=1;vks[v]=d;int c=chr(e.key.scancode);if(c)vkc[v]=(u8)c;int alt=dik[56]!=0||v==0x12;post(d?(alt?0x104:0x100):(alt?0x105:0x101),v,1|((k&0x7f)<<16)|(k&0x80?1u<<24:0)|(d?(e.key.repeat?1u<<30:0):0xC0000000u)|(alt&&v!=0x12?1u<<29:0));}break;}
 case SDL_EVENT_MOUSE_MOTION:{static float fx,fy,ax,ay;fx+=e.motion.xrel;fy+=e.motion.yrel;int dx=(int)fx,dy=(int)fy;fx-=dx;fy-=dy;rx_+=dx;ry_+=dy;ax+=e.motion.xrel*lw/vw;ay+=e.motion.yrel*lh/vh;int px=(int)ax,py=(int)ay;ax-=px;ay-=py;cx+=px;cy+=py;if(cx<0)cx=0;if(cy<0)cy=0;if(cx>=lw)cx=lw-1;if(cy>=lh)cy=lh-1;post(0x200,mk_(),xy());break;}
 case SDL_EVENT_MOUSE_BUTTON_DOWN:case SDL_EVENT_MOUSE_BUTTON_UP:{int d=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN,b=e.button.button;int bit=b==1?1:b==3?2:b==2?4:b==4?8:16;if(d)mb|=bit;else mb&=~bit;int v=b==1?1:b==3?2:b==2?4:b==4?5:6;if(d)vka[v]=1;vks[v]=d;if(b<=3)post((b==1?0x201:b==3?0x204:0x207)+(d?0:1),mk_(),xy());break;}
 case SDL_EVENT_MOUSE_WHEEL:{int z=(int)(e.wheel.y*120);rz+=z;post(0x20A,((u32)(z&0xffff)<<16)|mk_(),xy());break;}
 case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:case SDL_EVENT_WINDOW_RESIZED:s->GetWindowSize(W_,&vw,&vh);if(vw<1)vw=1;if(vh<1)vh=1;break;
 case SDL_EVENT_GAMEPAD_ADDED:for(int i=0;i<4;i++)if(!gp[i]){gp[i]=s->OpenGamepad(e.gdevice.which);say("controller %d: %s",i,gp[i]?s->GetGamepadName(gp[i]):s->GetError());break;}break;
 case SDL_EVENT_GAMEPAD_REMOVED:for(int i=0;i<4;i++)if(gp[i]&&s->GetGamepadID(gp[i])==e.gdevice.which){hid_gone(e.gdevice.which);s->CloseGamepad(gp[i]);gp[i]=0;say("controller %d gone",i);}break;
 default:break;}}}
int sys_pad(int i,SYSPAD*p){memset(p,0,sizeof*p);SDLT*s=sdl();if(i<0||i>3||!gp[i]||!s)return 0;SDL_Gamepad*g=gp[i];p->on=1;static const u8 b[16]={SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,SDL_GAMEPAD_BUTTON_START,SDL_GAMEPAD_BUTTON_BACK,SDL_GAMEPAD_BUTTON_LEFT_STICK,SDL_GAMEPAD_BUTTON_RIGHT_STICK,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,SDL_GAMEPAD_BUTTON_GUIDE,255,SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH};for(int k=0;k<16;k++)if(b[k]!=255&&s->GetGamepadButton(g,(SDL_GamepadButton)b[k]))p->buttons|=1<<k;
 int y=s->GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFTY),y2=s->GetGamepadAxis(g,SDL_GAMEPAD_AXIS_RIGHTY);p->lx=s->GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFTX);p->ly=(i16)(-1-y);p->rx=s->GetGamepadAxis(g,SDL_GAMEPAD_AXIS_RIGHTX);p->ry=(i16)(-1-y2);p->lt=(u8)(s->GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>>7);p->rt=(u8)(s->GetGamepadAxis(g,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>>7);return 1;}
void sys_rumble(int i,u16 a,u16 b){SDLT*s=sdl();if(s&&i>=0&&i<4&&gp[i])s->RumbleGamepad(gp[i],a,b,60000);}
void sys_keyboard(u8*o){pump();memcpy(o,dik,256);if(sys_keys)sys_keys(o);}
static void msgout(u32 g,const MS*m){ST32(g,HWN);ST32(g+4,m->m);ST32(g+8,m->w);ST32(g+12,m->l);ST32(g+16,(u32)(pl_ns()/1000000u));ST32(g+20,cx);ST32(g+24,cy);}
N(PeekMessageA){pump();if(mr==mw)RET(0,5)MS m=mq[mr&255];if(A(4)&1)mr++;msgout(A(0),&m);RET(1,5)}
N(TranslateMessage){u32 g=A(0),m=LD32(g+4),v=LD32(g+8);if((m==0x100||m==0x104)&&v<256&&vkc[v]&&mw-mr<250){int ch=vkc[v];if(ch>='A'&&ch<='Z'&&!(dik[42]||dik[54]))ch+=32;mr--;MS q={m==0x100?0x102:0x106,(u32)ch,LD32(g+12)};mq[mr&255]=q;}RET(1,1)}
N(DispatchMessageA){u32 g=A(0);if(LD32(g+4)==0x113&&LD32(g+12)){u32 v[4]={LD32(g),0x113,LD32(g+8),LD32(g+16)};sys_call(c,LD32(g+12),4,v,0,0);RET(0,1)}u32 r=proc(c,LD32(g+4),LD32(g+8),LD32(g+12));RET(r,1)} N(SendMessageA){u32 r=proc(c,A(1),A(2),A(3));RET(r,4)}
N(DefWindowProcA){if(A(1)==0x10){u32 r=proc(c,2,0,0);(void)r;}RET(A(1)==0x81?1:A(1)==0x84?1:0,4)} N(PostQuitMessage){sys_ending=1;post(0x12,A(0),0);RET(0,1)}
// ---- window
static u32 reg(u32 g,int ex){if(ex)g+=4;if(ncls>=16)return 0;wclass_proc[ncls]=LD32(g+4);u32 n=LD32(g+36);snprintf(wname[ncls],64,"%s",n>65535?S_(n):"#");say("window class %s, procedure %x",wname[ncls],wclass_proc[ncls]);return 0xC000+ncls++;}
N(RegisterClassA)RET(reg(A(0),0),1) N(RegisterClassExA)RET(reg(A(0),1),1) N(UnregisterClassA)RET(1,2)
// The screen can be asked for before there is a window (size and refresh rate for the first picture). Then the video part starts now, if this
// is the thread that makes the window later; another thread asks the system itself
int sys_main_thread(void);void sys_ask_screen(int*w,int*h,int*hz);
static void screen(int*w,int*h,int*hz){SDLT*s=sdl();*w=1920;*h=1080;*hz=60;if(s&&!vid&&sys_main_thread())sys_video();const SDL_DisplayMode*m=s&&vid?s->GetDesktopDisplayMode(s->GetPrimaryDisplay()):0;
 if(m&&m->w>0&&m->h>0){float d=m->pixel_density>0?m->pixel_density:1;/* Wayland with a scaled desktop gives points */*w=(int)(m->w*d+.5f);*h=(int)(m->h*d+.5f);if(m->refresh_rate>1)*hz=(int)(m->refresh_rate+.5f);}else sys_ask_screen(w,h,hz);
 {static int once;if(!once){once=1;say("screen %d x %d, %d Hz, asked %s",*w,*h,*hz,m?"SDL":"the system");}}const char*q=getenv("USM_DESKTOP");if(q)sscanf(q,"%dx%d",w,h);}
static void desk(int*w,int*h){int z;screen(w,h,&z);}
void sys_video(void){SDLT*s=sdl();if(vid||!s)return;s->SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE,"1");s->SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"0");s->SetAppMetadata("Ultimate Spider-Man",0,"usm");if(!s->Init(SDL_INIT_VIDEO)){say("SDL video: %s",s->GetError());return;}vid=1;vthread=pl_tid();s->InitSubSystem(SDL_INIT_GAMEPAD);say("SDL video driver %s",s->GetCurrentVideoDriver());}
N(CreateWindowExA){u32 cn=A(1);const char*n=cn>65535?S_(cn):"";for(int i=0;i<ncls;i++)if(!strcmp(wname[i],n)||cn==0xC000u+i)wproc=wclass_proc[i];wthread=pl_tid();sys_video();if(vid&&vthread!=wthread)say("the video part was started by another thread than the window");lw=A(6)&0x80000000?800:A(6);lh=A(7)&0x80000000?600:A(7);wstyle=A(3);say("CreateWindow class %s title %s size %d x %d style %x",n,A(2)?S_(A(2)):"",lw,lh,A(3));SDLT*s=sdl();
 if(vid){int full=!getenv("USM_WINDOWED");int w=1280,h=720;
#ifndef _WIN32
  if(full)desk(&w,&h); /* without a window manager nobody makes the window larger */
#endif
  const char*q=getenv("USM_WINDOWED");if(q)sscanf(q,"%dx%d",&w,&h);u64 fl=SDL_WINDOW_RESIZABLE|(full?SDL_WINDOW_FULLSCREEN:0)|(getenv("USM_HIDDEN")?SDL_WINDOW_HIDDEN:0);
#ifndef _WIN32
  fl|=SDL_WINDOW_VULKAN;
#endif
  W_=s->CreateWindow(A(2)?S_(A(2)):"Ultimate Spider-Man",w,h,fl);if(!W_&&(fl&SDL_WINDOW_VULKAN)){say("window for Vulkan: %s",s->GetError());W_=s->CreateWindow("Ultimate Spider-Man",w,h,fl&~(u64)SDL_WINDOW_VULKAN);}if(!W_)say("window: %s",s->GetError());else{s->GetWindowSize(W_,&vw,&vh);s->SetWindowRelativeMouseMode(W_,1);}}
 u32 r=sys_calloc(64,16);ST32(r+4,0x400000);ST32(r+16,lh);ST32(r+20,lw);ST32(r+32,wstyle);proc(c,0x81,0,r);proc(c,1,0,r);sys_free(r);post(0x1C,1,0);post(6,1,0);post(7,0,0);RET(HWN,12)}
N(DestroyWindow){proc(c,2,0,0);SDLT*s=sdl();if(W_){s->DestroyWindow(W_);W_=0;}RET(1,1)} N(IsWindow)RET(A(0)==HWN,1) N(ShowWindow)RET(1,2) N(UpdateWindow)RET(1,1)
N(SetWindowPos){if(!(A(6)&1)&&A(4)&&A(5)){lw=A(4);lh=A(5);}RET(1,7)} N(MoveWindow){lw=A(3);lh=A(4);RET(1,6)}
// real full screen: Direct3D changes the screen and the window itself, SDL must not hold it at the size of the desktop
void sys_exclusive(int on){SDLT*s=sdl();if(!W_||!s||on==excl)return;excl=on;if(on){s->SetWindowFullscreen(W_,0);s->SetWindowBordered(W_,0);}else{s->SetWindowBordered(W_,1);s->SetWindowFullscreen(W_,1);}s->SyncWindow(W_);}
static u32 rect(u32 p){if(p){ST32(p,0);ST32(p+4,0);ST32(p+8,lw);ST32(p+12,lh);}return 1;}N(GetClientRect)RET(rect(A(1)),2) N(GetWindowRect)RET(rect(A(1)),2) N(ClientToScreen)RET(1,2) N(ScreenToClient)RET(1,2) N(ValidateRect)RET(1,2)
N(AdjustWindowRect)RET(1,3) N(AdjustWindowRectEx)RET(1,4) N(GetSystemMetrics){int w,h;desk(&w,&h);u32 k=A(0);RET(k==0||k==16||k==78?w:k==1||k==17||k==79?h:k==80?1:k==43?3:k==19?1:0,1)}
N(GetWindowLongA)RET(A(1)==(u32)-16?wstyle:A(1)==(u32)-4?wproc:A(1)==(u32)-21?wdata:0,2) N(GetWindowInfo){u32 p=A(1);memset(GP(p+4),0,56);rect(p+4);rect(p+20);ST32(p+36,wstyle);RET(1,2)}
N(GetWindowPlacement){u32 p=A(1);memset(GP(p),0,44);ST32(p,44);ST32(p+8,1);rect(p+28);RET(1,2)} N(SetWindowPlacement)RET(1,2) N(SetWindowTextA){SDLT*s=sdl();if(W_)s->SetWindowTitle(W_,S_(A(1)));RET(1,2)}
N(GetActiveWindow)RET(focus?HWN:0,0) N(GetFocus)RET(focus?HWN:0,0) N(SetFocus)RET(HWN,1) N(SetForegroundWindow)RET(1,1) N(GetDesktopWindow)RET(0x10010,0)
N(GetCursorPos){pump();ST32(A(0),cx);ST32(A(0)+4,cy);RET(1,1)} N(SetCursorPos){cx=A(0);cy=A(1);RET(1,2)} static int shown;N(ShowCursor){shown+=A(0)?1:-1;RET(shown,1)} N(ClipCursor)RET(1,1) N(SetCursor)RET(0x20,1) N(LoadCursorA)RET(0x20,2) N(LoadIconA)RET(0x21,2) N(LoadImageA)RET(0x22,6)
N(GetAsyncKeyState){pump();u32 k=A(0)&255;u32 r=0;if(focus){r=vks[k]?0x8000:0;if(k==0xA0)r=dik[42]?0x8000:0;if(k==0xA1)r=dik[54]?0x8000:0;if(k==0xA2)r=dik[29]?0x8000:0;if(k==0xA3)r=dik[0x9D]?0x8000:0;if(vka[k]){vka[k]=0;r|=1;}}RET(r?0xffff0000u|r:0,1)} N(GetKeyboardState){u8*o=GP(A(0));for(int i=0;i<256;i++)o[i]=vks[i]?0x80:0;RET(1,1)}
N(SystemParametersInfoA){if(A(2)&&A(0)!=0x61&&!A(3)){if(A(0)==0x30){int w,h;desk(&w,&h);ST32(A(2),0);ST32(A(2)+4,0);ST32(A(2)+8,w);ST32(A(2)+12,h);}else ST32(A(2),0);}RET(1,4)}
N(MessageBoxA){const char*t=A(1)?S_(A(1)):"",*n=A(2)?S_(A(2)):"";say("MESSAGE BOX: %s: %s",n,t);SDLT*s=sdl();if(s&&vid&&!getenv("USM_HIDDEN"))s->ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,n,t,W_);RET((A(3)&15)==1?2:(A(3)&15)==4?7:1,4)}
N(PtInRect){u32 r=A(0);i32 x=(i32)A(1),y=(i32)A(2);RET(r&&x>=(i32)LD32(r)&&x<(i32)LD32(r+8)&&y>=(i32)LD32(r+4)&&y<(i32)LD32(r+12),3)} N(RegisterWindowMessageA){static u32 n=0xC100;RET(n++,1)} N(GetClassNameA){snprintf(S_(A(1)),A(2),"%s",ncls?wname[ncls-1]:"");RET(1,3)}
// for the mod
void sys_desk(int*w,int*h,int*hz){screen(w,h,hz);}
N(GetForegroundWindow)RET(focus?HWN:0,0) N(AllowSetForegroundWindow)RET(1,1) N(IsIconic){SDLT*s=sdl();RET(W_&&s&&(s->GetWindowFlags(W_)&SDL_WINDOW_MINIMIZED)!=0,1)}
void i_GetCurrentProcessId(CPU*);N(GetWindowThreadProcessId){if(A(0)!=HWN)RET(0,2)if(A(1)){CPU t;memset(&t,0,sizeof t);i_GetCurrentProcessId(&t);ST32(A(1),t.r[0]);}RET(wthread?wthread:pl_tid(),2)}
N(GetKeyState){u32 k=A(0)&255;u32 r=vks[k]?0xff80u:0;if(k==0xA0)r=dik[42]?0xff80:0;if(k==0xA1)r=dik[54]?0xff80:0;if(k==0xA2)r=dik[29]?0xff80:0;if(k==0xA3)r=dik[0x9D]?0xff80:0;RET(r?0xffff0000u|r:0,1)}
N(GetLastInputInfo){pump();if(LD32(A(0))!=8)RET(0,1)ST32(A(0)+4,last_in);RET(1,1)}
N(PostMessageA){if(A(0)!=HWN&&A(0))RET(0,4)post(A(1),A(2),A(3));RET(1,4)}
N(SetWindowLongA){i32 k=(i32)A(1);u32 v=A(2),r=0;if(k==-16){r=wstyle;wstyle=v;}else if(k==-4){r=wproc;wproc=v;}else if(k==-21){r=wdata;wdata=v;}RET(r,3)}
N(SetTimer){static u32 n=100;int own=A(0)!=0,k=-1;for(int i=0;i<16;i++)if(tm_[i].id&&own&&tm_[i].own&&tm_[i].id==A(1))k=i;for(int i=0;k<0&&i<16;i++)if(!tm_[i].id)k=i;if(k<0)RET(0,4)u32 id=own&&A(1)?A(1):++n;tm_[k].id=id;tm_[k].own=own;tm_[k].ms=A(2)<10?10:A(2);tm_[k].fn=A(3);tm_[k].due=pl_ns()/1000000u+tm_[k].ms;RET(id,4)}
N(KillTimer){u32 r=0;for(int i=0;i<16;i++)if(tm_[i].id&&tm_[i].id==A(1)&&tm_[i].own==(A(0)!=0)){tm_[i].id=0;r=1;}RET(r,2)}
#ifdef _WIN32
__declspec(dllimport) int __stdcall GetKeyNameTextW(long,unsigned short*,int);
#endif
N(GetKeyNameTextW){u32 l=A(0),k=l>>16&0x7f,o=A(1);int cap=(int)A(2),n=0;u16 b[64]={0};if(l>>24&1)k|=0x80;
#ifdef _WIN32
 n=GetKeyNameTextW((long)l,b,64);
#else
 SDLT*s=sdl();for(u32 q=4;s&&vid&&q<232;q++)if(todik(q)==(int)k){const u8*t=(const u8*)s->GetKeyName(s->GetKeyFromScancode((SDL_Scancode)q,0,0));while(*t&&n<63){u32 u=*t++;if(u>=0xE0){u=(u&15)<<12|(t[0]&63u)<<6|(t[1]&63u);t+=2;}else if(u>=0xC0){u=(u&31)<<6|(t[0]&63u);t++;}b[n++]=(u16)(u>=0xe0&&u<0xff&&u!=0xf7?u-32:u);}break;}
#endif
 if(cap<=0)RET(0,3)if(n>cap-1)n=cap-1;for(int i=0;i<n;i++)ST16(o+2*i,b[i]);ST16(o+2*n,0);RET(n,3)}
N(OpenClipboard)RET(1,1) N(EmptyClipboard)RET(1,0) N(CloseClipboard)RET(1,0) N(SetClipboardData){SDLT*s=sdl();if((A(0)==1||A(0)==7)&&A(1)&&s&&vid){char q[2048];int n=0;for(const u8*t=(const u8*)S_(A(1));*t&&n<2045;t++){if(*t<128)q[n++]=(char)*t;else{q[n++]=(char)(0xC0|*t>>6);q[n++]=(char)(0x80|(*t&63));}}q[n]=0;s->SetClipboardText(q);}RET(A(1),2)}
// developers' dialogs, never opened by the game
#define Z(x,n) N(x){static int o;if(!o++)say("import " #x " is only a stub");RET(0,n)}
Z(GetTopWindow,1)Z(GetWindow,2)Z(GetParent,1)Z(GetDC,1)Z(CreateDialogParamA,5)Z(GetDlgItem,2)Z(EnableWindow,2)Z(GetDlgCtrlID,1)Z(GetNextDlgGroupItem,3)Z(IsDlgButtonChecked,2)Z(GetDlgItemInt,4)Z(GetDlgItemTextA,4)Z(SetDlgItemInt,4)Z(SetDlgItemTextA,3)Z(IsDialogMessageA,2)Z(GetMenuState,3)Z(CheckMenuItem,3)Z(EnableMenuItem,3)Z(GetMenu,1)Z(SetMenuItemInfoA,4)Z(DrawMenuBar,1)
