const fs=require('fs');for(const f of process.argv.slice(2)){let t=fs.readFileSync(f,'utf8');const nl=t.includes('\r\n')?'\r\n':'\n';
const a=['    if (is_player) {','        g_hero_figure = entry.figure;','    }'].join(nl);if(t.split(a).length!==2)throw f;
t=t.replace(a,['    if (is_player) {',
'        // The game draws the player a second time with a coarse mesh (ultimate_spiderman002). It is no other costume.',
'        static uint32_t s_known_picture = 0;',
'        if (entry.figure != FIGURE_COUNT) {',
'            s_known_picture = g_picture;',
'        } else if (g_hero_figure != FIGURE_COUNT && g_picture - s_known_picture <= 3) {',
'            next(mesh, matrix, params, shader_params);',
'            return;',
'        }',
'        g_hero_figure = entry.figure;','    }'].join(nl));fs.writeFileSync(f,t)}
