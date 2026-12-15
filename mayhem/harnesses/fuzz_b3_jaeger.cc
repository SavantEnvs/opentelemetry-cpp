// B3 (single + multi header) and Jaeger (`uber-trace-id`) propagators on inbound headers.
// Input: "<b3>\n<X-B3-TraceId>\n<X-B3-SpanId>\n<X-B3-Sampled>\n<uber-trace-id>".
#include <cstdint>
#include "fuzz_common.h"
#include "opentelemetry/context/context.h"
#include "opentelemetry/trace/context.h"
#include "opentelemetry/trace/propagation/b3_propagator.h"
#include "opentelemetry/trace/propagation/jaeger.h"
#include "opentelemetry/trace/span.h"

using namespace opentelemetry;

template <typename P>
static void RoundTrip(P &prop, const fuzz::MapCarrier &in)
{
  context::Context ctx;
  auto extracted = prop.Extract(in, ctx);
  auto sc        = trace::GetSpan(extracted)->GetContext();
  (void)sc.IsValid();
  fuzz::MapCarrier out;
  prop.Inject(out, extracted);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  auto f = fuzz::SplitLines(data, size, 5);
  fuzz::MapCarrier in;
  in.headers_["b3"]            = f[0];
  in.headers_["X-B3-TraceId"]  = f[1];
  in.headers_["X-B3-SpanId"]   = f[2];
  in.headers_["X-B3-Sampled"]  = f[3];
  in.headers_["uber-trace-id"] = f[4];

  trace::propagation::B3Propagator b3;
  RoundTrip(b3, in);
  trace::propagation::B3PropagatorMultiHeader b3m;
  RoundTrip(b3m, in);
  trace::propagation::JaegerPropagator jaeger;
  RoundTrip(jaeger, in);
  return 0;
}
