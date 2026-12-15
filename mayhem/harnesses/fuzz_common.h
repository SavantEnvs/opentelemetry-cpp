// Shared helpers for the opentelemetry-cpp fuzz harnesses.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "opentelemetry/context/propagation/text_map_propagator.h"
#include "opentelemetry/nostd/string_view.h"

namespace fuzz
{
// Split the input into up to n fields on '\n' (remaining bytes go to the last field).
inline std::vector<std::string> SplitLines(const uint8_t *data, size_t size, size_t n)
{
  std::vector<std::string> out;
  std::string cur;
  for (size_t i = 0; i < size; ++i)
  {
    char c = static_cast<char>(data[i]);
    if (c == '\n' && out.size() + 1 < n)
    {
      out.push_back(cur);
      cur.clear();
    }
    else
    {
      cur.push_back(c);
    }
  }
  out.push_back(cur);
  while (out.size() < n)
    out.emplace_back();
  return out;
}

// HTTP-header-like carrier, as an inbound request would hand the propagators.
class MapCarrier : public opentelemetry::context::propagation::TextMapCarrier
{
public:
  opentelemetry::nostd::string_view Get(
      opentelemetry::nostd::string_view key) const noexcept override
  {
    auto it = headers_.find(std::string(key));
    if (it != headers_.end())
      return opentelemetry::nostd::string_view(it->second);
    return "";
  }
  void Set(opentelemetry::nostd::string_view key,
           opentelemetry::nostd::string_view value) noexcept override
  {
    headers_[std::string(key)] = std::string(value);
  }
  std::map<std::string, std::string> headers_;
};
}  // namespace fuzz
