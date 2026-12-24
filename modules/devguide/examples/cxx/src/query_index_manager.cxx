#include <couchbase/cluster.hxx>
#include <couchbase/error_codes.hxx>

#include <fmt/format.h>

#include <couchbase/fmt/error.hxx>

#include <chrono>

auto
main() -> int
{
    // #tag::creating-index-mgr[]
    auto options = couchbase::cluster_options("Administrator", "password");
    auto [connect_err, cluster] =
      couchbase::cluster::connect("couchbase://localhost", options).get();
    if (connect_err) {
        fmt::println("Unable to connect to the cluster: {}", connect_err);
        return 1;
    }

    auto collection = cluster.bucket("travel-sample").scope("tenant_agent_01").collection("users");
    auto index_manager = collection.query_indexes();
    // #end::creating-index-mgr[]

    {
        fmt::println("primary");
        // #tag::primary[]
        auto options = couchbase::create_primary_query_index_options()
                         // Set this if you wish to use a custom name
                         // .index_name("custom_name")
                         .ignore_if_exists(true);

        auto err = index_manager.create_primary_index(options).get();
        if (err) {
            fmt::println("Error creating primary index: {}", err);
        }
        // #end::primary[]
    }

    {
        fmt::println("secondary");
        // #tag::secondary[]
        auto err =
          index_manager.create_index("tenant_agent_01_users_email", { "preferred_email" }, {}).get();
        if (err.ec() == couchbase::errc::common::index_exists) {
            fmt::println("Index already exists");
        } else if (err) {
            fmt::println("Error creating index: {}", err);
        }
        // #end::secondary[]
    }

    {
        fmt::println("defer-indexes");
        // #tag::defer-indexes[]
        // Create a deferred index
        auto err = index_manager
                     .create_index(
                       "tenant_agent_01_users_phone",
                       { "preferred_phone" },
                       couchbase::create_query_index_options().build_deferred(true)
                     )
                     .get();
        if (err.ec() == couchbase::errc::common::index_exists) {
            fmt::println("Index already exists");
        } else if (err) {
            fmt::println("Error creating index: {}", err);
        }

        // Build any deferred indexes within `travel-sample`.tenant_agent_01.users
        err = index_manager.build_deferred_indexes({}).get();
        if (err) {
            fmt::println("Error building indexes: {}", err);
        }

        // Wait up to 30 seconds for the index to come online
        err = index_manager
                .watch_indexes(
                  { "tenant_agent_01_users_phone" },
                  couchbase::watch_query_indexes_options().timeout(std::chrono::seconds(30))
                )
                .get();
        if (err) {
            fmt::println("Error waiting for the index: {}", err);
        }
        // #end::defer-indexes[]
    }

    {
        fmt::println("drop-primary-or-secondary-index");
        // #tag::drop-primary-or-secondary-index[]
        // Drop a primary index
        auto err = index_manager.drop_primary_index({}).get();
        if (err) {
            fmt::println("Error dropping primary index: {}", err);
        }

        // Drop a secondary index
        err = index_manager.drop_index("tenant_agent_01_users_email", {}).get();
        if (err) {
            fmt::println("Error dropping index: {}", err);
        }
        // #end::drop-primary-or-secondary-index[]
    }

    cluster.close().get();

    return 0;
}
