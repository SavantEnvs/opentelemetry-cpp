// Elasticsearch log exporter: a log record whose body / attributes / resource carry untrusted
// strings (e.g. a logged request field) goes through ElasticsearchLogRecordExporter::Export, which
// serialises it to the bulk JSON body (ElasticSearchRecordable + nlohmann dump) before sending.
// The exporter points at a closed loopback port, so the HTTP send fails fast after the body is built.
// Input: "<body>\n<attr key>\n<attr value>\n<resource key>\n<resource value>\n<bytes attr>".
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "fuzz_common.h"
#include "opentelemetry/common/attribute_value.h"
#include "opentelemetry/exporters/elasticsearch/es_log_record_exporter.h"
#include "opentelemetry/nostd/span.h"
#include "opentelemetry/sdk/common/global_log_handler.h"
#include "opentelemetry/sdk/logs/recordable.h"
#include "opentelemetry/sdk/resource/resource.h"

using namespace opentelemetry;
namespace es = opentelemetry::exporter::logs;

static std::unique_ptr<es::ElasticsearchLogRecordExporter> g_exporter;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
  sdk::common::internal_log::GlobalLogHandler::SetLogLevel(
      sdk::common::internal_log::LogLevel::None);
  // Port 1 on loopback: nothing listens there, so the connect is refused immediately.
  es::ElasticsearchExporterOptions opts("127.0.0.1", 1, "logs", 1, false);
  g_exporter.reset(new es::ElasticsearchLogRecordExporter(opts));
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  auto f   = fuzz::SplitLines(data, size, 6);
  auto rec = g_exporter->MakeRecordable();
  rec->SetSeverity(static_cast<logs::Severity>(size % 25));
  auto resource = sdk::resource::Resource::Create({{f[3], f[4]}});
  rec->SetResource(resource);
  rec->SetBody(nostd::string_view(f[0]));
  // Attribute keys are chosen by the instrumentation, values carry the untrusted data. The key is
  // still fuzzed, but under an "attr." prefix: ElasticSearchRecordable writes attributes at the top
  // level of the document, next to its own "log"/"ecs"/"resource" objects. A raw key "log" followed
  // by SetSeverity / SetInstrumentationScope throws nlohmann type_error.305 from a noexcept function
  // (std::terminate); confirmed with the standalone binary and reported as an upstream finding.
  std::string key = "attr." + f[1];
  rec->SetAttribute(key, nostd::string_view(f[2]));
  std::vector<nostd::string_view> arr{f[0], f[2], f[4]};
  rec->SetAttribute("attr.array", nostd::span<const nostd::string_view>(arr.data(), arr.size()));
  std::vector<uint8_t> bytes(f[5].begin(), f[5].end());
  rec->SetAttribute("attr.bytes", nostd::span<const uint8_t>(bytes.data(), bytes.size()));

  std::vector<std::unique_ptr<sdk::logs::Recordable>> batch;
  batch.push_back(std::move(rec));
  g_exporter->Export(nostd::span<std::unique_ptr<sdk::logs::Recordable>>(batch.data(), batch.size()));
  return 0;
}
