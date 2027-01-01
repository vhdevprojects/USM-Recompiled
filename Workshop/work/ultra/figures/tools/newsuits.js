'use strict';
// Costumes without a folder of their own in the game of today. like: costume whose old painter is the base; mesh: costume that stands in for mesh, "Today" and damage; model: own model of the game, only used as "Today"
module.exports={doomsday:{name:'Doomsday Suit',like:'alex_ross',mesh:'alex_ross'},
// the costume every player starts with; "Today" is the game's own picture
standard:{name:'Spider-Man',like:'classic'},
// own models of the 2005 game: same body as the standard figure (measured: wrestling 0 mm, the others differ only in the head), so they are painted on the refined standard body like all others
usm_wrestling:{name:'Wrestling',like:'classic',model:'usm_wrestling'},usm_blacksuit:{name:'Black Suit',like:'black_suit',model:'usm_blacksuit'},arachno_man:{name:'Arachnoman',like:'classic',model:'arachno_man'}};
