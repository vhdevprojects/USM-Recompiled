// The further persons. palette = colours of the clothes in the pictures of the game, looks.x.cloth = what they become (same order).
// Face numbers in millimetres from the head joint, read with facegrid.js. open = calm opening of the eye (part of its width)
const P=(name,pack,mesh,parts,farParts,sk,woman,o)=>({name,pack:'CITY_GMU_'+pack,mesh,parts,farParts,sk,woman,sole:-1.08,adduct:1,curl:1.15,irisSize:1.1,irisY:.55,open:woman?.41:.35,hairTop:.33,hairLight:.27,side:[.040,.066],neckline:-.2,...o});
const M=module.exports={
 business:P('business','BUSINESSMAN','GMU_BUSINESSMAN',[0,2,3,4,5],[6,8,9,10,11],'mns',false,{oldSole:-1.076,hand:.80,head:.95,headY:-.012,skinCol:[163,130,101],hairCol:[66,67,74],hairline:[[0,262],[20,260],[45,252],[60,238],[72,222]],
  push:[[4,.010]],palette:[[57,52,66],[33,99,157],[56,74,75],[43,42,46],[23,55,88]],alias:{3:[0,.92],4:[1,.86]},only:(i,p)=>i===2?Math.abs(p[0])<.075&&p[2]>.03:(i===1||i===4)?Math.abs(p[0])>.6||Math.abs(p[0])<.10&&p[1]>.05||p[1]>.56:1,
  face:{nose:126,cheek:[50,138],brow:[[18,194,2.2],[32,197,2.7],[48,198.5,2.3],[60,196,1.4],[68,192,.5]],mouth:[[0,93.4],[9,93.6],[20,94.4],[33,93.6]],lipUp:[[0,101.6],[6,103],[18,100.4],[33,94]],lipLow:[[0,84],[13,84.6],[24,88.4],[33,93.4]]},looks:{
   a:{smile:1.4,skin:'fair',hair:'grey',iris:[84,104,122],cloth:[[74,78,96],[214,222,232],[128,40,48]],shoes:[52,40,38]},
   b:{smile:1.8,skin:'brown',hair:'black',iris:[72,48,32],cloth:[[112,100,88],[236,228,212],[52,86,110]],shoes:[78,50,36]},
   c:{smile:.8,skin:'tan',hair:'dark',iris:[86,64,42],cloth:[[56,72,108],[170,196,220],[196,150,64]],shoes:[46,38,40]}}}),
 jogger:P('jogger','JOGGER_FEM','GMU_JOGGER_FEM',[0],[1],'wms',true,{oldSole:-1.108,hand:.83,head:1.03,neckW:1.1,skinCol:[99,65,41],hairCol:[16,6,2],hairTop:.23,hairLight:.20,hairline:[[0,203],[25,203],[50,200],[62,192],[74,176]],
  palette:[[115,40,49],[166,165,172],[49,48,49]],
  face:{nose:43,cheek:[46,60],brow:[[23,122,1.7],[36,126,2.0],[50,128,1.7],[62,126,1.1],[71,121,.3]],mouth:[[0,11.6],[8,11.8],[19,12.6],[34,12.4]],lipUp:[[0,19.6],[7,21.6],[18,18],[34,12.7]],lipLow:[[0,0],[12,.8],[22,5.4],[34,12.2]]},looks:{
   a:{smile:1.6,skin:'deep',hair:'black',iris:[78,50,32],lips:[128,62,58],cloth:[[62,132,140],[236,238,236],[44,56,66]]},
   b:{smile:1.4,skin:'fair',hair:'copper',iris:[86,124,96],lips:[196,106,98],cloth:[[214,106,84],[244,236,224],[84,48,52]]},
   c:{smile:.9,skin:'tan',hair:'dark',iris:[92,66,42],lips:[172,88,78],cloth:[[96,92,136],[226,214,120],[48,46,66]]}}}),
 studm:P('studm','STUDENT_MALE','GMU_STUDENT_MALE',[0],[2],'mns',false,{oldSole:-1.021,hand:.86,head:.98,skinCol:[99,73,41],hairCol:[187,154,88],hairline:[[0,223],[25,226],[48,226],[60,216],[72,200]],hairTop:.29,hairLight:.255,
  palette:[[41,79,90],[74,24,24],[121,120,121]],plain:p=>p[2]>.04&&Math.abs(p[0])<.06&&p[1]>.06&&p[1]<.50,plainTo:2,only:(i,p)=>p[1]>-.045&&p[1]<.10&&Math.abs(p[0])>.09&&p[2]>0?i===1:i===0?p[1]<.06:i===2?!(p[1]>-.06&&p[1]<.25&&Math.abs(p[0])>.075&&p[2]>0):1,
  face:{nose:84,cheek:[48,94],brow:[[17,161,2.2],[30,164.5,2.7],[45,166,2.2],[57,163,1.3],[65,158,.4]],mouth:[[0,52.6],[9,52.8],[20,53.6],[35,52.6]],lipUp:[[0,62],[7,63.6],[20,60],[35,53]],lipLow:[[0,38],[13,38.8],[25,44],[35,52.2]]},looks:{
   a:{smile:1.6,skin:'deep',hair:'black',iris:[66,44,30],cloth:[[78,104,142],[196,96,52],[232,228,218]]},
   b:{smile:1.2,skin:'olive',hair:'dark',iris:[86,62,40],cloth:[[92,86,80],[58,110,96],[238,234,224]]},
   c:{smile:.6,skin:'fair',hair:'blond',iris:[84,122,150],cloth:[[56,66,96],[104,62,92],[206,212,216]]}}}),
 studf:P('studf','STUDENT_FEMALE','GMU_STUDENT_FEMALE',[0],[1],'mns',true,{oldSole:-1.020,hand:.86,head:.98,skinCol:[165,116,91],hairTop:.27,hairLight:.235,
  palette:[[75,98,113],[89,24,33],[53,51,44],[190,186,180],[190,150,40]],only:(i,p)=>i===0?p[1]>.05&&!(p[2]>.04&&Math.abs(p[0])<.062):i===1?p[1]<.14:i===2?p[1]>.1&&Math.abs(p[0])<.14:i===3?p[1]<-.9:Math.abs(p[0])>.1&&p[1]>.1&&0||p[1]<-.9,
  face:{nose:94,cheek:[47,108],brow:[[21,166,1.7],[34,171,2.0],[48,174.5,1.7],[60,173.5,1.1],[70,169,.3]],mouth:[[0,61],[8,61.4],[19,62],[34,61.4]],lipUp:[[0,68],[8,70],[19,67],[34,61.7]],lipLow:[[0,49],[12,50],[22,54.6],[34,61.2]]},looks:{
   a:{smile:1.5,skin:'tan',hair:'dark',iris:[94,68,42],lips:[178,88,84],nails:[180,84,90],cloth:[[92,126,160],[70,60,74],[222,178,92],[236,232,222],[224,190,110]]},
   b:{smile:1.3,skin:'deep',hair:'black',iris:[70,46,30],lips:[134,62,64],nails:[214,170,90],cloth:[[204,150,72],[60,82,120],[236,226,210],[240,236,226],[150,60,56]]},
   c:{smile:.8,skin:'fair',hair:'copper',iris:[82,120,92],lips:[200,108,102],nails:[90,120,120],cloth:[[110,128,96],[72,72,88],[196,92,96],[236,232,222],[220,150,120]]}}}),
 vendor:P('vendor','STREET_VENDER','GMU_STREET_VENDOR',[0],[1],'mns',false,{oldSole:-1.021,hand:.86,head:.98,skinCol:[140,106,82],hairCol:[7,6,6],hairline:[[0,247],[40,243],[60,238],[74,228]],beard:[[-36,8,22]],
  shoeInk:1,palette:[[122,117,115],[2,45,82],[100,69,40],[150,20,20],[170,160,110]],
  face:{nose:69,cheek:[52,86],brow:[[20,158,2.3],[34,162,2.8],[50,164.5,2.4],[62,163,1.5],[71,158,.5]],mouth:[[0,37],[10,37.2],[22,37.8],[38,37]],lipUp:[[0,43.4],[8,44.4],[21,42.6],[38,37.3]],lipLow:[[0,28.4],[14,28.8],[27,32],[38,36.7]]},looks:{
   a:{smile:2,skin:'olive',hair:'black',iris:[80,56,36],cloth:[[226,220,208],[54,92,84],[118,90,66],[196,60,52],[226,206,150]],shoes:[70,48,36]},
   b:{smile:1.6,skin:'fair',hair:'grey',iris:[92,112,124],cloth:[[176,198,214],[134,52,50],[82,80,92],[220,180,80],[236,230,214]],shoes:[54,46,46]},
   c:{smile:1.2,skin:'deep',hair:'black',iris:[66,44,30],cloth:[[232,198,120],[60,66,86],[96,100,84],[190,60,60],[236,230,214]],shoes:[60,46,40]}}}),
 worker:P('worker','UTILITY_WORKER_MALE','GMU_UTILITYWORKER_MALE',[0],[1],'mns',false,{oldSole:-1.079,hand:.80,head:.95,headY:-.012,skinCol:[132,97,74],hairCol:[11,6,0],hairline:[[0,215],[74,215]],
  palette:[[207,113,28],[179,139,55],[140,45,5],[60,40,24],[96,104,120]],
  face:{nose:114,cheek:[50,130],brow:[[18,197,2.3],[31,199.5,2.7],[46,200,2.3],[58,198,1.4],[66,194,.5]],mouth:[[0,83.4],[9,83.6],[19,84.4],[32,83.8]],lipUp:[[0,89.4],[7,90.4],[19,88.6],[32,84.2]],lipLow:[[0,72],[13,72.8],[23,77],[32,83.5]]},looks:{
   a:{smile:1.4,skin:'brown',hair:'black',iris:[72,48,32],cloth:[[222,120,48],[238,196,72],[122,76,44],[86,62,44],[150,158,172]]},
   b:{smile:1.6,skin:'fair',hair:'brown',iris:[92,122,140],cloth:[[70,98,136],[232,230,222],[126,88,52],[88,66,50],[160,166,176]]},
   c:{smile:.8,skin:'olive',hair:'dark',iris:[86,60,38],cloth:[[112,124,92],[206,82,56],[108,76,50],[70,60,52],[150,158,172]]}}}),
 owner:P('owner','STOREOWNER','GMU_STOREOWNER',[0,1,2,3],[4,5,6,7],'mns',false,{hairFlat:[.250,.45],oldSole:-1.024,hand:.86,head:.98,skinCol:[171,131,99],hairCol:[4,4,4],hairline:[[0,221],[20,226],[45,232],[60,240],[70,244]],beard:[[44,69,36],[16,32,12]],hairTop:.33,hairLight:.27,
  push:[[3,.012]],shoeInk:1,palette:[[156,134,66],[99,81,57],[198,101,0],[38,38,37],[150,20,20]],
  face:{nose:80,cheek:[50,94],brow:[[24,157,2.0],[38,162,2.4],[53,164.5,2.0],[64,162.5,1.3],[73,157.5,.4]],mouth:[[0,41.6],[8,41.4],[18,41.8],[28,42]],lipUp:[[0,48.4],[6,49.4],[16,48],[28,42.4]],lipLow:[[0,34],[10,34.6],[19,37.6],[28,41.8]]},looks:{
   a:{smile:1.6,skin:'tan',hair:'dark',iris:[84,60,38],cloth:[[200,196,150],[104,92,80],[70,104,100],[56,46,44],[190,60,60]],shoes:[58,42,36]},
   b:{smile:1.4,skin:'fair',hair:'copper',iris:[80,112,128],cloth:[[152,178,196],[72,76,92],[170,66,54],[50,44,46],[190,60,60]],shoes:[46,40,42]},
   c:{smile:1,skin:'brown',hair:'grey',iris:[70,48,32],cloth:[[206,160,140],[84,96,84],[62,66,104],[60,46,40],[220,190,90]],shoes:[70,46,34]}}})};
// a woman in shirt and waistcoat, from the medic without her equipment
M.woman_b=P('woman_b','MEDIC_FEM','GMU_MEDIC_FEM',[0],[1],'wms',true,{oldSole:-1.105,hand:.83,head:1.03,neckW:1.1,dropDark:1,skinCol:[165,117,90],hairTop:.25,hairLight:.215,shoeInk:1,
  palette:[[74,97,116],[1,209,255],[242,146,14],[46,45,46],[225,215,195]],recol:(i,p)=>i===0&&p[1]<.008+.068*Math.min(1,Math.abs(p[0])/.15)?5:i===1&&p[1]<.02?5:i===3&&p[1]>-.9?2:i,bag:{side:-1},
  face:{nose:60,cheek:[46,75],brow:[[20,134,1.7],[34,138,2.0],[47,140,1.7],[59,138.5,1.1],[69,133,.3]],mouth:[[0,25],[8,25.2],[19,25.8],[33,25.6]],lipUp:[[0,33],[7,35.4],[18,32],[33,25.9]],lipLow:[[0,13.6],[12,14.2],[22,18.6],[33,25.4]]},looks:{
   a:{smile:1.5,skin:'olive',hair:'black',iris:[84,60,38],lips:[176,88,82],cloth:[[236,226,208],[150,64,62],[150,64,62],[70,50,48],[206,150,110],[58,70,96]],shoes:[84,54,40],bag:[122,82,54]},
   b:{smile:1.2,skin:'fair',hair:'copper',iris:[84,118,96],lips:[198,106,100],cloth:[[150,180,196],[84,104,92],[84,104,92],[50,56,54],[190,186,160],[110,92,78]],shoes:[70,46,38],bag:[88,96,108]},
   c:{smile:1.6,skin:'deep',hair:'black',iris:[70,46,30],lips:[136,64,62],cloth:[[232,190,96],[96,70,110],[96,70,110],[54,42,62],[226,206,170],[60,58,70]],shoes:[52,42,46],bag:[176,110,62]}}});
const derive=(base,name,o)=>{const b=M[base]||o.from;const r={...b,...o,name,face:{...b.face,...(o.face||{})}};delete r.from;return r};
// older man with glasses, broader
M.elder_m=derive('business','elder_m',{parts:[0,1,2,3,4,5],farParts:[6,7,8,9,10,11],glasses:.010,belly:.065,bald:[222,-.02],mous:[95,119,31],hip:.03,wide:1.03,headW:1.04,jaw:1.10,face:{move:[[0,128,0,-3,5,18],[20,112,2,0,3,12],[56,88,3,-3,3,20],[0,70,0,-3,3,22]],brow:[[17,191,3.2],[31,195,3.9],[47,196,3.3],[60,192,2.2],[69,186,.7]]},looks:{
   a:{age:.9,smile:2,skin:'fair',hair:[214,212,210],iris:[94,116,130],cloth:[[138,112,84],[232,226,210],[84,104,84]],shoes:[86,56,40],frame:[70,50,40]},
   b:{age:.8,smile:1.8,skin:'deep',hair:[186,184,184],iris:[66,46,32],cloth:[[84,96,108],[240,214,170],[140,58,52]],shoes:[56,42,38],frame:[40,34,38]}}});
// heavy man without tie
M.heavy_m=derive('owner','heavy_m',{parts:[0,1,2],farParts:[4,5,6],push:[],belly:.15,chest:.09,hip:.07,wide:1.13,arm:1.22,leg:1.17,headW:1.09,jaw:1.22,neckW:1.24,hairFlat:[.240,.45],hair:0,hairline:[[0,252],[24,250],[44,242],[60,238],[70,236]],beard:[],slope:{drop:.018,arm:.94},full:[[0,63],[24,62],[34,50],[46,62],[58,78],[68,112],[80,140]],face:{move:[[0,84,0,0,4,16],[22,80,3,0,2,13],[56,70,5,-1,6,26],[0,14,0,-4,5,24]],brow:[[22,160,2.8],[37,162,3.4],[53,163,2.9],[65,161,1.9],[74,157,.6]]},looks:{
   a:{smile:2,skin:'tan',hair:'brown',iris:[88,64,42],cloth:[[96,128,150],[92,82,72],[96,128,150],[52,44,42],[220,190,90]],shoes:[70,48,38]},
   b:{smile:1.6,skin:'olive',hair:'black',iris:[70,48,32],cloth:[[188,92,66],[70,78,96],[188,92,66],[46,40,42],[236,226,200]],shoes:[52,42,40]}}});
