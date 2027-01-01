: "${USM_ROOT:?set USM_ROOT to the folder Workshop, as in C:/Projects/USM-Recompiled/Workshop}"
MSYS_NO_PATHCONV=1 docker run --rm --name ultra-characters-pose --network none --cpus=2 -v "$USM_ROOT/work/ultra/characters/pose:/p" -v "$USM_ROOT/test-game:/g:ro" openusm:alpine sh -c "cd /p; $1"
