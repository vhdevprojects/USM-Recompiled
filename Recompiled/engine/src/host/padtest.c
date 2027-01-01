// test only, PADTEST=1: a virtual gamepad of SDL, read back through the functions the mod uses; also timers, key names and screen modes
#include "sdl.h"
#include <stdio.h>
#include <stdlib.h>
void i_XInputGetState(CPU*);void i_XInputSetState(CPU*);void i_EnumDisplaySettingsA(CPU*);void i_GetKeyNameTextW(CPU*);void i_SetTimer(CPU*);void i_KillTimer(CPU*);void i_GetLastInputInfo(CPU*);
static u32 cal(CPU*c,FN f,u32 a,u32 b,u32 d,u32 e){u32 s=c->r[4],ax=c->r[0];c->r[4]=s-256;ST32(s-252,a);ST32(s-248,b);ST32(s-244,d);ST32(s-240,e);f(c);u32 r=c->r[0];c->r[4]=s;c->r[0]=ax;return r;}
static int rumbled;static bool SDLCALL rum(void*u,Uint16 a,Uint16 b){(void)u;rumbled=a*65536/65536+b;say("[pad] rumble %u %u",a,b);return true;}
void pad_step(CPU*c){static int on=-1,n;static SDL_Joystick*j;static u32 b,tid;static bool(*ax)(SDL_Joystick*,int,Sint16),(*bt)(SDL_Joystick*,int,bool);if(on<0)on=getenv("PADTEST")!=0;if(!on)return;n++;
 if(n==60){void*h=lib_near(
#ifdef _WIN32
 "SDL3.dll"
#else
 "libSDL3.so.0"
#endif
 );SDL_JoystickID(*at)(const SDL_VirtualJoystickDesc*)=(void*)pl_sym(h,"SDL_AttachVirtualJoystick");SDL_Joystick*(*op)(SDL_JoystickID)=(void*)pl_sym(h,"SDL_OpenJoystick");*(void**)&ax=pl_sym(h,"SDL_SetJoystickVirtualAxis");*(void**)&bt=pl_sym(h,"SDL_SetJoystickVirtualButton");
  SDL_VirtualJoystickDesc d;SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.naxes=6;d.nbuttons=15;d.button_mask=0x7fff;d.axis_mask=0x3f;d.name="test pad";d.Rumble=rum;SDL_JoystickID i=at(&d);j=op(i);b=sys_calloc(512,16);say("[pad] virtual pad %u, open %d",i,j!=0);
  say("[pad] before: XInputGetState -> %u",cal(c,i_XInputGetState,0,b,0,0));tid=cal(c,i_SetTimer,0,0,200,0);say("[pad] timer %u",tid);
  for(int k=0;k<40;k++){memset(GP(b),0,200);ST16(b+36,156);if(!cal(c,i_EnumDisplaySettingsA,0,k,b,0))break;if(k<3)say("[pad] mode %d: %u x %u, %u Hz, %u bit",k,LD32(b+108),LD32(b+112),LD32(b+120),LD32(b+104));}
  static const u8 sc[]={30,16,17,57,28,1,42,72};for(int k=0;k<8;k++){u32 r=cal(c,i_GetKeyNameTextW,(u32)sc[k]<<16|(k==7?1u<<24:0),b,64,0);char t[70];for(u32 q=0;q<=r;q++)t[q]=(char)LD16(b+2*q);say("[pad] key %d: %s",sc[k],t);}}
 if(!j)return;if(n==120){bt(j,SDL_GAMEPAD_BUTTON_SOUTH,true);bt(j,SDL_GAMEPAD_BUTTON_DPAD_LEFT,true);ax(j,SDL_GAMEPAD_AXIS_LEFTX,20000);ax(j,SDL_GAMEPAD_AXIS_LEFTY,-32768);ax(j,SDL_GAMEPAD_AXIS_RIGHTY,16384);ax(j,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,-32768);ax(j,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767);}
 if(n==130){u32 r=cal(c,i_XInputGetState,0,b,0,0);say("[pad] state %u: buttons %04x (1004 is right), triggers %u %u (0 255), left %d %d (20000 32767), right %d %d (0 -16385)",r,LD16(b+4),LD8(b+6),LD8(b+7),(i16)LD16(b+8),(i16)LD16(b+10),(i16)LD16(b+12),(i16)LD16(b+14));
  ST16(b+32,30000);ST16(b+34,10000);r=cal(c,i_XInputSetState,0,b+32,0,0);say("[pad] XInputSetState -> %u, timer ended %u",r,cal(c,i_KillTimer,0,tid,0,0));ST32(b,8);say("[pad] last input asked: %u",cal(c,i_GetLastInputInfo,b,0,0,0));}}
