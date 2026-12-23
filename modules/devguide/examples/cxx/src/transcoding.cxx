// tag::imports[]
#include <couchbase/cluster.hxx>
#include <couchbase/codec/codec_flags.hxx>
#include <couchbase/codec/raw_binary_transcoder.hxx>
#include <couchbase/codec/raw_json_transcoder.hxx>
#include <couchbase/codec/raw_string_transcoder.hxx>
#include <couchbase/codec/tao_json_serializer.hxx>

#include <fmt/format.h>
#include <tao/json.hpp>

#include <couchbase/fmt/error.hxx>

#include <cstddef>
#include <exception>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>
// end::imports[]

static constexpr auto connection_string{ "couchbase://127.0.0.1" };
static constexpr auto username{ "Administrator" };
static constexpr auto password{ "password" };
static constexpr auto bucket_name{ "default" };
static constexpr auto scope_name{ couchbase::scope::default_name };
static constexpr auto collection_name{ couchbase::collection::default_name };

// tag::user-type[]
struct user {
    std::string name;
    int age{};
};

template<>
struct tao::json::traits<user> {
    template<template<typename...> class Traits>
    static void assign(tao::json::basic_value<Traits>& v, const user& u)
    {
        v = { { "name", u.name }, { "age", u.age } };
    }

    template<template<typename...> class Traits>
    static auto as(const tao::json::basic_value<Traits>& v) -> user
    {
        return { v.at("name").template as<std::string>(), v.at("age").template as<int>() };
    }
};
// end::user-type[]

// tag::serializer[]
#include <nlohmann/json.hpp>

struct nlohmann_serializer {
    using document_type = nlohmann::json;

    template<typename Document>
    static auto serialize(const Document& document) -> couchbase::codec::binary
    {
        try {
            auto json = nlohmann::json(document).dump();
            auto* bytes = reinterpret_cast<const std::byte*>(json.data());
            return { bytes, bytes + json.size() };
        } catch (const nlohmann::json::exception& e) {
            throw std::system_error(couchbase::errc::common::encoding_failure, e.what());
        }
    }

    template<typename Document>
    static auto deserialize(const couchbase::codec::binary& data) -> Document
    {
        try {
            auto* chars = reinterpret_cast<const char*>(data.data());
            return nlohmann::json::parse(chars, chars + data.size()).template get<Document>();
        } catch (const nlohmann::json::exception& e) {
            throw std::system_error(couchbase::errc::common::decoding_failure, e.what());
        }
    }
};

template<>
struct couchbase::codec::is_serializer<nlohmann_serializer> : public std::true_type {
};

using nlohmann_transcoder = couchbase::codec::json_transcoder<nlohmann_serializer>;

template<>
struct couchbase::codec::is_transcoder<nlohmann_transcoder> : public std::true_type {
};
// end::serializer[]

// tag::csv-type[]
struct ledger_entry {
    std::string date;
    std::string account;
    int amount{};
};

using ledger = std::vector<ledger_entry>;
// end::csv-type[]

// tag::csv-transcoder[]
static const std::string csv_header{ "Date,Account,Amount" };

struct csv_transcoder {
    using document_type = ledger;

    static auto encode(const ledger& entries) -> couchbase::codec::encoded_value
    {
        std::string csv{ csv_header + "\n" };
        for (const auto& entry : entries) {
            csv += fmt::format("{},{},{}\n", entry.date, entry.account, entry.amount);
        }
        auto* bytes = reinterpret_cast<const std::byte*>(csv.data());
        return {
            { bytes, bytes + csv.size() },
            couchbase::codec::codec_flags::binary_common_flags,
        };
    }

    static auto decode(const couchbase::codec::encoded_value& encoded) -> ledger
    {
        if (!couchbase::codec::codec_flags::has_common_flags(
              encoded.flags, couchbase::codec::codec_flags::binary_common_flags
            )) {
            throw std::system_error(
              couchbase::errc::common::decoding_failure,
              "csv_transcoder expects document to have binary common flags"
            );
        }

        std::istringstream csv{ std::string{ reinterpret_cast<const char*>(encoded.data.data()),
                                             encoded.data.size() } };
        ledger entries;
        std::string line;
        std::getline(csv, line);
        if (line != csv_header) {
            throw std::system_error(
              couchbase::errc::common::decoding_failure, "csv_transcoder expects a ledger header"
            );
        }
        while (std::getline(csv, line)) {
            std::istringstream fields{ line };
            std::string date;
            std::string account;
            std::string amount;
            std::getline(fields, date, ',');
            std::getline(fields, account, ',');
            std::getline(fields, amount, ',');
            try {
                entries.push_back({ date, account, std::stoi(amount) });
            } catch (const std::logic_error&) {
                throw std::system_error(
                  couchbase::errc::common::decoding_failure, "csv_transcoder expects a whole number"
                );
            }
        }
        return entries;
    }
};

template<>
struct couchbase::codec::is_transcoder<csv_transcoder> : public std::true_type {
};
// end::csv-transcoder[]

// tag::flags-transcoder[]
struct passthrough_transcoder {
    using document_type = couchbase::codec::encoded_value;

    static auto decode(const couchbase::codec::encoded_value& encoded) -> document_type
    {
        return encoded;
    }
};

template<>
struct couchbase::codec::is_transcoder<passthrough_transcoder> : public std::true_type {
};
// end::flags-transcoder[]

auto
main() -> int
{
    auto options = couchbase::cluster_options(username, password);
    auto [connect_err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    if (connect_err) {
        fmt::println("Unable to connect to the cluster: {}", connect_err);
        return 1;
    }
    auto collection = cluster.bucket(bucket_name).scope(scope_name).collection(collection_name);

    {
        // tag::default[]
        auto [upsert_err, upsert_res] = collection.upsert("user-1", user{ "Ada", 36 }).get();
        if (upsert_err) {
            fmt::println("Error: {}", upsert_err);
        }

        auto [get_err, get_res] = collection.get("user-1").get();
        if (get_err) {
            fmt::println("Error: {}", get_err);
        } else {
            auto ada = get_res.content_as<user>();
            fmt::println("{} is {}", ada.name, ada.age);
        }
        // end::default[]
    }

    {
        // tag::raw-json[]
        std::string json{ R"({"name":"Ada","age":36})" };

        auto [upsert_err, upsert_res] =
          collection.upsert<couchbase::codec::raw_json_transcoder>("raw-json", json).get();
        if (upsert_err) {
            fmt::println("Error: {}", upsert_err);
        }

        auto [get_err, get_res] = collection.get("raw-json").get();
        if (get_err) {
            fmt::println("Error: {}", get_err);
        } else {
            auto content = get_res.content_as<std::string, couchbase::codec::raw_json_transcoder>();
            fmt::println("{}", content);
        }
        // end::raw-json[]
    }

    {
        // tag::raw-string[]
        std::string text{ "Hello, World!" };

        auto [upsert_err, upsert_res] =
          collection.upsert<couchbase::codec::raw_string_transcoder>("raw-string", text).get();
        if (upsert_err) {
            fmt::println("Error: {}", upsert_err);
        }

        auto [get_err, get_res] = collection.get("raw-string").get();
        if (get_err) {
            fmt::println("Error: {}", get_err);
        } else {
            auto content = get_res.content_as<couchbase::codec::raw_string_transcoder>();
            fmt::println("{}", content);
        }
        // end::raw-string[]
    }

    {
        // tag::raw-binary[]
        std::vector<std::byte> bytes{
            std::byte{ 0xCA }, std::byte{ 0xFE }, std::byte{ 0xF0 }, std::byte{ 0x0D }
        };

        auto [upsert_err, upsert_res] =
          collection.upsert<couchbase::codec::raw_binary_transcoder>("raw-binary", bytes).get();
        if (upsert_err) {
            fmt::println("Error: {}", upsert_err);
        }

        auto [get_err, get_res] = collection.get("raw-binary").get();
        if (get_err) {
            fmt::println("Error: {}", get_err);
        } else {
            auto content = get_res.content_as<couchbase::codec::raw_binary_transcoder>();
            fmt::println("Read {} bytes", content.size());
        }
        // end::raw-binary[]
    }

    {
        // tag::errors[]
        auto [err, res] = collection.get("raw-binary").get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            try {
                auto content = res.content_as<couchbase::codec::raw_string_transcoder>();
                fmt::println("{}", content);
            } catch (const std::system_error& e) {
                if (e.code() == couchbase::errc::common::decoding_failure) {
                    fmt::println("Unable to decode the document: {}", e.what());
                } else {
                    fmt::println("Error: {}", e.what());
                }
            } catch (const std::exception& e) {
                fmt::println("Error: {}", e.what());
            }
        }
        // end::errors[]
    }

    {
        // tag::serializer-use[]
        nlohmann::json content{ { "name", "Ada" }, { "age", 36 } };

        auto [upsert_err, upsert_res] =
          collection.upsert<nlohmann_transcoder>("nlohmann", content).get();
        if (upsert_err) {
            fmt::println("Error: {}", upsert_err);
        }

        auto [get_err, get_res] = collection.get("nlohmann").get();
        if (get_err) {
            fmt::println("Error: {}", get_err);
        } else {
            auto document = get_res.content_as<nlohmann::json, nlohmann_transcoder>();
            fmt::println("{}", document.dump());
        }
        // end::serializer-use[]
    }

    {
        // tag::serializer-query[]
        auto [err, res] = cluster.query(R"(SELECT "Ada" AS name, 36 AS age)", {}).get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            for (const auto& row : res.rows_as<nlohmann_serializer>()) {
                fmt::println("{}", row.dump());
            }
        }
        // end::serializer-query[]
    }

    {
        // tag::csv-use[]
        ledger entries{
            { "2024-08-30", "Cash", 1500 },
            { "2024-08-31", "Expenses", -1000 },
        };

        auto [upsert_err, upsert_res] = collection.upsert<csv_transcoder>("ledger", entries).get();
        if (upsert_err) {
            fmt::println("Error: {}", upsert_err);
        }

        auto [get_err, get_res] = collection.get("ledger").get();
        if (get_err) {
            fmt::println("Error: {}", get_err);
        } else {
            for (const auto& entry : get_res.content_as<csv_transcoder>()) {
                fmt::println("{}: {} {}", entry.date, entry.account, entry.amount);
            }
        }
        // end::csv-use[]
    }

    {
        // tag::flags-use[]
        auto [err, res] = collection.get("ledger").get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            auto [data, flags] = res.content_as<passthrough_transcoder>();
            fmt::println("{} bytes, flags: {:#010x}", data.size(), flags);
        }
        // end::flags-use[]
    }

    cluster.close().get();
    return 0;
}
