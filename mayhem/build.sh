#!/usr/bin/env bash
# mayhem/build.sh — opentelemetry-cpp: sanitized libFuzzer harnesses + standalone reproducers, and
# upstream's whole GoogleTest/ctest tree (normal flags) for mayhem/test.sh. Re-runnable, offline.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:?STANDALONE_FUZZ_MAIN must point at the LLVM standalone driver (base image)}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

SRC="${SRC:-/mayhem}"
cd "$SRC"

# rapidyaml is pre-fetched into the image (mayhem/Dockerfile); never let CMake reach the network.
RYML_SRC=/opt/toolchains/deps/ryml-0.16.0/src
COMMON_OPTS=(
  -G Ninja
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  -DFETCHCONTENT_SOURCE_DIR_RYML="$RYML_SRC"
  -DOTELCPP_WITH_CONFIGURATION=ON
  -DOTELCPP_WITH_ELASTICSEARCH=ON
  -DOTELCPP_WITH_EXAMPLES=OFF
  -DOTELCPP_WITH_BENCHMARK=OFF
  -DOTELCPP_WITH_FUNC_TESTS=OFF
  # Zipkin stays ON for test.sh (zipkin_recordable_test). There is no Zipkin fuzz target: ZipkinExporter::Export
  # std::terminate()s on any span string with invalid UTF-8 (json dump(), zipkin_exporter.cc:99), so it cannot fuzz.
  -DOTELCPP_WITH_ZIPKIN=ON
  -DOTELCPP_WITH_RESOURCE_DETECTORS_PREVIEW=ON
)

# mayhem/lsan_off.cc (compiled with the fuzz flags) is linked into every fuzz + -standalone binary
# so LeakSanitizer is off (SPEC 6.2 item 15) while ASan/UBSan stay halting.
# 1+2) Sanitized + SanCov-instrumented library build and the harnesses, in one CMake tree that wraps
#      upstream as a subproject (mayhem/harnesses/CMakeLists.txt).
FUZZ_FLAGS="-O1 $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
# The fuzz tree leaves the protobuf exporters and Prometheus out: fuzz_otlp_env compiles otlp_environment.cc
# itself (no protobuf), and no target links the OTLP or Prometheus exporters.
cmake -S mayhem/harnesses -B mayhem/build-fuzz "${COMMON_OPTS[@]}" \
  -DOTELCPP_WITH_OTLP_GRPC=OFF -DOTELCPP_WITH_OTLP_HTTP=OFF -DOTELCPP_WITH_OTLP_FILE=OFF \
  -DOTELCPP_WITH_PROMETHEUS=OFF -DOTELCPP_WITH_OPENTRACING=OFF \
  -DCMAKE_BUILD_TYPE= \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS" \
  -DBUILD_TESTING=OFF -DOTELCPP_BUILD_TESTING=OFF \
  -DLSAN_OFF_SRC="$SRC/mayhem/lsan_off.cc" \
  -DOTEL_SRC="$SRC" -DFUZZ_ENGINE="$LIB_FUZZING_ENGINE" -DSTANDALONE_MAIN="$STANDALONE_FUZZ_MAIN"
cmake --build mayhem/build-fuzz -j"$MAYHEM_JOBS"

mkdir -p "$SRC/mayhem/out"
for t in fuzz_yaml_config fuzz_trace_context fuzz_baggage fuzz_b3_jaeger fuzz_url_parser \
         fuzz_base64 fuzz_resource_env fuzz_es_log_export fuzz_env_entities \
         fuzz_otlp_env; do
  cp -f "mayhem/build-fuzz/$t" "mayhem/build-fuzz/$t-standalone" "$SRC/mayhem/out/"
done

# 3) Upstream's whole unit-test tree, NORMAL flags (no sanitizers), for test.sh (which runs it with ctest).
#    Debug, like upstream CI's ctest runs, so the library's assert()s stay on while the oracle runs.
#    Every exporter is ON here, as in upstream CI's ctest runs: OTLP gRPC + HTTP + file (protobuf/protoc
#    and gRPC/grpc_cpp_plugin from apt, opentelemetry-proto from its submodule), Prometheus (prometheus-cpp
#    from its submodule) and the opentracing shim (opentracing-cpp from its submodule). So exporters/otlp/test
#    (incl. the otlp_environment.cc env-config cases behind fuzz-otlp-env), exporters/prometheus/test and
#    opentracing-shim/test are part of the oracle.
cmake -S . -B mayhem/build-tests "${COMMON_OPTS[@]}" \
  -DOTELCPP_WITH_OTLP_GRPC=ON -DOTELCPP_WITH_OTLP_HTTP=ON -DOTELCPP_WITH_OTLP_FILE=ON \
  -DOTELCPP_WITH_PROMETHEUS=ON -DOTELCPP_WITH_OPENTRACING=ON \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
  -DBUILD_TESTING=ON -DOTELCPP_BUILD_TESTING=ON
cmake --build mayhem/build-tests -j"$MAYHEM_JOBS"
