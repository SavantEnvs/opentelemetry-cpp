# Wraps upstream opentelemetry-cpp as a subproject so the fuzz harnesses link the exact targets
# (and compile definitions) upstream builds. Driven by mayhem/build.sh.
cmake_minimum_required(VERSION 3.16)
project(otel_fuzz C CXX)

set(OTEL_SRC "" CACHE PATH "opentelemetry-cpp source root")
set(FUZZ_ENGINE "-fsanitize=fuzzer" CACHE STRING "libFuzzer link flag")
set(STANDALONE_MAIN "" CACHE FILEPATH "LLVM run-once standalone driver (C)")
set(LSAN_OFF_SRC "" CACHE FILEPATH "mayhem/lsan_off.cc (disables LeakSanitizer)")
add_subdirectory(${OTEL_SRC} otel)

add_library(fuzz_standalone_main OBJECT ${STANDALONE_MAIN})
set_source_files_properties(${STANDALONE_MAIN} PROPERTIES LANGUAGE C)
add_library(fuzz_lsan_off OBJECT ${LSAN_OFF_SRC})

function(otel_fuzzer name)
  add_executable(${name} ${name}.cc $<TARGET_OBJECTS:fuzz_lsan_off>)
  target_link_libraries(${name} PRIVATE ${ARGN})
  target_link_options(${name} PRIVATE ${FUZZ_ENGINE})
  add_executable(${name}-standalone ${name}.cc $<TARGET_OBJECTS:fuzz_lsan_off>
                                    $<TARGET_OBJECTS:fuzz_standalone_main>)
  target_link_libraries(${name}-standalone PRIVATE ${ARGN})
endfunction()

otel_fuzzer(fuzz_yaml_config
  opentelemetry-cpp::configuration_yaml opentelemetry-cpp::configuration_core
  opentelemetry-cpp::configuration_registry_factory
  opentelemetry-cpp::ostream_span_exporter_builder
  opentelemetry-cpp::ostream_metrics_exporter_builder
  opentelemetry-cpp::ostream_log_record_exporter_builder)
otel_fuzzer(fuzz_trace_context opentelemetry-cpp::api)
otel_fuzzer(fuzz_baggage opentelemetry-cpp::api)
otel_fuzzer(fuzz_b3_jaeger opentelemetry-cpp::api)
otel_fuzzer(fuzz_url_parser opentelemetry-cpp::ext opentelemetry-cpp::http_client_curl)
otel_fuzzer(fuzz_base64 opentelemetry-cpp::common)
otel_fuzzer(fuzz_resource_env opentelemetry-cpp::resources)
otel_fuzzer(fuzz_es_log_export opentelemetry-cpp::elasticsearch_log_record_exporter)
otel_fuzzer(fuzz_env_entities opentelemetry-cpp::env_entity_resource_detector)
# otlp_environment.cc has no protobuf dependency; compile it into the harness directly.
otel_fuzzer(fuzz_otlp_env opentelemetry-cpp::common)
foreach(_t fuzz_otlp_env fuzz_otlp_env-standalone)
  target_sources(${_t} PRIVATE ${OTEL_SRC}/exporters/otlp/src/otlp_environment.cc)
  target_include_directories(${_t} PRIVATE ${OTEL_SRC}/exporters/otlp/include)
endforeach()
