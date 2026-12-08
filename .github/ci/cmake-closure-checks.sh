#!/usr/bin/env bash
set -euxo pipefail

cmake -S "$GITHUB_WORKSPACE" -B "$RUNNER_TEMP/gecode-closure-minimodel" \
  -DCMAKE_BUILD_TYPE=$BUILD_TYPE \
  -DGECODE_ENABLE_QT=OFF \
  -DGECODE_ENABLE_GIST=OFF \
  -DGECODE_ENABLE_MINIMODEL=ON \
  -DGECODE_ENABLE_SET_VARS=OFF \
  -DGECODE_ENABLE_FLOAT_VARS=OFF \
  -DGECODE_ENABLE_DRIVER=OFF \
  -DGECODE_ENABLE_FLATZINC=OFF \
  -DGECODE_ENABLE_EXAMPLES=OFF \
  -DGECODE_ENABLE_INT_VARS=OFF
grep -q 'GECODE_ENABLE_INT_VARS:BOOL=ON' "$RUNNER_TEMP/gecode-closure-minimodel/CMakeCache.txt"
grep -q 'gecode/model/core.hh' "$RUNNER_TEMP/gecode-closure-minimodel/cmake_install.cmake"
if grep -q 'gecode/model/driver.hh' "$RUNNER_TEMP/gecode-closure-minimodel/cmake_install.cmake"; then exit 1; fi

cmake -S "$GITHUB_WORKSPACE" -B "$RUNNER_TEMP/gecode-no-cpprofiler" \
  -DCMAKE_BUILD_TYPE=$BUILD_TYPE \
  -DGECODE_ENABLE_QT=OFF \
  -DGECODE_ENABLE_GIST=OFF \
  -DGECODE_ENABLE_CPPROFILER=OFF \
  -DGECODE_ENABLE_MPFR=OFF \
  -DGECODE_ENABLE_EXAMPLES=OFF
if grep -q -- '--cp-profiler' "$RUNNER_TEMP/gecode-no-cpprofiler/tools/flatzinc/gecode.msc"; then exit 1; fi

model_off_build="$RUNNER_TEMP/gecode-closure-no-model"
model_off_install="$RUNNER_TEMP/gecode-closure-no-model-install"
cmake -S "$GITHUB_WORKSPACE" -B "$model_off_build" \
  -DCMAKE_BUILD_TYPE=$BUILD_TYPE \
  -DGECODE_ENABLE_QT=OFF \
  -DGECODE_ENABLE_GIST=OFF \
  -DGECODE_ENABLE_MODEL=OFF \
  -DGECODE_ENABLE_FLATZINC=OFF \
  -DGECODE_ENABLE_SET_VARS=OFF \
  -DGECODE_ENABLE_FLOAT_VARS=OFF \
  -DGECODE_ENABLE_MINIMODEL=OFF \
  -DGECODE_ENABLE_DRIVER=OFF \
  -DGECODE_ENABLE_EXAMPLES=OFF
cmake --build "$model_off_build" -j4
cmake --install "$model_off_build" --prefix "$model_off_install"
if cmake --build "$model_off_build" --target gecodemodel; then exit 1; fi
if cmake --build "$model_off_build" --target gecodeflatzinc; then exit 1; fi
if cmake --build "$model_off_build" --target fzn-gecode; then exit 1; fi
if test -e "$model_off_install/include/gecode/model.hh"; then exit 1; fi
if test -d "$model_off_install/include/gecode/model"; then exit 1; fi
if test -d "$model_off_install/share/doc/gecode/examples"; then exit 1; fi
if test -e "$model_off_install/bin/fzn-gecode"; then exit 1; fi
targets_file="$(find "$model_off_install" -name GecodeTargets.cmake -print -quit)"
if grep -q 'gecodemodel' "$targets_file"; then exit 1; fi
if grep -q 'gecodeflatzinc' "$targets_file"; then exit 1; fi
