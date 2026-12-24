// tag::imports[]
#include <couchbase/cluster.hxx>
#include <couchbase/logger.hxx>
// end::imports[]
#include <couchbase/codec/tao_json_serializer.hxx>

// tag::metrics-otel-imports[]
#include <couchbase/metrics/otel_meter.hxx>

#include <opentelemetry/exporters/otlp/otlp_http_metric_exporter_factory.h>
#include <opentelemetry/exporters/otlp/otlp_http_metric_exporter_options.h>
#include <opentelemetry/sdk/metrics/aggregation/aggregation_config.h>
#include <opentelemetry/sdk/metrics/export/periodic_exporting_metric_reader_factory.h>
#include <opentelemetry/sdk/metrics/export/periodic_exporting_metric_reader_options.h>
#include <opentelemetry/sdk/metrics/meter_context_factory.h>
#include <opentelemetry/sdk/metrics/meter_provider.h>
#include <opentelemetry/sdk/metrics/meter_provider_factory.h>
#include <opentelemetry/sdk/metrics/view/instrument_selector_factory.h>
#include <opentelemetry/sdk/metrics/view/meter_selector_factory.h>
#include <opentelemetry/sdk/metrics/view/view_factory.h>
#include <opentelemetry/sdk/metrics/view/view_registry_factory.h>
#include <opentelemetry/sdk/resource/resource.h>
// end::metrics-otel-imports[]

// tag::tracing-otel-imports[]
#include <couchbase/tracing/otel_tracer.hxx>

#include <opentelemetry/exporters/otlp/otlp_http_exporter_factory.h>
#include <opentelemetry/exporters/otlp/otlp_http_exporter_options.h>
#include <opentelemetry/sdk/resource/resource.h>
#include <opentelemetry/sdk/trace/batch_span_processor_factory.h>
#include <opentelemetry/sdk/trace/batch_span_processor_options.h>
#include <opentelemetry/sdk/trace/samplers/always_on_factory.h>
#include <opentelemetry/sdk/trace/tracer_provider.h>
#include <opentelemetry/sdk/trace/tracer_provider_factory.h>
// end::tracing-otel-imports[]

#include <tao/json.hpp>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

static const std::string connection_string{ "couchbase://localhost" };
static const std::string username{ "Administrator" };
static const std::string password{ "password" };

// tag::metrics-namespaces[]
namespace metrics_sdk = opentelemetry::sdk::metrics;
namespace otlp = opentelemetry::exporter::otlp;
// end::metrics-namespaces[]

// tag::tracing-namespaces[]
namespace trace_sdk = opentelemetry::sdk::trace;
namespace otlp = opentelemetry::exporter::otlp;
// end::tracing-namespaces[]

void
run_operations(const couchbase::cluster& cluster)
{
    auto collection = cluster.bucket("travel-sample").scope("inventory").collection("hotel");
    for (int i = 0; i < 100; ++i) {
        auto [err, res] = collection.get("hotel_10025").get();
        if (err) {
            std::cerr << "Unable to get the document: " << err.message() << "\n";
        }
    }
    auto [err, res] = cluster.query("SELECT 1 AS one", {}).get();
    if (err) {
        std::cerr << "Unable to run the query: " << err.message() << "\n";
    }
}

void
metrics_logging()
{
    // tag::metrics-configure[]
    // The SDK logs its reports once the application has set up a logger.
    couchbase::logger::initialize_console_logger();
    couchbase::logger::set_level(couchbase::logger::log_level::info);

    auto options = couchbase::cluster_options(username, password);
    options.metrics().emit_interval(std::chrono::seconds{ 30 });

    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    // end::metrics-configure[]
    if (err) {
        std::cerr << "Unable to connect to the cluster: " << err.message() << "\n";
        return;
    }
    run_operations(cluster);
    cluster.close().get();
}

void
tracing_logging()
{
    // tag::tracing-configure[]
    // The SDK logs its reports once the application has set up a logger.
    couchbase::logger::initialize_console_logger();
    couchbase::logger::set_level(couchbase::logger::log_level::warn);

    auto options = couchbase::cluster_options(username, password);
    options.tracing()
      .threshold_emit_interval(std::chrono::minutes{ 1 })
      .key_value_threshold(std::chrono::seconds{ 2 });

    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    // end::tracing-configure[]
    if (err) {
        std::cerr << "Unable to connect to the cluster: " << err.message() << "\n";
        return;
    }
    run_operations(cluster);
    cluster.close().get();
}

void
orphan_logging()
{
    // tag::orphan-configure[]
    // The SDK logs its reports once the application has set up a logger.
    couchbase::logger::initialize_console_logger();
    couchbase::logger::set_level(couchbase::logger::log_level::warn);

    auto options = couchbase::cluster_options(username, password);
    options.tracing()
      .orphaned_emit_interval(std::chrono::seconds{ 30 })
      .orphaned_sample_size(10);

    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    // end::orphan-configure[]
    if (err) {
        std::cerr << "Unable to connect to the cluster: " << err.message() << "\n";
        return;
    }
    run_operations(cluster);
    cluster.close().get();
}

void
metrics_otel()
{
    // tag::metrics-otel-exporter[]
    otlp::OtlpHttpMetricExporterOptions exporter_options;
    exporter_options.url = "http://localhost:4318/v1/metrics";
    auto exporter = otlp::OtlpHttpMetricExporterFactory::Create(exporter_options);

    metrics_sdk::PeriodicExportingMetricReaderOptions reader_options;
    reader_options.export_interval_millis = std::chrono::seconds{ 5 };
    reader_options.export_timeout_millis = std::chrono::seconds{ 1 };
    auto reader = metrics_sdk::PeriodicExportingMetricReaderFactory::Create(std::move(exporter), reader_options);
    // end::metrics-otel-exporter[]

    // tag::metrics-otel-view[]
    // Boundaries in seconds, from 100 microseconds to 10 seconds.
    auto histogram = std::make_shared<metrics_sdk::HistogramAggregationConfig>();
    histogram->boundaries_ = { 0.0001, 0.00025, 0.0005, 0.001, 0.0025, 0.005, 0.01, 0.1, 1.0, 10.0 };

    auto views = metrics_sdk::ViewRegistryFactory::Create();
    views->AddView(
      metrics_sdk::InstrumentSelectorFactory::Create(
        metrics_sdk::InstrumentType::kHistogram, "db.client.operation.duration", "s"),
      metrics_sdk::MeterSelectorFactory::Create("", "", ""),
      metrics_sdk::ViewFactory::Create("", "", metrics_sdk::AggregationType::kHistogram, histogram));
    // end::metrics-otel-view[]

    // tag::metrics-otel-provider[]
    auto resource = opentelemetry::sdk::resource::Resource::Create({ { "service.name", "inventory-service" } });

    auto context = metrics_sdk::MeterContextFactory::Create(std::move(views), resource);
    context->AddMetricReader(std::move(reader));
    std::shared_ptr<metrics_sdk::MeterProvider> meter_provider =
      metrics_sdk::MeterProviderFactory::Create(std::move(context));
    // end::metrics-otel-provider[]

    // tag::metrics-otel-connect[]
    auto options = couchbase::cluster_options(username, password);
    options.metrics().meter(
      std::make_shared<couchbase::metrics::otel_meter>(meter_provider->GetMeter("inventory-service")));

    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    // end::metrics-otel-connect[]
    if (err) {
        std::cerr << "Unable to connect to the cluster: " << err.message() << "\n";
        return;
    }

    // tag::metrics-otel-operations[]
    auto collection = cluster.bucket("travel-sample").scope("inventory").collection("hotel");
    for (int i = 0; i < 100; ++i) {
        auto [get_err, res] = collection.get("hotel_10025").get();
        if (get_err) {
            std::cerr << "Unable to get the document: " << get_err.message() << "\n";
        }
    }
    // end::metrics-otel-operations[]

    // tag::metrics-otel-flush[]
    cluster.close().get();
    meter_provider->ForceFlush();
    meter_provider->Shutdown();
    // end::metrics-otel-flush[]
}

void
tracing_otel()
{
    // tag::tracing-otel-provider[]
    otlp::OtlpHttpExporterOptions exporter_options;
    exporter_options.url = "http://localhost:4318/v1/traces";
    auto exporter = otlp::OtlpHttpExporterFactory::Create(exporter_options);

    auto processor =
      trace_sdk::BatchSpanProcessorFactory::Create(std::move(exporter), trace_sdk::BatchSpanProcessorOptions{});
    auto resource = opentelemetry::sdk::resource::Resource::Create({ { "service.name", "inventory-service" } });
    auto sampler = trace_sdk::AlwaysOnSamplerFactory::Create();

    std::shared_ptr<trace_sdk::TracerProvider> tracer_provider =
      trace_sdk::TracerProviderFactory::Create(std::move(processor), resource, std::move(sampler));
    // end::tracing-otel-provider[]

    // tag::tracing-otel-connect[]
    auto tracer = tracer_provider->GetTracer("inventory-service");

    auto options = couchbase::cluster_options(username, password);
    options.tracing().tracer(std::make_shared<couchbase::tracing::otel_request_tracer>(tracer));

    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    // end::tracing-otel-connect[]
    if (err) {
        std::cerr << "Unable to connect to the cluster: " << err.message() << "\n";
        return;
    }

    {
        // tag::tracing-otel-parent[]
        auto collection = cluster.bucket("travel-sample").scope("inventory").collection("hotel");

        auto span = tracer->StartSpan("read-hotel");
        auto parent = std::make_shared<couchbase::tracing::otel_request_span>(span);

        auto [get_err, res] =
          collection.get("hotel_10025", couchbase::get_options().parent_span(parent)).get();

        span->End();
        // end::tracing-otel-parent[]
        if (get_err) {
            std::cerr << "Unable to get the document: " << get_err.message() << "\n";
        }
    }

    // tag::tracing-otel-flush[]
    cluster.close().get();
    tracer_provider->ForceFlush();
    tracer_provider->Shutdown();
    // end::tracing-otel-flush[]
}

int
main()
{
    metrics_logging();
    tracing_logging();
    orphan_logging();
    metrics_otel();
    tracing_otel();
    return 0;
}
