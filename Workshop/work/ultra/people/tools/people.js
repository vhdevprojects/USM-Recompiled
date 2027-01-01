// Who is made from what. parts = near version inside the mesh file of the game; look = colours (0..255), free to combine
const SKIN={fair:[222,170,138],tan:[196,140,102],olive:[178,128,90],brown:[140,92,62],deep:[114,76,54]},HAIR={black:[34,28,30],dark:[62,40,28],brown:[104,66,38],copper:[150,74,36],blond:[206,164,92],grey:[150,150,154]};
module.exports={SKIN,HAIR,...require('./next.js'),
 man_a:{name:'man_a',pack:'CITY_GMU_MAN',mesh:'GMU_MAN',parts:[0,1,2,3,4],farParts:[5,6,7,8,9],sk:'mns',woman:false,sole:-1.08,oldSole:-1.07,head:.95,hand:.79,adduct:1,curl:1.15,shoulder:.012,headY:-.012,hair:.020,style:'side',hairline2:[[-74,222],[-64,240],[-52,252],[-30,256],[0,257],[24,253],[42,245],[56,247],[66,238],[74,222]],hairTop:.33,hairLight:.285,irisSize:1.12,irisY:.55,
  side:[.040,.066],hairline:[[0,240],[20,243],[40,247],[52,243],[62,236],[72,226]],collar:{y:.585,k:.945},pantsHem:-.965,
  face:{nose:137,cheek:[53,142],move:[[33,191,0,-3.5,1.5,9],[47,194,0,-6,2,11],[61,189,0,-3,2,9],[0,89,0,3,0,7],[13,89,0,3,0,6],[27,91,0,5,1.5,16],[37,91,0,5,.5,13]],
   lidUp:[[21,181],[27,185],[36,188.5],[48,189],[60,186],[67,180]],lidLow:[[21,181],[29,177],[39,173.5],[56,172.5],[63,175],[67,180]],brow:[[17,202,2.4],[30,204,2.9],[46,205,2.5],[58,203,1.6],[66,199,.5]],
   mouth:[[0,92.4],[9,92.2],[20,93.6],[33,95.6]],lipUp:[[0,98.6],[6,99.8],[18,98.4],[33,95.9]],lipLow:[[0,83.5],[12,84.4],[23,89],[33,95.3]]},looks:{
   a:{smile:1.2,skin:'tan',hair:'dark',iris:[96,66,40],top:[206,214,222],stripe:[92,120,160],pattern:'pin',tie:[122,34,44],tieStripe:[176,120,96],pants:[62,64,74],shoes:[92,56,34],belt:[40,30,26]},
   b:{smile:2,skin:'deep',hair:'black',iris:[70,46,30],top:[60,104,98],stripe:[200,206,190],pattern:'check',tie:[214,170,70],pants:[150,130,100],shoes:[60,44,38],belt:[52,38,30]},
   c:{smile:.4,skin:'fair',hair:'copper',iris:[74,116,96],top:[176,70,56],stripe:[236,214,190],pattern:'none',tie:[44,52,82],tieStripe:[150,160,190],pants:[52,70,104],denim:1,shoes:[120,84,52],belt:[70,46,30]}}},
 woman_a:{name:'woman_a',pack:'CITY_GMU_WOMAN',mesh:'GMU_WOMAN',parts:[0],farParts:[1],sk:'wms',woman:true,sole:-1.08,oldSole:-1.10,head:1.03,hand:.83,adduct:1,curl:1.15,shoulder:.030,neckW:1.12,hair:.006,hairTop:.26,hairLight:.205,irisSize:1.10,irisY:.55,pantsHem:-.70,
  face:{nose:46,cheek:[44,58],move:[[31,101,0,-3,2,8],[45,103,0,-5.5,2.4,11],[58,103,0,-4,2,9],[0,12,0,1,0,6],[27,14,0,5,1.5,16],[34,11,0,4.5,.5,12],[34,83,0,2.5,1,8],[52,84,0,2.5,1,8]],
   lidUp:[[18,92],[24,96.5],[33,99],[45,99.5],[57,97.5],[65,94]],lidLow:[[18,92],[24,87],[34,83],[52,84],[60,88.5],[65,94]],brow:[[15,112,1.7],[28,116,2.0],[42,118.5,1.7],[55,116.5,1.1],[66,111,.3]],
   mouth:[[0,13.4],[8,13.6],[19,14.8],[31,16.6]],lipUp:[[0,20.8],[6,22.4],[17,20.4],[31,16.9]],lipLow:[[0,3.4],[11,4.4],[21,9],[31,16.3]]},looks:{
   a:{smile:1.6,skin:'brown',hair:'black',iris:[84,54,32],lips:[158,74,70],nails:[150,52,58],top:[222,164,58],stripe:[250,240,214],pattern:'dots',pants:[52,66,96],denim:1,shoes:[70,40,40],belt:[60,40,34]},
   b:{smile:1,skin:'fair',hair:'blond',iris:[70,110,150],lips:[204,112,106],nails:[222,150,140],top:[88,134,116],stripe:[230,232,214],pattern:'stripe',pants:[96,84,74],shoes:[60,60,66],belt:[50,40,36]},
   c:{smile:.3,skin:'olive',hair:'brown',iris:[92,72,44],lips:[172,84,80],nails:[196,120,110],top:[190,84,96],stripe:[250,226,220],pattern:'none',pants:[44,44,54],shoes:[150,110,80],belt:[80,54,36]}}},
};

{const M=module.exports,d=(b,name,o)=>({...M[b],...o,name,face:{...M[b].face,...(o.face||{})}});
// slimmer man with a messenger bag, open collar; older woman with grey hair and a handbag
M.slim_m=d('man_a','slim_m',{noTie:1,hair:.007,style:'crop',hairline2:[[-74,220],[-64,246],[-50,262],[-34,258],[0,250],[34,258],[50,262],[64,246],[74,220]],wide:.93,arm:.94,leg:.95,headW:.965,jaw:.96,bag:{side:1},looks:{
   a:{smile:1.6,skin:'olive',hair:'black',iris:[78,54,36],top:[120,146,120],stripe:[226,226,204],pattern:'pin',tie:[232,228,216],pants:[88,76,66],shoes:[74,50,38],belt:[58,42,34],bag:[92,72,56]},
   b:{smile:1.2,skin:'fair',hair:'blond',iris:[86,120,150],top:[214,206,190],stripe:[120,70,70],pattern:'check',tie:[150,60,56],pants:[60,72,98],denim:1,shoes:[110,78,54],belt:[70,48,36],bag:[70,86,80]}}});
M.elder_w=d('woman_a','elder_w',{perm:.118,belly:.040,hip:.07,wide:1.05,arm:1.07,leg:1.07,headW:1.03,jaw:1.05,open:.38,bag:{side:-1,h:.17,w:.22,d:.08},looks:{
   a:{age:.8,smile:2,skin:'fair',hair:[206,204,206],iris:[96,120,132],lips:[190,110,106],nails:[190,120,116],top:[132,104,146],stripe:[236,226,232],pattern:'dots',pants:[84,82,96],shoes:[70,52,56],belt:[60,48,56],bag:[128,58,64]},
   b:{age:.75,smile:1.8,skin:'deep',hair:[160,158,160],iris:[66,46,32],lips:[140,70,66],nails:[150,70,70],top:[206,132,84],stripe:[250,232,204],pattern:'none',pants:[70,62,66],shoes:[64,46,42],belt:[56,42,40],bag:[62,88,92]}}});// casual man with a cap, young woman with a woollen hat, woman with a sun hat
M.cap_m=d('man_a','cap_m',{noTie:1,hair:.004,style:'crop',wide:1.03,headW:1.03,jaw:1.05,hat:{kind:'cap',front:.236,back:.170},looks:{
   a:{smile:1.6,skin:'olive',hair:'dark',iris:[80,56,36],top:[196,190,176],stripe:[92,110,130],pattern:'none',pants:[84,98,124],denim:1,shoes:[96,74,58],belt:[60,44,36],hat:[52,84,112],hatPeak:[44,60,84]}}});
M.beanie_f=d('studf','beanie_f',{hat:{kind:'beanie',front:.214,back:.150},headW:.98,looks:{a:{...M.studf.looks.c,hat:[168,82,70]}}});
M.sunhat_f=d('woman_b','sunhat_f',{bag:undefined,headW:1.02,jaw:.97,hat:{kind:'brim',front:.215,back:.165},looks:{a:{...M.woman_b.looks.b,hat:[222,200,150],hatBand:[120,62,58]}}});}
