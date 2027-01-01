: "${USM_ROOT:?set USM_ROOT to the folder Workshop, as in C:/Projects/USM-Recompiled/Workshop}"
#!/bin/bash
# take.sh name ... : copies exports of the costumes (figures\data, *_new_l2 with every .raw) to data\exp and converts them
cd $USM_ROOT/work/ultra; for n in "$@"; do cp figures/data/${n}_new_l2.ufig characters/data/exp/ || exit 1; grep -oE "[^ ]+\.raw" figures/data/${n}_new_l2.mat | sort -u | while read f; do cp "$f" characters/data/exp/ || echo missing $f; done; sed -E 's#[^ ]*/data/([^ /]+\.raw)#$USM_ROOT/work/ultra/characters/data/exp/\1#g' figures/data/${n}_new_l2.mat > characters/data/exp/${n}_new_l2.mat; done
cd characters/tools; for n in "$@"; do start //low //b //wait "" node fig.js suit $n "$USM_ROOT/work/ultra/characters/data/exp/${n}_new_l2"; cat ../game/looks/$n.look; done
rm -f $USM_ROOT/work/ultra/characters/data/exp/*.raw
