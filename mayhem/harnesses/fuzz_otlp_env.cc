// OTLP exporter configuration read from the process environment (exporters/otlp/src/
// otlp_environment.cc): OTEL_EXPORTER_OTLP[_TRACES]_HEADERS is a percent-encoded key=value list
// (KeyValueStringTokenizer), *_TIMEOUT a duration string, *_ENDPOINT/_PROTOCOL/_COMPRESSION strings,
// *_INSECURE a bool. otlp_environment.cc has no protobuf dependency, so it is compiled straight into
// this harness (the OTLP exporters that normally carry it need protobuf, which the image lacks).
// Input: one value per line, in the order of kVars below (NUL bytes cannot be in an env var).
#include <cstdint>
#include <cstdlib>
#include <string>

#include "fuzz_common.h"
#include "opentelemetry/exporters/otlp/otlp_environment.h"
#include "opentelemetry/sdk/common/global_log_handler.h"

using namespace opentelemetry;
namespace otlp = opentelemetry::exporter::otlp;

static const char *const kVars[] = {
    "OTEL_EXPORTER_OTLP_HEADERS",     "OTEL_EXPORTER_OTLP_TRACES_HEADERS",
    "OTEL_EXPORTER_OTLP_TIMEOUT",     "OTEL_EXPORTER_OTLP_TRACES_TIMEOUT",
    "OTEL_EXPORTER_OTLP_ENDPOINT",    "OTEL_EXPORTER_OTLP_TRACES_ENDPOINT",
    "OTEL_EXPORTER_OTLP_INSECURE",    "OTEL_EXPORTER_OTLP_TRACES_COMPRESSION",
};
static const size_t kNumVars = sizeof(kVars) / sizeof(kVars[0]);

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
  sdk::common::internal_log::GlobalLogHandler::SetLogLevel(
      sdk::common::internal_log::LogLevel::None);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  for (size_t i = 0; i < size; ++i)
    if (data[i] == 0)
      return -1;  // an environment variable value cannot contain NUL (POSIX environ is C strings)
  auto f = fuzz::SplitLines(data, size, kNumVars);
  // Every variable is (re)set or unset from this input on every iteration, so no state carries over.
  for (size_t i = 0; i < kNumVars; ++i)
  {
    if (f[i].empty())
      unsetenv(kVars[i]);
    else
      setenv(kVars[i], f[i].c_str(), 1);
  }

  auto headers = otlp::GetOtlpDefaultTracesHeaders();
  for (auto &kv : headers)
    (void)(kv.first.size() + kv.second.size());
  (void)otlp::GetOtlpDefaultTracesTimeout();
  (void)otlp::GetOtlpDefaultHttpTracesEndpoint();
  (void)otlp::GetOtlpDefaultGrpcTracesEndpoint();
  (void)otlp::GetOtlpDefaultGrpcTracesIsInsecure();
  (void)otlp::GetOtlpDefaultTracesCompression();
  return 0;
}
