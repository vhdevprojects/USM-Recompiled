// Test only: MISSION=step,name starts a story mission as story_tour.cpp of the mod does ("variables"), once the city is calm; scenes are skipped after SCENES seconds (default 4)
#include "mod.h"
#include <stdlib.h>
#include <stdio.h>
#ifdef _WIN32
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif
extern u32 loaded,steps;
static float*gv(u32 o,u32 off){u32 p=LD32(o),b=p?LD32(p+4):0;return b?(float*)G(b+off):0;}
static u32 mis(void){return LD32(0x968518);}static const char*scr(u32 o){u32 m=mis(),d=m?LD32(m+o):0,t=d?LD32(d+8):0;return t?(char*)G(t):"";}
static u32 hero(void){u32 w=LD32(0x95c770);return w&&(i32)LD32(w+0x238)>0?LD32(w+0x230):0;}static const char*hname(void){u32 w=LD32(0x95c770),n=w?LD32(w+0x3e8):0;return n?(char*)G(n):"";}
void story_step(CPU*c,float dt){static int on=-1,st,step,wasscene,last=-9;static char name[80];static float calm,wait,scene,maxs,rep;if(on<0){const char*e=getenv("STORY");on=e&&sscanf(e,"%d,%79s",&step,name)==2;maxs=getenv("SCENES")?(float)atof(getenv("SCENES")):4;}if(!on||!mis())return;
 u32 pl=gcall(c,0x7411C0,0,0);int cut=pl&&(LD8(pl+0xe1)||LD8(pl+0xe2));wait+=dt;
 if(st==0){if(!loaded||steps<loaded+200)return;calm=hero()&&!cut&&!*scr(0x3c)&&!*scr(0x40)&&(i32)LD32(mis()+0xf0)==-1&&LDF32(mis()+0xf4)<.1f?calm+dt:0;if(calm>3){float*a=gv(0x965eec,0x28),*b=gv(0x965ef0,0x1e4),*d=gv(0x965ef0,0x1fc);if(!a||!b)return;say("[story] step %d, %s: story %g, enabled %g, events %g, hero %s",step,name,*a,*b,d?*d:-1,hname());*a=(float)step;*b=1;if(d)*d=0;st=1;wait=0;}return;}
 if(st==1){if(!strcasecmp(scr(0x40),name)){say("[story] mission %s runs after %.1f s",name,wait);st=2;wait=0;}else if(wait>60){say("[story] mission does not start: to load '%s', runs '%s', hero switch %d, locked %d, black %.1f",scr(0x3c),scr(0x40),(i32)LD32(mis()+0xf0),LD8(mis()+0xcc),LDF32(mis()+0xf4));st=3;}return;}
 if(st==2){if(cut!=wasscene){wasscene=cut;say("[story] scene %s",cut?"begins":"ends");}scene=cut?scene+dt:0;if(scene>maxs&&LD32(pl)&&LD8(LD32(pl)+0x24))STF32(pl+0x154,3.0f);float*s=gv(0x965ef0,0x84);int v=s?(int)*s:-1;if(v!=last){last=v;say("[story] status %d",v);}rep+=dt;if(rep>20){rep=0;say("[story] %.0f s, script '%s', hero %s, status %d",wait,scr(0x40),hname(),v);}if(strcasecmp(scr(0x40),name)){say("[story] mission script ended after %.1f s, status %d, now '%s'",wait,v,scr(0x40));st=3;}}}
