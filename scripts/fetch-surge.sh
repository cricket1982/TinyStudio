#!/usr/bin/env bash
# Fetches the Surge XT source (GPL-3) into ./surge and packs its factory sounds into the app's assets.
# The GitHub build runs this automatically. To build Surge XT into the app from Android Studio,
# run it once first (Git Bash on Windows works): bash scripts/fetch-surge.sh
set -euo pipefail
SURGE_COMMIT=5bc43b6a4abaa4d132c71df3b7ea89b80777a14b   # Surge XT main, 29 Nov 2026
cd "$(dirname "$0")/.."
ROOT=$(pwd)

if [ ! -f surge/src/common/SurgeSynthesizer.h ]; then
  rm -rf surge
  git init -q surge
  git -C surge remote add origin https://github.com/surge-synthesizer/surge.git
  git -C surge fetch -q --depth 1 origin "$SURGE_COMMIT"
  git -C surge checkout -q FETCH_HEAD
fi

cd surge
# only the submodules the synth engine needs (no JUCE, plugins or LuaJIT)
for p in libs/eurorack/eurorack libs/fmt libs/simde libs/tuning-library libs/PEGTL libs/pffft \
         libs/sst/sst-basic-blocks libs/sst/sst-cpputils libs/sst/sst-effects libs/sst/sst-filters \
         libs/sst/sst-plugininfra libs/sst/sst-waveshapers libs/sst/sst-cmake libs/r8brain-free-src libs/zstd; do
  git submodule update -q --init --depth 1 "$p"
done
git -C libs/sst/sst-plugininfra submodule update -q --init --depth 1

# --- small fixes so Surge builds as part of TinyStudio, for Android
# 1. r8brain is found relative to the top-level project; Surge isn't the top level here
sed -i.bak 's#${CMAKE_SOURCE_DIR}/libs/r8brain-free-src#${SURGE_SOURCE_DIR}/libs/r8brain-free-src#g' src/common/CMakeLists.txt
# 2. Android's libc only has backtrace() from API 33; the stack-trace helper isn't needed here
python3 - <<'PY'
p = 'libs/sst/sst-plugininfra/src/misc_linux.cpp'
s = open(p).read()
if '__ANDROID__' not in s:
    s = s.replace('#include <execinfo.h>', '#if !defined(__ANDROID__)\n#include <execinfo.h>\n#endif')
    s = s.replace('    void *callstack[128];', '#if defined(__ANDROID__)\n    (void)depth;\n    return "";\n#else\n    void *callstack[128];', 1)
    s = s.replace('    free(strs);\n    return oss.str();\n}', '    free(strs);\n    return oss.str();\n#endif\n}', 1)
    open(p, 'w').write(s)
PY

# --- factory content (patches, wavetables, presets) -> app/src/main/assets/surge-data.zip
mkdir -p "$ROOT/app/src/main/assets"
rm -f "$ROOT/app/src/main/assets/surge-data.zip"
(cd resources/data && zip -qr "$ROOT/app/src/main/assets/surge-data.zip" patches_factory wavetables fx_presets modulator_presets)
echo "Surge XT ready: $(du -h "$ROOT/app/src/main/assets/surge-data.zip" | cut -f1) of factory content"
