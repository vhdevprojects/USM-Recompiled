// node poses.js : the poses that the pictures of costumes and figures are drawn in, worked out from your game. Needs Docker and the image openusm:alpine (Recompiled/base/ci/docker). Once, some minutes.
// work/people/pose/pose.c runs the pose code of your own USM.exe as a library; the game does not start. Result: *.out = bone matrices.
'use strict';
const fs = require('fs'), P = require('path'), cp = require('child_process'), W = P.join(__dirname, 'work'), D = W + '/suits/pose/d/', F = W + '/ultra/figures/pose/d/';
const node = (dir, ...a) => cp.execFileSync(process.execPath, a, { cwd: P.join(W, dir), stdio: ['ignore', 'ignore', 'inherit'] });
fs.mkdirSync(D, { recursive: true }); fs.mkdirSync(F, { recursive: true }); node('suits/pose', 'prep.js'); node('ultra/figures/pose', 'prep.js', 'CITY_GMU_MAN'); node('ultra/people/pose', 'prep.js', 'CITY_ARENA');
const jobs = [], job = (dir, skel, anim, out, n) => { if (fs.existsSync(P.join(W, dir, skel + '.skel')) && fs.existsSync(P.join(W, dir, anim + '.anim'))) jobs.push([dir, skel, anim, out, n]); else console.log('left out, not in this game:', anim, 'on', skel); };
const S = 'ULTIMATE_SPIDERMAN', V = 'VENOM', C = 'CARNAGE', d = 'suits/pose/d', f = 'ultra/figures/pose/d';
for (const a of 'usmCrch2Crl usmCrchIdl usmDiveFall2Roll usmIdl2SwingLch usmIdlZipLine usmIntTrn2Idl usmJmp2Lnd usmSwingEnterFtLt usmSwingExitFlip1 usmSwingExitNorm1 usmSwingNorm0 usmSwingNorm10 usmSwingNorm2 usmSwingNorm4 usmSwingNorm6 usmSwingNorm8 usmTrickJmpU1 usmWallJmpL usmWebGrb usmWebPch usmWebPull usmWebSubdueLoop2'.split(' ')) job(d, S, a, a, 17);
for (const a of 'usmBigFallHF usmCrlTight usmIdl usmIdlFidget01 usmIdlFidget02 usmJmp2RhinoCombat usmJmpTwoLndSoft usmLnd2Run usmPch_1'.split(' ')) job(d, S, a, a, 9);
for (const a of 'VenAirRake VenBigJmpLch VenBigJmpLnd VenClaw_1 VenClaw_2 VenClaw_3 VenCombatJmp VenFacePound VenGrab_In VenRunClaw_1 VenShock VenTentaChg2 VenTenta_5'.split(' ')) job(d, V, a, a, 17);
for (const a of 'VenComeHere VenCrchIdl VenIdl VenIdlFidget01 VenIdlFidget02 VenTentaChg'.split(' ')) job(d, V, a, a, 9);
for (const a of 'CNG_Attack2Lt_1 CNG_Attack2Rt_2 CNG_Burst CNG_DoubleSlash1 CNG_DoubleSlash2 CNG_JmpAttkLeap CNG_JmpLnd CNG_JmpPreLch CNG_Run CNG_SlashLt6M CNG_TentaSlam CNG_TentWhipHold CNG_Walk'.split(' ')) job(d, C, a, a, 17);
for (const a of 'CNG_Angry1 CNG_Angry2 CNG_Angry3 CNG_Heal CNG_Idl CNG_Idl2Angry2'.split(' ')) job(d, C, a, a, 9);
for (const k of ['ARACHNO_MAN', 'USM_BLACKSUIT', 'USM_WRESTLING', 'PETER_HOODED', 'PETER_PARKER', S]) { for (const a of ['usmCrchIdl', 'usmJmp2Lnd', 'usmSwingExitNorm1']) job(d, k, a, k + '_' + a, 17); if (k !== S) job(d, k, 'usmIdl', 'idl_' + k, 9); }
for (const k of ['VENOM_SPIDER', V]) for (const a of ['VenBigJmpLnd', 'VenClaw_1', 'VenShock']) job(d, k, a, k + '_' + a, 17);
job(d, 'VENOM_SPIDER', 'VenIdl', 'idl_VENOM_SPIDER', 9); job(d, 'VENOM_SPIDER', 'VenIdlFidget01', 'fid_VENOM_SPIDER', 9); for (const a of ['CNG_Attack2Lt_1', 'CNG_JmpAttkLeap', 'CNG_JmpLnd']) job(d, C, a, 'CARNAGE_' + a, 17);
for (const a of ['Idl', 'walk', 'Cheer1', 'Wave1', 'cower1']) job(f, 'GMU_MNS', 'GMU_MNS_' + a, 'gman_' + a, 24);
const e = 'ultra/people/pose/d'; for (const k of ['ped_male', 'ped_fem']) for (const a of ['Walk', 'WalkF1', 'WalkF2', 'WalkM2', 'Idl']) job(e, k, 'PEDTL_' + a, k + '_PEDTL_' + a, 48);
const sh = ['set -e', 'cd /w/people/pose', 'gcc -m32 -O1 -fno-builtin -fno-math-errno -ffreestanding -fno-pie -fno-stack-protector -mno-sse -mfpmath=387 -nostdlib -static -no-pie -Wl,-Ttext=0x20000000 -w pose.c -o pose', 'set +e',
  ...jobs.map(([p, s, a, o, n]) => `./pose /g/USM.exe /w/${p}/${s}.skel /w/${p}/${a}.anim - /w/${p}/${o}.out ${n} || echo "FAULT ${o}"`)].join('\n'); fs.writeFileSync(W + '/people/pose/all_poses.sh', sh + '\n');
const r = cp.spawnSync('docker', ['run', '--rm', '--network', 'none', '--cpus=2', '-v', W + ':/w', '-v', P.join(__dirname, 'test-game', 'USM.exe') + ':/g/USM.exe:ro', 'openusm:alpine', 'sh', '/w/people/pose/all_poses.sh'], { stdio: 'inherit' });
if (r.error || r.status) { console.error('STOPPED: Docker did not run through.', r.error ? r.error.message : ''); process.exit(1); } console.log(jobs.length + ' poses');
