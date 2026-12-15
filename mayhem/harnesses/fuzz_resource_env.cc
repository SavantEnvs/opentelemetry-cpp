// OTEL_RESOURCE_ATTRIBUTES / OTEL_SERVICE_NAME parsing (percent-decoded key=value list) in
// sdk::resource::OTELResourceDetector, as read from the process environment at start-up.
// Input: "<OTEL_RESOURCE_ATTRIBUTES>\n<OTEL_SERVICE_NAME>" (NUL bytes cannot be in an env var).
#include <cstdint>
#include <cstdlib>
#include <string>

#include "fuzz_common.h"
#include "opentelemetry/sdk/common/global_log_handler.h"
#include "opentelemetry/sdk/resource/resource.h"
#include "opentelemetry/sdk/resource/resource_detector.h"

using namespace opentelemetry;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  for (size_t i = 0; i < size; ++i)
    if (data[i] == 0)
      return -1;  // an environment variable value cannot contain NUL (POSIX environ is C strings)
  auto f = fuzz::SplitLines(data, size, 2);
  // Both variables are (re)set from this input on every iteration, so no state carries over.
  setenv("OTEL_RESOURCE_ATTRIBUTES", f[0].c_str(), 1);
  if (f[1].empty())
    unsetenv("OTEL_SERVICE_NAME");
  else
    setenv("OTEL_SERVICE_NAME", f[1].c_str(), 1);

  sdk::resource::OTELResourceDetector detector;
  auto res = detector.Detect();
  auto merged = sdk::resource::Resource::Create({}).Merge(res);
  for (auto &kv : merged.GetAttributes())
    (void)kv.first.size();
  return 0;
}
