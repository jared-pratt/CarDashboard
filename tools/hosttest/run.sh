#!/bin/bash
# Host test suite: runs the real CarCoach firmware logic on macOS against a
# simulated ELM327 + car, under AddressSanitizer/UBSan, and renders every
# screen in every style to PNG contact sheets.
#   ./tools/hosttest/run.sh          (K-line car)
#   CAN=1 ./tools/hosttest/run.sh    (CAN car)
# Needs: clang (Xcode CLT), zlib, SDL2 headers (brew install sdl2) — SDL is not linked.
set -e
cd "$(dirname "$0")"
ROOT=$(cd ../.. && pwd)
L=$ROOT/.pio/libdeps/esp32dev/LovyanGFX/src
SDLINC=$(brew --prefix 2>/dev/null)/include
[ -d "$L" ] || (cd "$ROOT" && pio pkg install)
mkdir -p build/obj out
CXX="clang++ -std=c++17 -w -O1 -I$L -I$SDLINC -I$SDLINC/SDL2"
if [ ! -f build/obj/.done ]; then
  echo "Building LovyanGFX for host (one time)..."
  for f in $L/lgfx/v1/*.cpp $L/lgfx/v1/misc/*.cpp $L/lgfx/v1/panel/Panel_Device.cpp \
           $L/lgfx/v1/panel/Panel_FrameBufferBase.cpp $L/lgfx/v1/panel/Panel_HasBuffer.cpp $L/lgfx/v1/platforms/sdl/*.cpp; do
    $CXX -Istub -c "$f" -o build/obj/$(basename "$f" .cpp).o
  done
  for f in $L/lgfx/utility/*.c; do clang -w -O1 -I$L -c "$f" -o build/obj/u_$(basename "$f" .c).o; done
  find $L/lgfx/Fonts -name "*.c" | while read f; do clang -w -O0 -I$L -I$L/lgfx/Fonts/lvgl -c "$f" -o build/obj/f_$(basename "$f" .c).o; done
  printf 'void* lv_font_get_bitmap_fmt_txt(void){return 0;}\nint lv_font_get_glyph_dsc_fmt_txt(void){return 0;}\n' > build/lvstub.c
  clang -c build/lvstub.c -o build/obj/lvstub.o
  touch build/obj/.done
fi
python3 mkhost.py "$ROOT/src/main.cpp" build/main_host.inc
# another car:  CAR=generic_manual ./tools/hosttest/run.sh  (any file in src/cars/, without .h)
# other units:  DEFS="-DUNITS_METRIC=1 -DTEMP_FAHRENHEIT=1" ./tools/hosttest/run.sh
PROFILE=${CAR:+"-DCAR_PROFILE=\"cars/$CAR.h\""}
FLAGS="-std=c++17 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -w $PROFILE $DEFS -Ibuild -Istub -I$ROOT/src -I$L -I$SDLINC"
if [ -n "$PERF" ]; then                       # timing table only: optimised, no sanitizers
  PF="-std=c++17 -O2 -w -Ibuild -Istub -I$ROOT/src -I$L -I$SDLINC"
  clang++ $PF tests.cpp build/obj/*.o -lz -o build/perf 2>&1 | grep -oE '"_SDL_[A-Za-z0-9_]+"' | sort -u | tr -d '"' | sed 's/^_//' \
    | awk '{print "void* "$1"(void){ static char d[64]; return d; }"}' > build/sdlstub.c || true
  clang -c -w build/sdlstub.c -o build/sdlstub.o
  clang++ $PF tests.cpp build/obj/*.o build/sdlstub.o -lz -o build/perf && ./build/perf --perf
  exit 0
fi
# stub out the SDL symbols LovyanGFX references (nothing here opens a window)
clang++ $FLAGS tests.cpp build/obj/*.o -lz -o build/tests 2>&1 | grep -oE '"_SDL_[A-Za-z0-9_]+"' | sort -u | tr -d '"' | sed 's/^_//' \
  | awk '{print "void* "$1"(void){ static char d[64]; return d; }"}' > build/sdlstub.c || true
clang -c -w build/sdlstub.c -o build/sdlstub.o
clang++ $FLAGS tests.cpp build/obj/*.o build/sdlstub.o -lz -o build/tests
ASAN_OPTIONS=detect_leaks=0 ./build/tests out
echo "Contact sheets: $(pwd)/out"
