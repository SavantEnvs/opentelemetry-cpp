// W3C Baggage: inbound `baggage` header via Baggage::FromHeader and BaggagePropagator.
// Input: "<baggage header>\n<key>\n<value>".
#include <cstdint>
#include "fuzz_common.h"
#include "opentelemetry/baggage/baggage.h"
#include "opentelemetry/baggage/baggage_context.h"
#include "opentelemetry/baggage/propagation/baggage_propagator.h"
#include "opentelemetry/context/context.h"

using namespace opentelemetry;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  auto f = fuzz::SplitLines(data, size, 3);
  auto b = baggage::Baggage::FromHeader(f[0]);
  (void)b->ToHeader();
  b->GetAllEntries([](nostd::string_view, nostd::string_view) { return true; });
  std::string v;
  b->GetValue(f[1], v);
  auto b2 = b->Set(f[1], f[2]);
  (void)b2->ToHeader();
  auto b3 = b2->Delete(f[1]);
  (void)b3->ToHeader();

  fuzz::MapCarrier in;
  in.headers_["baggage"] = f[0];
  baggage::propagation::BaggagePropagator prop;
  context::Context ctx;
  auto extracted = prop.Extract(in, ctx);
  fuzz::MapCarrier out;
  prop.Inject(out, extracted);
  return 0;
}
