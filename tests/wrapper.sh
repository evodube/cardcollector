#!/bin/sh
# Paints a pack's texture as the plugin does (needs g++, Pillow and Dear ImGui 1.90's source):
#   tests/wrapper.sh <imgui folder> <out.png> <RRGGBB> <name> [its own front picture]
set -e
I=$(cd "$1" && pwd); R=$(cd "$(dirname "$0")/.." && pwd); T=${TMPDIR:-/tmp}/cc_wrapper; mkdir -p "$T"
[ "$T/t" -nt "$R/src/Wrapper.cpp" ] && [ "$T/t" -nt "$R/src/Wrapper.h" ] && [ "$T/t" -nt "$R/tests/wrapper_test.cpp" ] || g++ -std=c++23 -O2 -Wall -Wextra -Wno-unused-function -I"$I" -o "$T/t" "$R/tests/wrapper_test.cpp" "$R/src/Wrapper.cpp" "$I"/imgui.cpp "$I"/imgui_draw.cpp "$I"/imgui_tables.cpp "$I"/imgui_widgets.cpp
python3 - "$R" "$T" "$5" <<'P'
import struct, sys
from PIL import Image
r, t, own = sys.argv[1:]
for a, f in [(a, f"{r}/dist/Data/F4SE/Plugins/CardCollector/Art/{a}.png") for a in ("Foil", "FoilBack", "Emblem", "Wear")] + ([("own", own)] if own else []):
    i = Image.open(f).convert("RGBA")
    open(f"{t}/{a}.raw", "wb").write(struct.pack("<ii", *i.size) + i.tobytes())
P
"$T/t" "$T" "$R/assets/fonts/BarlowCondensed-SemiBold.ttf" "$T/out.dds" "$3" "$4" ${5:+"$T/own.raw"}
python3 -c "import sys; from PIL import Image; Image.open(sys.argv[1]).convert('RGB').save(sys.argv[2])" "$T/out.dds" "$2"
