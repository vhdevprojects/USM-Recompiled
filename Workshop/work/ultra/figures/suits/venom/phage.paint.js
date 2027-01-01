'use strict';
// Phage (Carl Mach), Venom: Lethal Protector 4 (1993): ochre, few irregular black blots, black blades on forearms and calves. Same painting for Venom and Carnage.
const T=require('./symb_lib.js'),{hex,fb,ns,tip,sm,rag}=T;
const O=[hex('#e2861c'),hex('#8f480e'),hex('#ffc56a'),.30],B=[hex('#16141a'),hex('#0a090c'),hex('#5a5468'),.06];
const blade=q=>q.arm>=0?Math.min(.125-Math.abs(q.arm-.70)*.42,.068-.055*Math.abs(q.ang-1.75)+.02*tip(q.arm*26,6,1)):q.leg>=0?Math.min(.17-Math.abs(q.leg-1.40)*.34,(.85-Math.abs(Math.abs(q.ang)-2.75))*.06+.02*tip(q.leg*20,6,2)):-1;
const blot=q=>{if(q.head){const m=.052+.03*tip(q.hy*60,6,3)-q.ax;return Math.min(m,.185+.02*tip(q.ax*60,6,1)-q.hy)}
 const n=.55*rag(q)+fb(q.x*4.6+8,q.y*3.2+2,q.z*4.6+8)+.34*ns(q.x*19,q.y*15,q.z*19);
 const w=q.arm>=0?.50-.30*(1-sm(.20,.34,q.arm))-.16*sm(.45,.6,q.arm)*(1-sm(.80,.90,q.arm))+(q.arm>.86?.5:0):q.leg>=0?.52-.18*sm(1.1,1.3,q.leg)*(1-sm(1.6,1.8,q.leg))+(q.leg>1.8?.5:0):.50-.16*sm(.40,.55,q.y)-.24*sm(.17,.03,q.ax)*sm(.15,.4,q.y);const y=q.y,ce=q.arm<0&&q.leg<0?(.020+.016*ns(y*9,1,q.nz>0?1:5)-Math.min(q.s,q.sb)+.075*tip(y*20+(q.sx>0?1.3:0),6.283*.9,q.nz>0?3:6,2.2)*sm(.02,.2,y))-(y>.97||y<.04?.1:0):-1;/* black yoke on the upper back, runs out in a point */const yo=q.nz<.02&&q.arm<0&&q.leg<0?(y-.52-.75*q.sb-.06*tip(q.sb*30,6,4))*.6+.05*rag(q):-1;return Math.max(yo,(n-w)*.10,blade(q),ce)};
const D={claw:'#1a181d',edge:.004,base:q=>blot(q)>0?B:O,border:blot};
const EY={venom:'M3.0 3.4L4.6 9.6L8.0 14.4L13.4 18.2L21.6 20.2L19.6 17.2L24.2 16.2L20.6 13.4L24.6 10.8L19.8 9.8L21.6 6.4L16.4 6.8L15.8 3.4L12.0 5.4L9.8 2.0L7.4 4.2Z',carnage:'M3.0 5.8L5.0 13.0L9.0 18.8L14.6 23.4L21.8 27.0L20.0 22.8L24.8 21.6L20.6 17.8L24.4 14.2L19.0 13.0L20.0 8.8L14.6 9.8L13.0 5.6L9.6 8.2L6.6 4.6Z'};
module.exports=(dir,size,fig='venom')=>T.run(fig,{...D,id:'phage',eyes:T.eyes(EY[fig],{rim:.009})},dir,size);
