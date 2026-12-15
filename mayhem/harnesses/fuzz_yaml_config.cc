// Declarative configuration: YAML config file -> YamlConfigurationParser::ParseString (ryml +
// configuration_parser.cc) -> ConfiguredSdk::Create (SDK builders), as an application does with a
// user-supplied OTEL_CONFIG_FILE. Console (ostream) exporters are registered, as in
// examples/configuration/main.cc, so the SDK-builder half is reached.
#include <cstdint>
#include <memory>
#include <string>

#include "opentelemetry/exporters/ostream/console_log_record_builder.h"
#include "opentelemetry/exporters/ostream/console_push_metric_builder.h"
#include "opentelemetry/exporters/ostream/console_span_builder.h"
#include "opentelemetry/sdk/common/global_log_handler.h"
#include "opentelemetry/sdk/configuration/configuration.h"
#include "opentelemetry/sdk/configuration/configured_sdk.h"
#include "opentelemetry/sdk/configuration/registry.h"
#include "opentelemetry/sdk/configuration/registry_factory.h"
#include "opentelemetry/sdk/configuration/yaml_configuration_parser.h"

using namespace opentelemetry;

static std::shared_ptr<sdk::configuration::Registry> g_registry;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
  // Constant for the whole run (no input can change it): keep the parser's error logging quiet.
  sdk::common::internal_log::GlobalLogHandler::SetLogLevel(
      sdk::common::internal_log::LogLevel::None);
  // The registry only maps component names to builders; it is read-only after this point.
  g_registry = std::shared_ptr<sdk::configuration::Registry>(
      sdk::configuration::RegistryFactory::Create());
  exporter::trace::ConsoleSpanBuilder::Register(g_registry.get());
  exporter::metrics::ConsolePushMetricBuilder::Register(g_registry.get());
  exporter::logs::ConsoleLogRecordBuilder::Register(g_registry.get());
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  std::string content(reinterpret_cast<const char *>(data), size);
  auto model = sdk::configuration::YamlConfigurationParser::ParseString("fuzz.yaml", content);
  if (model == nullptr)
    return 0;
  // Not installed globally: the SDK is built from this input only and destroyed right away.
  auto configured = sdk::configuration::ConfiguredSdk::Create(g_registry, model);
  configured.reset();
  return 0;
}
