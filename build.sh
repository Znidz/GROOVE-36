#!/bin/bash
# Builds the R36S (64-bit ARM) program. Needs: pip install ziglang, and the SDL2 headers (libsdl2-dev).
# SDL2 itself is not bundled: the handheld has its own. We link against an empty stand-in with the same names.
set -e; cd "$(dirname "$0")"; T=$(mktemp -d); CC="python3 -m ziglang cc -target aarch64-linux-gnu.2.27 -mcpu=cortex_a35"
grep -ohE '\bSDL_[A-Z][A-Za-z]+\(' src/main.c | tr -d '(' | sort -u | grep -vE '^SDL_(BUTTON|HAT)' | sed 's/.*/void &(void){}/;s/SDL_LoadWAV(void)/SDL_LoadWAV_RW(void)/' > $T/s.c
echo 'void SDL_SaveBMP_RW(void){} void SDL_RWFromFile(void){}' >> $T/s.c
mkdir $T/SDL2; grep -v INTRIN $(find /usr/include -name _real_SDL_config.h | head -1) > $T/SDL2/_real_SDL_config.h   # drop the PC-only parts
$CC -shared -Wl,-soname,libSDL2-2.0.so.0 -o $T/libSDL2.so $T/s.c
$CC -O3 -ffast-math -fno-sanitize=all -s -I$T -I$(sdl2-config --prefix)/include/SDL2 -DSDL_DISABLE_IMMINTRIN_H -o groove36 src/*.c src/x0x/*.c -L$T -lSDL2 -lm
rm -rf $T; file groove36
