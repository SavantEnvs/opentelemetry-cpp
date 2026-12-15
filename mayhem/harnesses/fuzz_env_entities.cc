// OTEL_ENTITIES parsing in resource_detector::EnvEntityDetector (entity type, id/description
// key=value lists, percent-decoding, schema URL), as read from the process environment.
#include <cstdint>
#include <cstdlib>
#include <string>

#include "opentelemetry/resource_detectors/env_entity_detector.h"
#include "opentelemetry/sdk/common/global_log_handler.h"
#include "opentelemetry/sdk/resource/resource.h"

using namespace opentelemetry;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
  // Constant for the whole run: silence the detector's warnings about malformed entities.
  sdk::common::internal_log::GlobalLogHandler::SetLogLevel(
      sdk::common::internal_log::LogLevel::None);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  for (size_t i = 0; i < size; ++i)
    if (data[i] == 0)
      return -1;  // an environment variable value cannot contain NUL (POSIX environ is C strings)
  std::string v(reinterpret_cast<const char *>(data), size);
  // Reset from this input on every iteration, so no state carries over.
  setenv("OTEL_ENTITIES", v.c_str(), 1);
  resource_detector::EnvEntityDetector detector;
  auto res = detector.Detect();
  for (auto &kv : res.GetAttributes())
    (void)kv.first.size();
  (void)res.GetSchemaURL();
  return 0;
}
