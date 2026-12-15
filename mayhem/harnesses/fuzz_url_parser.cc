// ext::http::common::UrlParser / UrlDecoder — parses the exporter endpoint URLs (e.g. from
// OTEL_EXPORTER_*_ENDPOINT) into scheme/host/port/path/query, and percent-decodes.
// The same bytes also go to the curl client's HttpTimeUtil, which parses a server's Retry-After
// header value as delay-seconds or an HTTP-date (RFC 7231 7.1.3).
#include <chrono>
#include <cstdint>
#include <string>
#include "opentelemetry/ext/http/client/curl/http_time_util.h"
#include "opentelemetry/ext/http/common/url_parser.h"

using namespace opentelemetry::ext::http::common;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  std::string s(reinterpret_cast<const char *>(data), size);
  UrlParser p(s);
  if (p.success_)
  {
    std::string all = p.scheme_ + p.host_ + std::to_string(p.port_) + p.path_ + p.query_;
    (void)all;
  }
  (void)UrlDecoder::Decode(s);

  using opentelemetry::ext::http::client::curl::HttpTimeUtil;
  std::chrono::seconds delay{};
  (void)HttpTimeUtil::ParseDelaySeconds(s, delay);
  std::chrono::system_clock::time_point date{};
  (void)HttpTimeUtil::ParseHttpDate(s, date);
  return 0;
}
