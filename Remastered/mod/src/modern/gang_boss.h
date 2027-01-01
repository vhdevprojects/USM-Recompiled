#pragma once

// Cut encounters with the bosses of the four gangs ("BOSS_ENCOUNTER" of the game, never started in the original).
// One place for each gang: Queens, Uptown, Midtown, Downtown. This part starts them now and then in the open city,
// repairs the script in memory, announces them in the HUD and pays the reward. The savegame is only touched by
// rewards::gang_boss_caught(). Settings: usm_modern.ini, section [GangBoss]. Call it after crimes_patch and
// side_jobs_patch, whose hooks it continues.
extern void gang_boss_patch();
