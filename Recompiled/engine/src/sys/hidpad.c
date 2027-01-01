// PlayStation and Switch controllers as HID devices for the mod: its own code for them (symbols, triggers, light bar, finer vibration, Switch layout)
// works as with the real device. Behind it is the gamepad that SDL has opened, so it is the same on every system. The mod reads and writes the
// reports of the real controllers; here they are made from the state of SDL and passed on to it. While a controller is used this way XInput does not show it.
#include "sdl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum{NONE,DS4,DS5,NSW};enum{ND=4};SDL_Gamepad*sys_gp(int i);void sys_ov_done(u32 ov,u32 status,u32 n);void hid_off(void);
typedef struct{int used,gone,kind,bt,dirty,pad;SDL_JoystickID id;SDL_Gamepad*g;u32 ov,buf,len;u8 cnt,q[4][64];int qn;}DEV;
static DEV D_[ND];static PLM*L;static u64 seen_;/* the last search for devices */static SDL_JoystickID list_[4];static int nlist;
static void init(void){static volatile long st;if(__sync_bool_compare_and_swap(&st,0,1)){L=pl_mutex();st=2;}while(st!=2)pl_yield();}
static int kind(SDL_Gamepad*g){SDLT*s=sdl();if(!s||!g||s->GetGamepadVendor(g)==0x28DE)return NONE;/* controllers of Steam Input stay with XInput */
 switch(s->GetRealGamepadType(g)){case SDL_GAMEPAD_TYPE_PS4:return DS4;case SDL_GAMEPAD_TYPE_PS5:return DS5;case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:return NSW;default:return NONE;}}
static int wireless(SDL_Gamepad*g){return sdl()->GetGamepadConnectionState(g)==SDL_JOYSTICK_CONNECTION_WIRELESS;}
static const u16 VID[4]={0,0x54C,0x54C,0x57E},PID[4]={0,0x9CC,0xCE6,0x2009};
static u32 pid(SDL_Gamepad*g,int k){u32 p=sdl()->GetGamepadProduct(g);return(k==DS5&&p==0xDF2)||(k==DS4&&(p==0x5C4||p==0xBA0))?p:PID[k];}
static SDL_Gamepad*byid(SDL_JoystickID id,int*at){SDLT*s=sdl();for(int i=0;s&&i<4;i++){SDL_Gamepad*g=sys_gp(i);if(g&&s->GetGamepadID(g)==id){*at=i;return g;}}return 0;}
static int path(SDL_JoystickID id,char*o,int n){int at;SDL_Gamepad*g=byid(id,&at);int k=kind(g);if(!k)return 0;return snprintf(o,n,wireless(g)?"\\\\?\\hid#{00001124-0000-1000-8000-00805f9b34fb}_vid&0002%04x_pid&%04x#sdl%u":"\\\\?\\hid#vid_%04x&pid_%04x#sdl%u",VID[k],pid(g,k),(unsigned)id);}
// ---- the state as a report of the device
static int B(DEV*d,int b){return sdl()->GetGamepadButton(d->g,(SDL_GamepadButton)b);}static int X(DEV*d,int a){return sdl()->GetGamepadAxis(d->g,(SDL_GamepadAxis)a);}
#define P(b,v) (B(d,SDL_GAMEPAD_BUTTON_##b)?(v):0)
static int report(DEV*d,u8*o){memset(o,0,78);int L2=X(d,SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>>7,R2=X(d,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>>7,ax[4]={X(d,SDL_GAMEPAD_AXIS_LEFTX),X(d,SDL_GAMEPAD_AXIS_LEFTY),X(d,SDL_GAMEPAD_AXIS_RIGHTX),X(d,SDL_GAMEPAD_AXIS_RIGHTY)};
 if(d->kind==NSW){if(d->qn){memcpy(o,d->q[0],64);d->qn--;memmove(d->q[0],d->q[1],3*64);if(o[0]==0x81)return d->bt?49:64;/* the answer to the start with a cable has no state */}else o[0]=0x30;o[1]=d->cnt++;o[2]=0x8E;
  o[3]=(u8)(P(WEST,1)|P(NORTH,2)|P(SOUTH,4)|P(EAST,8)|P(RIGHT_SHOULDER,0x40)|(R2>63?0x80:0));o[4]=(u8)(P(BACK,1)|P(START,2)|P(RIGHT_STICK,4)|P(LEFT_STICK,8)|P(GUIDE,16)|P(MISC1,32));
  o[5]=(u8)(P(DPAD_DOWN,1)|P(DPAD_UP,2)|P(DPAD_RIGHT,4)|P(DPAD_LEFT,8)|P(LEFT_SHOULDER,0x40)|(L2>63?0x80:0));
  for(int i=0;i<2;i++){int x=2048+ax[2*i]*1400/32767,y=2048-ax[2*i+1]*1400/32767;o[6+3*i]=(u8)x;o[7+3*i]=(u8)((x>>8)|(y&15)<<4);o[8+3*i]=(u8)(y>>4);}return d->bt?49:64;}
 int u=P(DPAD_UP,1),dn=P(DPAD_DOWN,1),l=P(DPAD_LEFT,1),r=P(DPAD_RIGHT,1),hat=u?(r?1:l?7:0):dn?(r?3:l?5:4):r?2:l?6:8;
 u8 b0=(u8)(hat|P(WEST,16)|P(SOUTH,32)|P(EAST,64)|P(NORTH,128)),b1=(u8)(P(LEFT_SHOULDER,1)|P(RIGHT_SHOULDER,2)|(L2>20?4:0)|(R2>20?8:0)|P(BACK,16)|P(START,32)|P(LEFT_STICK,64)|P(RIGHT_STICK,128)),b2=(u8)(P(GUIDE,1)|P(TOUCHPAD,2));
 u8*b;if(d->kind==DS5){o[0]=d->bt?0x31:1;b=o+(d->bt?2:1);b[4]=(u8)L2;b[5]=(u8)R2;b[7]=b0;b[8]=b1;b[9]=b2;}else{o[0]=d->bt?0x11:1;b=o+(d->bt?3:1);b[4]=b0;b[5]=b1;b[6]=b2;b[7]=(u8)L2;b[8]=(u8)R2;}
 for(int i=0;i<4;i++)b[i]=(u8)((ax[i]+32768)>>8);return d->bt?78:64;}
static void tick(void*u){(void)u;for(;;){int n=0;pl_lock(L);for(int i=0;i<ND;i++){DEV*d=D_+i;if(!d->used)continue;n++;if(!d->ov)continue;u32 ov=d->ov;d->ov=0;if(d->gone){sys_ov_done(ov,0xC000009Du,0);continue;}
   u8 o[78];int k=report(d,o);if(k>(int)d->len)k=(int)d->len;memcpy(GP(d->buf),o,k);sys_ov_done(ov,0,(u32)k);}pl_unlock(L);pl_sleep(n?4:50);}}
// ---- reports from the mod
static void rumble(DEV*d,u32 strong,u32 weak){sdl()->RumbleGamepad(d->g,(u16)(strong*257),(u16)(weak*257),60000);}
static u32 level(int v){if(v<=0)return 0;float a=(v<32?powf(2,v/16.0f)/17.0f:powf(2,v/32.0f)/8.7f)/0.9f;return a>=1?255:(u32)(a*255+0.5f);}
static void reply(DEV*d,const u8*p,int n){if(d->qn<4){memset(d->q[d->qn],0,64);memcpy(d->q[d->qn++],p,n);}}
static int effect(DEV*d,const u8*r,u32 n){SDLT*s=sdl();
 if(d->kind==NSW){if(r[0]==0x80){if(r[1]==2||r[1]==3){u8 a[2]={0x81,r[1]};reply(d,a,2);}return 1;}if(n<16)return 0;
  if(r[0]==1){u8 a[42]={0x21};a[13]=0x80;a[14]=r[10];if(r[10]==0x10){memcpy(a+15,r+11,5);memset(a+20,0xFF,22);/* no calibration: SDL has already used it */}reply(d,a,42);return 1;}
  if(r[0]==0x10){rumble(d,level((r[5]-0x40)*2|r[4]>>7),level(r[3]>>1));d->dirty=1;}return 1;}
 const u8*b;u32 h=d->bt?3:1;if(r[0]!=(d->kind==DS5?(d->bt?0x31:2):(d->bt?0x11:5))||n<h+(d->kind==DS5?47u:8u))return 0;b=r+h;d->dirty=1;
 if(d->kind==DS5){if(s->SendGamepadEffect(d->g,b,47))return 1;/* the same 47 bytes. Copies of the controller, or no way to the raw device: motors and colour only */
  static int once;if(!once++)say("controller %d: no raw access (%s), vibration and colour only",d->pad,s->GetError());if(b[0]&3||b[38]&4)rumble(d,b[3],b[2]);if(b[1]&4)s->SetGamepadLED(d->g,b[44],b[45],b[46]);return 1;}
 if(b[0]&1)rumble(d,b[4],b[3]);if(b[0]&2)s->SetGamepadLED(d->g,b[5],b[6],b[7]);return 1;}
// ---- called by kern.c for these handles
int hid_open(const char*p){init();const char*q=strstr(p,"#sdl");if(!q)return -1;SDL_JoystickID id=(SDL_JoystickID)strtoul(q+4,0,10);int at=0,r=-1;static int th;pl_lock(L);SDL_Gamepad*g=byid(id,&at);int k=kind(g);
 if(k)for(int i=0;i<ND;i++)if(!D_[i].used){DEV*d=D_+i;memset(d,0,sizeof*d);d->used=1;d->kind=k;d->bt=wireless(g);d->id=id;d->g=g;d->pad=at;r=i;break;}
 if(r>=0&&!th){th=1;pl_thread(tick,0);}pl_unlock(L);if(r>=0){say("controller %d: used as %s%s",at,k==DS5?"DualSense":k==DS4?"DualShock 4":"Switch controller",D_[r].bt?", wireless":"");sys_rumble(at,0,0);}return r;}
void hid_close(int i){DEV*d=D_+i;pl_lock(L);if(d->ov)sys_ov_done(d->ov,0xC0000120u,0);d->used=0;d->ov=0;pl_unlock(L);}
int hid_read(int i,u32 buf,u32 n,u32 ov){DEV*d=D_+i;int r=0;pl_lock(L);if(d->used&&!d->gone&&!d->ov&&ov){ST32(ov,0x103);ST32(ov+4,0);d->buf=buf;d->len=n;d->ov=ov;r=1;}pl_unlock(L);return r;}
int hid_write(int i,const void*p,u32 n){DEV*d=D_+i;int r=0;pl_lock(L);if(d->used&&!d->gone&&n>1)r=effect(d,(const u8*)p,n);pl_unlock(L);return r;}
int hid_cancel(int i){DEV*d=D_+i;int r=0;pl_lock(L);if(d->ov){sys_ov_done(d->ov,0xC0000120u,0);d->ov=0;r=1;}pl_unlock(L);return r;}
// ---- called by user.c and by the XInput functions
void hid_gone(SDL_JoystickID id){init();pl_lock(L);for(int i=0;i<ND;i++)if(D_[i].used&&D_[i].id==id)D_[i].gone=1;pl_unlock(L);}
int hid_hides(int i){SDL_Gamepad*g=sys_gp(i);if(!g||!L)return 0;SDL_JoystickID id=sdl()->GetGamepadID(g);for(int k=0;k<ND;k++)if(D_[k].used&&!D_[k].gone&&D_[k].id==id)return 1;return seen_&&pl_ns()-seen_<5000000000ull&&kind(g)!=NONE;}
static volatile int offdone;static void off(void*u){(void)u;for(int i=0;i<ND;i++){DEV*d=D_+i;if(!d->used||d->gone||!d->dirty)continue;SDLT*s=sdl();if(d->kind==DS5){u8 b[47]={0x0F,0x44};b[10]=b[21]=5;b[46]=64;if(!s->SendGamepadEffect(d->g,b,47))rumble(d,0,0);}else{rumble(d,0,0);if(d->kind==DS4)s->SetGamepadLED(d->g,0,0,64);}}pl_sleep(40);/* SDL writes in a thread of its own */offdone=1;}
void hid_off(void){int n=0;for(int i=0;i<ND;i++)n+=D_[i].used&&D_[i].dirty;static int once;if(!n||once++)return;/* at the end: triggers and motors off, neutral colour. In a thread, so that an end after an error cannot hang here */pl_thread(off,0);for(int k=0;k<40&&!offdone;k++)pl_sleep(5);}
// ---- what the mod asks Windows
int sys_hid(u32 h);// device of a handle, -1 = none
N(HidD_GetHidGuid){static const u8 g[16]={0xB2,0x55,0x1E,0x4D,0x6F,0xF1,0xCF,0x11,0x88,0xCB,0,0x11,0x11,0,0,0x30};memcpy(GP(A(0)),g,16);RET(0,1)}
N(SetupDiGetClassDevsA){init();SDLT*s=sdl();pl_lock(L);nlist=0;for(int i=0;s&&i<4;i++){SDL_Gamepad*g=sys_gp(i);if(g&&kind(g))list_[nlist++]=s->GetGamepadID(g);}seen_=pl_ns();pl_unlock(L);RET(0x5D1,4)}
N(SetupDiEnumDeviceInterfaces){u32 i=A(3),d=A(4);if((int)i>=nlist)RET(0,5)memcpy(GP(d+4),GP(A(2)),16);ST32(d+20,1);ST32(d+24,i+1);RET(1,5)}
N(SetupDiGetDeviceInterfaceDetailA){u32 i=LD32(A(1)+24),o=A(2),n=A(3);char p[200];if(!i||(int)i>nlist||!path(list_[i-1],p,200))RET(0,6)u32 need=5+(u32)strlen(p);if(A(4))ST32(A(4),need);if(!o||n<need)RET(0,6)memcpy(GP(o+4),p,need-4);RET(1,6)}
N(SetupDiDestroyDeviceInfoList)RET(1,1)
N(HidD_GetAttributes){int i=sys_hid(A(0));if(i<0)RET(0,2)DEV*d=D_+i;u32 o=A(1);ST16(o+4,VID[d->kind]);ST16(o+6,pid(d->g,d->kind));ST16(o+8,0x100);RET(1,2)}
N(HidD_GetPreparsedData){if(sys_hid(A(0))<0)RET(0,2)ST32(A(1),A(0));RET(1,2)} N(HidD_FreePreparsedData)RET(1,1)
N(HidP_GetCaps){int i=sys_hid(A(0));if(i<0)RET(0xC0110001u,2)int k=D_[i].kind,bt=D_[i].bt;u32 o=A(1);memset(GP(o),0,64);ST16(o,5);ST16(o+2,1);ST16(o+4,!bt?64:k==NSW?49:78);ST16(o+6,k==NSW?(bt?49:64):bt?78:k==DS5?48:32);RET(0x110000,2)}
