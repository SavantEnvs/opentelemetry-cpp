// W3C Trace Context propagator: inbound `traceparent` / `tracestate` headers.
// Input: "<traceparent>\n<tracestate>\n<key>\n<value>".
#include <cstdint>
#include "fuzz_common.h"
#include "opentelemetry/context/context.h"
#include "opentelemetry/trace/context.h"
#include "opentelemetry/trace/propagation/http_trace_context.h"
#include "opentelemetry/trace/span.h"
#include "opentelemetry/trace/trace_state.h"

using namespace opentelemetry;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  auto f = fuzz::SplitLines(data, size, 4);
  fuzz::MapCarrier in;
  in.headers_["traceparent"] = f[0];
  in.headers_["tracestate"]  = f[1];

  trace::propagation::HttpTraceContext prop;
  context::Context ctx;
  auto extracted = prop.Extract(in, ctx);
  auto span      = trace::GetSpan(extracted);
  auto sc        = span->GetContext();
  auto ts        = sc.trace_state();
  std::string hdr = ts->ToHeader();
  std::string v;
  ts->Get(f[2], v);
  auto ts2 = ts->Set(f[2], f[3]);
  (void)ts2->ToHeader();
  auto ts3 = ts->Delete(f[2]);
  (void)ts3->ToHeader();

  fuzz::MapCarrier out;
  prop.Inject(out, extracted);

  // Standalone tracestate parsing.
  auto direct = trace::TraceState::FromHeader(f[1]);
  direct->GetAllEntries([](nostd::string_view, nostd::string_view) { return true; });
  (void)trace::TraceState::IsValidKey(f[2]);
  (void)trace::TraceState::IsValidValue(f[3]);
  return 0;
}
