# runs in the container: builds usmfilm.dll and libusmfilm.so with zig
set -e
apk add --no-cache make xz nasm >/dev/null
mkdir -p /b && cd /b && tar xf /d/zig-linux/zig-x86_64-linux-0.17.1.tar.xz && tar xf /d/ffmpeg/ffmpeg-9.1.tar.xz
export PATH=/b/zig-x86_64-linux-0.17.1:$PATH ZIG_GLOBAL_CACHE_DIR=/b/zc ZIG_LOCAL_CACHE_DIR=/b/zl
one(){ T=$1;O=$2;OUT=$3;shift 3
 printf '#!/bin/bash\na=();for x in "$@";do case "$x" in *pic-executable*) ;; *) a+=("$x");; esac;done\nexec zig cc -target %s "${a[@]}"\n' $T >/b/cc-$O;cp /b/cc-$O /b/c++-$O; printf '#!/bin/sh\nexec zig ar "$@"\n' >/b/ar;printf '#!/bin/sh\nexec zig ranlib "$@"\n' >/b/ranlib;printf '#!/bin/sh\nexit 0\n' >/b/strip;printf '#!/bin/sh\nexec nm "$@"\n'>/b/nm;chmod +x /b/cc-$O /b/c++-$O /b/ar /b/ranlib /b/strip /b/nm
 mkdir -p /b/$O && cd /b/$O && bash ../ffmpeg-9.1/configure --prefix=/b/i-$O --enable-cross-compile --target-os=$O --arch=x86_64 --cc=/b/cc-$O --cxx=/b/c++-$O --ar=/b/ar --ranlib=/b/ranlib --strip=/b/strip --nm=/b/nm --host-cc=gcc --pkg-config=false --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network --disable-avdevice --disable-avfilter --enable-swscale --enable-swresample --enable-demuxer=bink,mov --enable-parser=h264 --enable-decoder=h264,bink,binkaudio_dct,binkaudio_rdft --enable-protocol=file --enable-static --disable-shared --enable-pic --disable-debug >/b/$O.log 2>&1 || { tail -5 /b/$O.log; tail -20 ffbuild/config.log; exit 1; }
 [ $O = linux ] && sed -i "s/HAVE_SYSCTL 1/HAVE_SYSCTL 0/;s/HAVE_SYS_SYSCTL_H 1/HAVE_SYS_SYSCTL_H 0/;s/HAVE_SYSCTLBYNAME 1/HAVE_SYSCTLBYNAME 0/" config.h config_components.h
 nice make -j3 >/b/$O.make 2>&1 || { grep -i error /b/$O.make | head; exit 1; }; make install >/dev/null 2>&1
 cd /b && /b/cc-$O -shared -O2 -fvisibility=hidden -o /f/out/$OUT /f/film.c -I/b/i-$O/include -L/b/i-$O/lib -lavformat -lavcodec -lswscale -lswresample -lavutil "$@" -s; ls -la /f/out/$OUT; }
one x86_64-windows-gnu mingw32 usmfilm.dll -lbcrypt
one x86_64-linux-gnu.2.28 linux libusmfilm.so -lm -lpthread -Wl,-Bsymbolic
rm -f /f/out/*.lib /f/out/*.pdb
