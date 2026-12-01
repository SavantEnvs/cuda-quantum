#!/usr/bin/env bash
#
# mayhem/build.sh — build cuda-quantum's fuzz harnesses and the oracle suite.
#
# The full CUDA-Q build needs a patched LLVM/MLIR 22 toolchain (hours to build), so this builds the
# parts that decode untrusted data and do not depend on it:
#   * math/gf2 via its own standalone CMake project (sanitized static lib + upstream's C tests),
#   * runtime/common/RecordLogParser.cpp, runtime/common/AnalogHamiltonian.cpp and the
#     runtime/logger sources they link against, compiled directly (they need only fmt/spdlog,
#     header-only from /opt/toolchains/deps, and the vendored tpls/json).
# All output lands in mayhem/out/ (gitignored).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${CQ_FMT_INCLUDE:=/opt/toolchains/deps/fmt-fc8d07cfe54ba9f5019453dfdb112491246ee017/include}"
: "${CQ_SPDLOG_INCLUDE:=/opt/toolchains/deps/spdlog-287333ee00555aaece5a5cf6acc9040563c6f642/include}"
# SanCov on the fuzzed library code too, not only the harness TU (unconditional).
FUZZ_COV_FLAGS="-fsanitize=fuzzer-no-link"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
OUT="$SRC/mayhem/out"
mkdir -p "$OUT/obj-fuzz" "$OUT/obj-test"

# ---- 1) math/gf2: upstream's standalone CMake build -------------------------------------------
cmake -S math/gf2 -B "$OUT/gf2-fuzz" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_SHARED_LIBS=OFF -DCUDAQ_GF2_BUILD_TESTS=OFF \
  -DCMAKE_C_FLAGS="$SANITIZER_FLAGS $FUZZ_COV_FLAGS $DEBUG_FLAGS" -DCMAKE_CXX_FLAGS="$SANITIZER_FLAGS $FUZZ_COV_FLAGS $DEBUG_FLAGS"
cmake --build "$OUT/gf2-fuzz" -j"$MAYHEM_JOBS"
# Test build (normal flags) with upstream's own C test programs.
cmake -S math/gf2 -B "$OUT/gf2-tests" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=OFF -DCUDAQ_GF2_BUILD_TESTS=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$OUT/gf2-tests" -j"$MAYHEM_JOBS"

# ---- 2) runtime decoders ------------------------------------------------------------------------
RT_SRCS=(runtime/common/RecordLogParser.cpp runtime/common/AnalogHamiltonian.cpp
         runtime/logger/logger.cpp runtime/logger/tracer.cpp
         runtime/logger/chrome_tracer.cpp runtime/logger/spdlog_tracer.cpp)
RT_CXXFLAGS=(-std=c++20 -DFMT_HEADER_ONLY -DSPDLOG_FMT_EXTERNAL -DSPDLOG_HEADER_ONLY
             -I"$SRC/runtime" -I"$SRC/runtime/include" -I"$SRC/runtime/cudaq"
             -I"$SRC/tpls/json/single_include" -I"$SRC/tpls/json/single_include_fwd"
             -I"$CQ_FMT_INCLUDE" -I"$CQ_SPDLOG_INCLUDE")

compile_set() { # <objdir> <flags...>
  local dir="$1"; shift
  printf '%s\n' "${RT_SRCS[@]}" | xargs -P "$MAYHEM_JOBS" -I{} sh -c \
    'o="$0/$(echo "{}" | tr / _).o"; exec "$CXX" "$@" -c "{}" -o "$o"' "$dir" "$@"
}
compile_set "$OUT/obj-fuzz" "${RT_CXXFLAGS[@]}" -O1 $SANITIZER_FLAGS $FUZZ_COV_FLAGS $DEBUG_FLAGS
compile_set "$OUT/obj-test" "${RT_CXXFLAGS[@]}" -O2 $COVERAGE_FLAGS

# ---- 3) harnesses: libFuzzer binary + standalone reproducer each -------------------------------
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"
link_harness() { # <name> <extra objs/libs/flags...>
  local name="$1"; shift
  $CXX $SANITIZER_FLAGS $FUZZ_COV_FLAGS $DEBUG_FLAGS -O1 "${RT_CXXFLAGS[@]}" -I"$SRC/math/gf2/include" \
    -c "mayhem/harnesses/$name.cpp" -o "$OUT/$name.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/$name.o" "$OUT/lsan_off.o" "$@" \
    -o "$OUT/$name"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/$name.o" "$OUT/lsan_off.o" "$@" \
    -o "$OUT/$name-standalone"
}
link_harness fuzz_record_log_parser "$OUT"/obj-fuzz/*.o -lpthread
link_harness fuzz_ahs_json "$OUT"/obj-fuzz/*.o -lpthread
link_harness fuzz_gf2_csc "$OUT/gf2-fuzz/libcudaq-gf2.a"

# ---- 4) oracle driver for test.sh (normal flags) ----------------------------------------------
$CXX -O2 $COVERAGE_FLAGS "${RT_CXXFLAGS[@]}" mayhem/harnesses/cq_oracle.cpp "$OUT"/obj-test/*.o \
  -lpthread -o "$OUT/cq_oracle"
echo "build.sh: done"
