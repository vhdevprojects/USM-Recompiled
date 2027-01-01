# sh faces.sh out.png suffix look : head front, three-quarter for all three
L=(); for f in peter:.645 mj:.71 eddie:.73; do n=${f%:*}; y=${f#*:}; for a in 0 35; do L+=("${n}_$2 ${n}_rest 0 $a 0 0 $y 3.2 $3 0 $n"); done; done; node pics.js $1 640 720 2 "${L[@]}"
