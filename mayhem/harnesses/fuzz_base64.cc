// sdk::common::Base64Unescape / Base64Escape round trip.
#include <cstdint>
#include <cstdlib>
#include <string>
#include "opentelemetry/sdk/common/base64.h"

using namespace opentelemetry::sdk::common;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  std::string s(reinterpret_cast<const char *>(data), size);
  std::string dec;
  if (Base64Unescape(s, &dec))
  {
    std::string re = Base64Escape(dec);
    std::string dec2;
    if (!Base64Unescape(re, &dec2) || dec2 != dec)
      abort();  // re-encoding a decoded value must decode to the same bytes
  }
  std::string enc = Base64Escape(s);
  std::string back;
  if (!Base64Unescape(enc, &back) || back != s)
    abort();  // Base64Escape output must always decode back to the input
  return 0;
}
