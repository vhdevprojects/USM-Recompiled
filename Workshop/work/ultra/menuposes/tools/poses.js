'use strict';
// All menu poses. Metres (Venom is bigger: hip to sole 1.9), degrees. See poser.js.
const P={};
P.crouch={title:'Crouch, hands between the feet',yaw:18,pitch:6,hip:[.03,.33,-.18],pelvis:[37,4,3],spine:[[47,2,3],[55,0,2],[59,-3,1]],neck:[38,-2,0],head:[6,4,-6],ground:['Lfoot','Rfoot','Lhand','Rhand'],
 L:{to:[-.15,.1,.32],pole:[-1,.35,-.3],palm:[0,-1,-.35],fingers:'pads',max:90,hand:[-.12,-.35,.9]},
 R:{to:[.16,.1,.33],pole:[1,.6,.1],fingers:'pads',max:90,hand:[.12,-.35,.9],palm:[0,-1,-.35]},
 LL:{to:[-.22,.16,-.02],pole:[-.95,.4,.75],toe:[-.6,-.25,.78],sole:[0,-1,-.3],toes:18},RL:{to:[.23,.12,.04],pole:[.8,.45,.95],toe:[.5,0,.85]}};
P.crouch_web={title:'Low crouch, web shot at the viewer',yaw:20,pitch:2,hip:[.05,.34,-.18],pelvis:[38,-10,-4],spine:[[49,-14,-7],[58,-18,-9],[62,-22,-10]],neck:[38,-6,0],head:[8,12,-6],ground:['Lfoot','Rfoot','Lhand'],
 L:{to:[-.14,.12,.28],pole:[-1,.6,-.3],palm:[0,-1,-.3],fingers:'pads',hand:[-.1,-.33,.9],max:90},
 R:{upper:[.8,.08,.55],fore:[.84,.42,.36],fingers:'thwip',handC:[-.75,.6,.3],palmC:[.25,.75,.5]},
 LL:{to:[-.34,.16,-.06],pole:[-1,.35,.5],toe:[-.75,-.2,.6],sole:[0,-1,-.25],toes:15},RL:{to:[.32,.12,.12],pole:[.9,.6,.7],toe:[.6,0,.8]}};
P.landing={title:'Wide low landing',yaw:14,pitch:6,hip:[.1,.4,-.14],pelvis:[42,8,-10],spine:[[52,6,-10],[60,2,-8],[64,-2,-6]],neck:[40,0,-2],head:[4,8,-7],ground:['Lfoot','Rfoot','Lhand'],
 L:{to:[-.15,.1,.31],pole:[-1,.5,-.1],fingers:'pads',max:90,hand:[-.2,-.5,.85],palm:[0,-1,-.4]},
 R:{upper:[.8,.42,-.42],fore:[.66,.7,.05],fingers:'wide',palm:[-.2,-.15,.95]},
 LL:{to:[-.8,.12,0],pole:[-.2,1,.6],toe:[-.7,0,.7]},RL:{to:[.28,.13,.06],pole:[.85,.55,.75],toe:[.6,0,.8]}};
P.thwip={title:'Lunge, web shot to the side',yaw:8,pitch:-8,hip:[.1,.64,0],pelvis:[14,16,18],spine:[[17,22,22],[20,28,26],[20,34,28]],neck:[14,30,16],head:[6,24,4],ground:['Lfoot','Rfoot'],
 R:{upper:[.9,.1,.4],fore:[.92,.24,.26],fingers:'thwip',handC:[-.9,.45,.1],palmC:[.3,.65,.7],raise:4,forward:10},
 L:{upper:[-.62,-.02,-.78],fore:[-.1,-.42,.9],fingers:'fist2',roll:20},
 LL:{to:[-.66,.12,-.2],pole:[-.6,.5,1],toe:[-.6,0,.8]},RL:{to:[.58,.12,.16],pole:[.9,.3,.6],toe:[.85,0,.5]}};
P.swing={title:'Swing, one arm on the line',yaw:34,pitch:-8,hip:[0,1,0],pelvis:[-30,-14,26],spine:[[-18,-12,24],[-6,-8,20],[4,-4,14]],neck:[14,6,2],head:[12,24,-6],web:'R',
 R:{upper:[.3,.93,-.16],fore:[.24,.95,-.2],fingers:'hold',max:35,raise:14,handC:[-.75,.6,.3],palmC:[.3,0,.75]},
 L:{upper:[-.8,-.16,-.52],fore:[-.86,.34,.12],fingers:'thwip',palmC:[.1,-.1,1]},
 LL:{thigh:[-.3,.3,.9],shin:[.02,-.86,-.5],toe:[-.05,-.85,.5],sole:[0,-.5,-.85]},RL:{thigh:[.16,-.8,.55],shin:[.14,-.8,-.58],toe:[.1,-.95,-.2],sole:[0,.2,-1]},webdir:[.28,.94,-.2]};
P.wall={title:'Crawl up a wall',yaw:0,pitch:0,hip:[0,.34,-.08],pelvis:[72,4,8],spine:[[102.2,-128,145.7],[68.3,75.6,-47.2],[53.4,74.5,-40.1]],neck:[44,32,0],head:[30,58,-14],
 R:{fingers:'pads',max:90,to:[.3,.1,.52],pole:[1,.8,-.1],hand:[.25,-.35,.9],palm:[0,-1,-.4]},
 L:{fingers:'pads',max:90,to:[-.27,.1,.34],pole:[-1,.8,-.2],hand:[-.45,-.35,.8],palm:[0,-1,-.4]},
 LL:{thigh:null,shin:null,toe:[-.791,-.3,-.533],sole:[.249,-.954,.168],to:[-.387,.17,-.385],pole:[-1.97,3.144,-.094],toes:17},RL:{thigh:null,shin:null,toe:[.825,-.36,.436],sole:[-.319,-.933,-.168],to:[.436,.17,.016],pole:[2.332,2.073,1.579],toes:21},spin:[80,26,90],prop:'wall',ground:['Lfoot','Rfoot','Lhand','Rhand'],neckC:[[.889,-.084,.449],[-.135,.891,.433]],headC:[[.7,-.12,.7],[-.05,1,.1]]};
P.upside={title:'Upside down on the line',yaw:14,pitch:4,hip:[0,1,0],world:[0,0,180],pelvis:[10,4,0],spine:[[14,3,0],[18,2,0],[20,0,0]],neck:[8,-2,2],head:[0,-8,4],web:'up',
 L:{to:[-.07,1.2,.38],pole:[-1,-.5,.2],fingers:'hold',handC:[.9,0,.3],palmC:[.3,0,-.9]},
 R:{to:[.07,1.07,.39],pole:[1,-.5,.2],fingers:'hold',handC:[-.9,0,.3],palmC:[-.3,0,-.9]},
 LL:{thigh:[-.82,.02,.57],shin:[.62,-.66,-.36],toe:[.25,-.92,.25],sole:[.92,.3,0]},RL:{thigh:[.82,.02,.57],shin:[-.62,-.66,-.36],toe:[-.25,-.92,.25],sole:[-.92,.3,0]}};
P.leap={title:'Leap at the viewer, one hand ahead',yaw:38,pitch:-10,hip:[0,1,0],pelvis:[52,-6,12],spine:[[44,-2,14],[32,4,12],[22,8,8]],neck:[10,14,4],head:[8,26,-4],
 R:{upper:[.82,.4,-.4],fore:[.75,.62,-.05],fingers:'thwip',max:25,palmC:[0,.1,1],handC:[-.7,.7,.1]},
 L:{upper:[-.62,.1,.78],fore:[-.42,.4,.8],fingers:'wide',handC:[.35,.85,.4],palmC:[0,-.15,1],max:30},
 LL:{thigh:[-.52,.36,.78],shin:[.12,-.84,-.52],toe:[.05,-.85,.5],sole:[0,-.5,-.85]},RL:{thigh:[.22,-.62,-.76],shin:[.1,-.38,-.92],toe:[.05,-.6,-.8],sole:[0,.8,-.6]}};
P.spread={title:'In the air, arms spread',yaw:-24,pitch:-10,hip:[0,1,0],pelvis:[26,14,-24],spine:[[12,10,-18],[-2,4,-10],[-10,-4,-2]],neck:[14,-10,2],head:[20,-18,8],
 R:{upper:[.9,.36,-.24],fore:[.72,.66,.2],fingers:'thwip',palmC:[.2,.3,.9]},
 L:{upper:[-.88,-.3,-.36],fore:[-.95,.02,.3],fingers:'wide',palmC:[-.2,-.1,1]},
 LL:{thigh:[-.22,-.9,-.36],shin:[-.12,-.62,-.78],toe:[-.05,-.85,-.5],sole:[0,.5,-.85]},RL:{thigh:[.66,.36,.66],shin:[-.1,-.93,-.35],toe:[.1,-.85,.5],sole:[0,-.5,-.85]}};
P.crossed={title:'Arms crossed',yaw:-12,pitch:-7,hip:[.085,1.1,-.01],pelvis:[-6,0,-10],spine:[[-7,-1,-3],[-4,1,5],[2,4,9]],neck:[16,-3,4],head:[15,-10,8],ground:['Lfoot','Rfoot'],
 L:{to:[.131,1.404,.233],pole:[-1.422,-.45,-.247],fingers:'loose',hand:[.883,.045,-.501],palm:[-.49,.168,-.913]},
 R:{to:[-.027,1.298,.227],pole:[.77,-.989,.03],fingers:'fist2',hand:[-.702,.499,-.292],palm:[-.266,.032,-1.029]},
 LL:{to:[.225,.17,.105],pole:[-.35,.1,1],toe:[.12,-.78,.62],sole:[0,-.6,-.78]},RL:{to:[.1,.12,-.03],pole:[.35,0,1],toe:[.4,0,.92]}};
P.calm={title:'Calm stand, coat pose',yaw:20,pitch:-6,hip:[.112,1.1,0],pelvis:[-2,-8,-13],spine:[[-5,-5,-3],[5,-1,7],[14,3,12]],neck:[21,6,6],head:[10,14,-8],ground:['Lfoot','Rfoot'],
 L:{upper:[-.37,-.92,-.04],fore:[-.15,-.95,.26],fingers:{f:[[11,15,8,-6],[15,19,10,-2],[20,23,12,3],[25,28,14,8]],t:[2,4,6,2]},raise:-6,forward:5,hand:[-.03,-.98,.18],palm:[.93,0,-.35]},
 R:{raise:-9,upper:[.28,-.95,-.1],fore:[.06,-.96,.27],fingers:{f:[[11,15,8,-6],[15,19,10,-2],[20,23,12,3],[25,28,14,8]],t:[2,4,6,2]},forward:4,hand:[0,-.98,.2],palm:[-.95,0,-.25]},
 LL:{to:[-.095,.12,.17],pole:[-.3,0,1],toe:[-.42,0,.9]},RL:{to:[.115,.12,-.03],pole:[.2,0,1],toe:[.2,0,.98]}};
P.perch={title:'Sitting perch, arm on the knee',yaw:-22,pitch:6,hip:[-.01,.23,-.12],pelvis:[12,-6,-8],spine:[[28,-8,-12],[40,-6,-15],[50,-4,-15]],neck:[24,-6,-6],head:[4,-12,4],ground:['Lfoot','Rfoot','Lhand'],
 R:{pole:[1.052,.937,-1.745],fingers:'loose',handC:[.1,-.8,.4],palmC:[.1,-.3,-.9],on:['RL',[-.007,.001,.165]]},
 L:{to:[-.16,.112,.26],pole:[-.5,.3,-.4],fingers:'pads',max:90,hand:[-.2,-.45,.8],palm:[0,-1,-.5]},
 LL:{to:[-.42,.12,.1],pole:[-1,.7,.2],toe:[-.72,0,.69]},RL:{to:[.2,.12,.02],pole:[.5,.9,.8],toe:[.35,0,.95]}};
P.loud={title:'Loud, one hand up',yaw:16,pitch:-10,hip:[-.1,1.02,.06],pelvis:[-10,-10,10],spine:[[-16,-6,4],[-16,0,-6],[-12,6,-16]],neck:[-2,8,-8],head:[-2,14,4],ground:['Lfoot','Rfoot'],
 R:{upper:[.5,.84,.04],fore:[.16,.96,.2],fingers:'rock',palmC:[0,0,1]},
 L:{upper:[-.74,-.6,-.3],fore:[-.42,-.1,.9],fingers:'fist2',roll:0},
 LL:{to:[-.22,.12,-.08],pole:[-.4,0,1],toe:[-.45,0,.9]},RL:{to:[.32,.12,.2],pole:[.7,.1,1],toe:[.7,0,.72]}};
P.cool={title:'Relaxed, hand on the hip',yaw:-16,pitch:-6,hip:[-.12,1.112,-.01],pelvis:[-4,12,13],spine:[[-7,7,5],[-2,0,-4],[7,-9,-11]],neck:[17,-12,-5],head:[5,-20,8],ground:['Lfoot','Rfoot'],
 R:{fingers:{f:[[11,15,8,-6],[15,19,10,-2],[20,23,12,3],[25,28,14,8]],t:[2,4,6,2]},raise:-8,forward:3,upper:[.38,-.92,-.12],fore:[.16,-.95,.25],hand:[.02,-.98,.2],palm:[-.9,0,-.35]},
 L:{fingers:'fist2',to:[-0.358,1.202,-0.033],pole:[-1.108,0.121,-0.907],palm:[0.377,-0.04,-0.782],hand:[0.46,-0.441,0.634]},
 LL:{to:[-.125,.12,-.03],pole:[-.2,0,1],toe:[-.2,0,.98]},RL:{to:[.13,.12,.17],pole:[.5,0,1],toe:[.6,0,.8]}};
P.hat={title:'Calm, hand at the hat',yaw:18,pitch:-7,hip:[.1,1.115,0],pelvis:[-1,-6,-9],spine:[[-3,-4,-3],[4,-1,4],[11,2,8]],neck:[26,6,5],head:[20,14,-2],ground:['Lfoot','Rfoot'],
 L:{upper:[-.4,-.9,-.04],fore:[-.22,-.93,.26],fingers:{f:[[11,15,8,-6],[15,19,10,-2],[20,23,12,3],[25,28,14,8]],t:[2,4,6,2]},raise:-5,hand:[-.06,-.97,.2],palm:[.85,0,-.5]},
 R:{to:[.439,1.654,.266],pole:[.966,-.66,.039],fingers:'brim',max:35,handC:[.75,.5,.1],palmC:[.35,-.6,-.6]},
 LL:{to:[-.13,.12,.14],pole:[-.38,0,1],toe:[-.5,0,.87]},RL:{to:[.125,.12,-.03],pole:[.28,0,1],toe:[.28,0,.96]}};
// ---- Venom
P.v_stalk={fig:'venom',title:'Hunched, claws open',yaw:16,pitch:-8,jaw:22,hip:[0,1.5,-.05],pelvis:[16,-4,2],spine:[[24,-3,1],[34,-2,0],[42,0,-1]],neck:[34,2,0],head:[8,8,-5],ground:['Lfoot','Rfoot'],
 L:{upper:[-.8,-.52,.25],fore:[-.4,-.78,.55],fingers:'rip',palmC:[-.8,.1,.35]},
 R:{upper:[.84,-.5,.1],fore:[.45,-.8,.35],fingers:'rip2',palmC:[.9,0,.3]},
 LL:{to:[-.66,.22,.1],pole:[-.7,0,1],toe:[-.6,0,.8]},RL:{to:[.66,.22,-.05],pole:[.8,0,1],toe:[.7,0,.75]}};
P.v_crouch={fig:'venom',title:'Low crouch, claw raised',yaw:18,pitch:5,jaw:26,hip:[.08,.78,-.42],pelvis:[42,-4,5],spine:[[50,-4,5],[57,-3,4],[62,-2,2]],neck:[38,2,0],head:[8,8,-6],ground:['Lfoot','Rfoot','Lhand'],
 L:{to:[-.26,.3,.72],pole:[-1,.5,-.2],palm:[0,-1,-.4],fingers:'prop',hand:[.05,-.4,.9],max:90},
 R:{upper:[.9,.26,-.1],fore:[.45,.75,.45],fingers:'rip',handC:[-.2,.9,.3],palmC:[.1,-.2,1]},
 LL:{to:[-.74,.22,-.1],pole:[-1,.5,.7],toe:[-.75,0,.65]},RL:{to:[.66,.22,.1],pole:[1,.6,.8],toe:[.65,0,.75]}};
P.v_roar={fig:'venom',title:'Roar, arms wide',yaw:14,pitch:-10,jaw:28,hip:[.04,1.38,0],pelvis:[6,-6,5],spine:[[4,-5,3],[6,-2,0],[10,2,-4]],neck:[6,6,-1],head:[-12,10,8],ground:['Lfoot','Rfoot'],
 L:{upper:[-.9,-.2,.2],fore:[-.7,.34,.62],fingers:'rip2',palmC:[-.1,-.1,1]},
 R:{upper:[.9,.34,.05],fore:[.55,.75,.36],fingers:'rip',palmC:[.1,-.1,1]},
 LL:{to:[-.76,.22,-.05],pole:[-.8,0,1],toe:[-.7,0,.7]},RL:{to:[.7,.22,.18],pole:[.8,0,1],toe:[.65,0,.75]}};
P.v_reach={fig:'venom',title:'Lunge, claw at the viewer',yaw:18,pitch:-6,jaw:30,hip:[-.05,1.12,-.1],pelvis:[26,-10,8],spine:[[34,-14,8],[40,-18,7],[44,-20,6]],neck:[28,-6,2],head:[8,10,-5],ground:['Lfoot','Rfoot'],
 R:{upper:[.86,-.08,.5],fore:[.42,.16,.88],fingers:'rip',max:45,handC:[-.25,.8,.5],palmC:[0,-.3,1]},
 L:{upper:[-.86,-.22,-.46],fore:[-.72,-.42,.55],fingers:'rip2',palmC:[-.2,.1,1]},
 LL:{to:[-.9,.22,-.4],pole:[-.8,.4,1],toe:[-.75,0,.65]},RL:{to:[.62,.22,.36],pole:[.8,.4,1],toe:[.6,0,.8]}};
// ---- Carnage
P.c_stalk={fig:'carnage',title:'Wide stance, claws ready',yaw:16,pitch:-8,jaw:18,hip:[.03,.9,-.03],pelvis:[16,6,4],spine:[[20,4,4],[26,2,2],[32,-2,0]],neck:[24,-2,0],head:[6,8,-8],ground:['Lfoot','Rfoot'],
 L:{upper:[-.8,-.52,0],fore:[-.7,-.52,.48],fingers:'rip',palmC:[-.2,.1,1]},
 R:{upper:[.88,-.26,.05],fore:[.66,.36,.66],fingers:'rip2',palmC:[.1,-.1,1]},
 LL:{to:[-.5,.13,.1],pole:[-.7,.2,1],toe:[-.6,0,.8]},RL:{to:[.5,.13,-.08],pole:[.8,.2,1],toe:[.7,0,.7]}};
P.c_crouch={fig:'carnage',title:'Crouch, arm over the knee',yaw:-18,pitch:3,jaw:14,hip:[-.02,.37,-.25],pelvis:[38,4,3],spine:[[48,3,6],[56,0,8],[60,-3,9]],neck:[38,-2,0],head:[4,-8,8],ground:['Lfoot','Rfoot','Rhand'],
 R:{to:[.08,.14,.35],pole:[1,.4,.2],fingers:'prop',max:90,hand:[-.1,-.45,.85],palm:[0,-1,-.4]},
 L:{to:[-.44,.6,.36],pole:[-.9,.55,-.1],fingers:'rip',handC:[.05,-.8,.45],palmC:[-.2,-.3,-.9]},
 LL:{to:[-.34,.13,.05],pole:[-1,.6,.9],toe:[-.6,0,.8]},RL:{to:[.42,.13,-.06],pole:[1,.4,.7],toe:[.7,0,.7]}};
P.c_frenzy={fig:'carnage',title:'Frenzy, claws overhead',yaw:14,pitch:-10,jaw:16,hip:[.03,.84,-.02],pelvis:[4,-6,8],spine:[[0,-4,5],[2,0,1],[8,3,-5]],neck:[2,4,-2],head:[-12,8,8],ground:['Lfoot','Rfoot'],
 L:{upper:[-.86,.36,.12],fore:[-.36,.82,.45],fingers:'rip',palmC:[-.1,-.1,1]},
 R:{upper:[.8,.58,.1],fore:[.3,.9,.34],fingers:'rip2',palmC:[.1,-.1,1]},
 LL:{to:[-.52,.13,-.06],pole:[-.9,.2,1],toe:[-.7,0,.7]},RL:{to:[.44,.13,.16],pole:[.8,.3,1],toe:[.6,0,.8]}};
P.c_leap={fig:'carnage',title:'Leap, slashing',yaw:16,pitch:-8,jaw:28,hip:[0,1,0],pelvis:[36,-10,14],spine:[[40,-14,13],[42,-18,11],[42,-22,9]],neck:[24,-6,2],head:[6,12,-6],
 R:{upper:[.86,-.1,.48],fore:[.5,.55,.6],fingers:'rip',handC:[-.3,.85,.3],palmC:[.1,-.2,1],max:35},
 L:{upper:[-.8,.48,-.3],fore:[-.4,.86,.26],fingers:'rip2',palmC:[-.1,-.1,1]},
 LL:{thigh:[-.62,-.14,.76],shin:[-.08,-.86,-.5],toe:[-.2,-.75,.6],sole:[0,-.6,-.78]},RL:{thigh:[.34,-.72,-.58],shin:[.3,.05,-.95],toe:[.2,-.1,-.98],sole:[0,.98,-.2]}};
module.exports=P;
