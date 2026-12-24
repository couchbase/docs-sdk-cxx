#include <couchbase/codec/raw_json_transcoder.hxx>

// #tag::imports[]
#include <couchbase/cluster.hxx>
#include <couchbase/codec/tao_json_serializer.hxx>

#include <fmt/format.h>
#include <tao/json/value.hpp>

#include <couchbase/fmt/cas.hxx>
#include <couchbase/fmt/error.hxx>

#include <iostream>
// #end::imports[]

static constexpr auto connection_string{ "couchbase://127.0.0.1" };
static constexpr auto username{ "Administrator" };
static constexpr auto password{ "password" };
static constexpr auto bucket_name{ "travel-sample" };
static constexpr auto scope_name{ "inventory" };
static constexpr auto collection_name{ "hotel" };

auto
main() -> int
{
    // #tag::cluster[]
    auto options = couchbase::cluster_options(username, password);
    options.apply_profile("wan_development");
    auto [connect_err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    if (connect_err) {
        fmt::println("Unable to connect to the cluster: {}", connect_err);
        return 1;
    }
    auto bucket = cluster.bucket(bucket_name);
    auto collection = bucket.scope(scope_name).collection(collection_name);

    // #end::cluster[]

    {
        // #tag::get[]
        auto [err, result] = collection
                               .lookup_in(
                                 "hotel_1368",
                                 couchbase::lookup_in_specs{
                                   couchbase::lookup_in_specs::get("country"),
                                 }
                               )
                               .get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            auto country = result.template content_as<std::string>(0);
            fmt::println("Country: {}", country);
        }

        // #end::get[]
    }

    {
        // #tag::get-callback[]
        collection.lookup_in(
          "hotel_1368",
          couchbase::lookup_in_specs{
            couchbase::lookup_in_specs::get("country"),
          },
          {},
          [](auto err, auto result) {
              if (err) {
                  fmt::println("Error: {}", err);
              } else {
                  auto country = result.template content_as<std::string>(0);
                  fmt::println("Country: {}", country);
              }
          }
        );

        // #end::get-callback[]
    }

    {
        // #tag::exists[]
        auto [err, result] = collection
                               .lookup_in(
                                 "hotel_1368",
                                 couchbase::lookup_in_specs{
                                   couchbase::lookup_in_specs::exists("geo.does_not_exist"),
                                 }
                               )
                               .get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            fmt::println("Does the field exist? {}", result.exists(0));
        }
        // #end::exists[]
    }

    {
        // #tag::combine[]
        auto [err, result] = collection
                               .lookup_in(
                                 "hotel_1368",
                                 couchbase::lookup_in_specs{
                                   couchbase::lookup_in_specs::get("country"),
                                   couchbase::lookup_in_specs::exists("geo.does_not_exist"),
                                 }
                               )
                               .get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            fmt::println("Country: {}, Exists: {}", result.content_as<std::string>(0), result.exists(1));
        }
        // #end::combine[]
    }

    {
        // #tag::upsert[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::upsert("email", "hotel1368@example.com"),
                                 }
                               )
                               .get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            fmt::println("Success! (CAS: {})", result.cas());
        }
        // #end::upsert[]
    }

    {
        // #tag::insert[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::insert("email", "hotel1368@example.com"),
                                 }
                               )
                               .get();
        if (err.ec() == couchbase::errc::key_value::path_exists) {
            fmt::println("Error, path already exists");
        } else if (err) {
            fmt::println("Error: {}", err);
        } else {
            fmt::println("Unexpected success...");
        }
        // #end::insert[]
    }

    {
        // #tag::mutation-combine[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::remove("fax"),
                                   couchbase::mutate_in_specs::replace("email", "hotel1368@example.com"),
                                 }
                               )
                               .get();

        // Note: for brevity, checking the result will be skipped in subsequent examples, but
        // obviously is necessary in a production application. #end::mutation-combine[]
    }

    {
        // #tag::array-append[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::array_append("public_likes", "Mike Rutherford"),
                                 }
                               )
                               .get();

        // public_likes is now ["Georgette Rutherford V", ..., "Laila Ernser", "Mike Rutherford"]
        // #end::array-append[]
    }

    {
        // #tag::array-prepend[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::array_prepend("public_likes", "John Smith"),
                                 }
                               )
                               .get();
        // public_likes is now ["John Smith", "Georgette Rutherford V", ...]
        // #end::array-prepend[]
    }

    {
        // #tag::array-create[]
        auto [err1, result1] = collection.upsert("my_array", tao::json::empty_array).get();

        auto [err2, result2] = collection
                                 .mutate_in(
                                   "my_array",
                                   couchbase::mutate_in_specs{
                                     couchbase::mutate_in_specs::array_append("", "some element"),
                                   }
                                 )
                                 .get();
        // the document my_array is now ["some element"]
        // #end::array-create[]
    }

    {
        // #tag::array-upsert[]
        auto [err, result] = collection
                               .mutate_in(
                                 "some_doc",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::array_append("some.array", "hello world").create_path(),
                                 }
                               )
                               .get();
        // #end::array-upsert[]
    }

    {
        // #tag::array-unique[]
        auto [err1, result1] =
          collection
            .mutate_in("hotel_1368", couchbase::mutate_in_specs{ couchbase::mutate_in_specs::array_add_unique("public_likes", std::string{ "Terry Smith" }) })
            .get();

        // Just for demo, a production app should check the result properly
        assert(!err1);

        auto [err2, result2] = collection
                                 .mutate_in(
                                   "hotel_1368",
                                   couchbase::mutate_in_specs{
                                     couchbase::mutate_in_specs::array_add_unique("public_likes", std::string{ "Terry Smith" }),
                                   }
                                 )
                                 .get();
        if (err2.ec() == couchbase::errc::key_value::path_exists) {
            fmt::println("Error, path already exists");
        } else if (err2) {
            fmt::println("Error: {}", err2);
        } else {
            fmt::println("Unexpected success...");
        }
        // #end::array-unique[]

        // Just resetting the array...
        std::vector<tao::json::value> arr = {
            "Georgette Rutherford V",
            "Ms. Devante Bruen",
            "Anderson Schmidt",
            "Mr. Kareem Harvey",
            "Tessie Shields",
            "Floyd Bradtke III",
            "Maurice McDermott",
            "Michel Franecki",
            "Laila Ernser",
        };
        tao::json::value arr_json{};
        arr_json.set_array(arr);

        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::upsert("public_likes", arr_json),
                                 }
                               )
                               .get();
    }

    {
        std::string content = "{\"foo\": {\"bar\": [10, 20]}}";
        auto [err0, result0] = collection.upsert<couchbase::codec::raw_json_transcoder>("some_doc", content).get();

        // #tag::array-insert[]
        auto [err, result] = collection
                               .mutate_in(
                                 "some_doc",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::array_insert("foo.bar[1]", "cruel"),
                                 }
                               )
                               .get();
        // #end::array-insert[]
    }

    {
        // #tag::array-replace[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::replace("public_likes[0]", "Mike Rutherford"),
                                 }
                               )
                               .get();
        // #end::array-replace[]
    }

    {
        // #tag::counter-inc[]
        auto [err, result] = collection
                               .mutate_in(
                                 "some_doc",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::increment("logins", 1),
                                 }
                               )
                               .get();

        if (err) {
            fmt::println("Error: {}", err);
        } else {
            auto count = result.content_as<std::int32_t>(0);
            fmt::println("After increment, counter is {}", count);
        }
        // #end::counter-inc[]
    }

    {
        // #tag::counter-dec[]
        auto [err1, result1] = collection.upsert("player432", tao::json::value{ { "gold", 1000 } }).get();
        assert(!err1);

        auto [err2, result2] = collection
                                 .mutate_in(
                                   "player432",
                                   couchbase::mutate_in_specs{
                                     couchbase::mutate_in_specs::decrement("gold", 150),
                                   }
                                 )
                                 .get();

        if (err2) {
            fmt::println("Error: {}", err2);
        } else {
            auto count = result2.content_as<std::int32_t>(0);
            fmt::println("After decrement, counter is {}", count);
        }
        // #end::counter-dec[]
    }

    {
        // #tag::create-path[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::upsert(
                                     "level_0.level_1.foo.bar.phone",
                                     tao::json::value{
                                       { "num", "311-555-0101" },
                                       { "ext", 16 },
                                     }
                                   )
                                     .create_path(),
                                 }
                               )
                               .get();
        // #end::create-path[]
    }

    {
        // #tag::concurrent[]
        auto future1 = collection.mutate_in(
          "hotel_1368",
          couchbase::mutate_in_specs{
            couchbase::mutate_in_specs::array_append("public_likes", "Ann Smith"),
          }
        );
        auto future2 = collection.mutate_in(
          "hotel_1368",
          couchbase::mutate_in_specs{
            couchbase::mutate_in_specs::array_append(
              "reviews",
              tao::json::value{
                { "author", "Nedra Cronin" },
                { "content", "Very nice hotel" },
              }
            ),
          }
        );

        future1.get();
        future2.get();
        // #end::concurrent[]
    }

    {
        // #tag::cas[]
        auto [err1, result1] = collection.get("player432").get();

        assert(!err1);

        auto [err2, result2] = collection
                                 .mutate_in(
                                   "player432",
                                   couchbase::mutate_in_specs{
                                     couchbase::mutate_in_specs::decrement("gold", 150),
                                   },
                                   couchbase::mutate_in_options().cas(result1.cas())
                                 )
                                 .get();
        // #end::cas[]
    }

    {
        // #tag::durability[]
        auto [err, result] = collection
                               .mutate_in(
                                 "key",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::insert("name", "andy"),
                                 },
                                 couchbase::mutate_in_options().durability(couchbase::persist_to::one, couchbase::replicate_to::one)
                               )
                               .get();
        // #end::durability[]
    }

    {
        // #tag::sync-durability[]
        auto [err, result] = collection
                               .mutate_in(
                                 "key",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::insert("name", "andy"),
                                 },
                                 couchbase::mutate_in_options().durability(couchbase::durability_level::majority)
                               )
                               .get();
        // #end::sync-durability[]
    }

    {
        // #tag::any-replica[]
        auto [err, result] = collection
                .lookup_in_any_replica(
                        "hotel_1368",
                        couchbase::lookup_in_specs{
                                couchbase::lookup_in_specs::get("country"),
                        }
                )
                .get();

        if (err) {
            fmt::println("Err: {}", err);
        } else {
            auto country = result.template content_as<std::string>(0);
            auto is_replica = result.is_replica();
            fmt::println("Country: {} Is replica: {}", country, is_replica);
        }
        // #end::any-replica[]
    }

    {
        // #tag::all-replicas[]
        auto [err, result] = collection
                .lookup_in_all_replicas(
                        "hotel_1368",
                        couchbase::lookup_in_specs{
                                couchbase::lookup_in_specs::get("country"),
                        }
                )
                .get();

        if (err) {
            fmt::println("Err: {}", err);
        } else {
            for (const auto& replica : result) {
                auto country = replica.template content_as<std::string>(0);
                auto is_replica = replica.is_replica();
                fmt::println("Country: {} Is replica: {}", country, is_replica);
            }
        }
        // #end::all-replicas[]


    }

    {
        // #tag::xattr-write[]
        auto [err, result] = collection
                               .mutate_in(
                                 "hotel_1368",
                                 couchbase::mutate_in_specs{
                                   couchbase::mutate_in_specs::upsert("audit.reviewed_by", "jsmith")
                                     .xattr()
                                     .create_path(),
                                 }
                               )
                               .get();
        if (err) {
            fmt::println("Error: {}", err);
        }
        // #end::xattr-write[]
    }

    {
        // #tag::xattr-read[]
        auto [err, result] = collection
                               .lookup_in(
                                 "hotel_1368",
                                 couchbase::lookup_in_specs{
                                   couchbase::lookup_in_specs::get("audit.reviewed_by").xattr(),
                                 }
                               )
                               .get();
        if (err) {
            fmt::println("Error: {}", err);
        } else {
            auto reviewer = result.content_as<std::string>(0);
            fmt::println("Reviewed by: {}", reviewer); // "jsmith"
        }
        // #end::xattr-read[]
    }

    cluster.close().get();
    return 0;
}
