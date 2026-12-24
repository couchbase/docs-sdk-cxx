// #tag::connection_lifecycle[]
#include <couchbase/cluster.hxx>
#include <fmt/format.h>

#include <couchbase/fmt/error.hxx>

#include <iostream>

int
main(int argc, const char* argv[])
{
    if (argc != 4) {
        fmt::println("USAGE: ./start_using couchbase://127.0.0.1 Administrator password");
        return 1;
    }

    std::string connection_string{ argv[1] }; // "couchbase://127.0.0.1"
    std::string username{ argv[2] };          // "Administrator"
    std::string password{ argv[3] };          // "password"
    std::string bucket_name{ "travel-sample" };

    auto options = couchbase::cluster_options(username, password);
    // customize through the 'options'.
    // For example, optimize timeouts for WAN
    options.apply_profile("wan_development");

    // [1] connect to cluster using the given connection string and the options
    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    if (err) {
        fmt::println("Unable to connect to the cluster: {}", err);
        return 1;
    }

    // get a bucket reference
    auto bucket = cluster.bucket(bucket_name);

    // get a user-defined collection reference
    auto scope = bucket.scope("tenant_agent_00");
    auto collection = scope.collection("users");

    { // your database interactions here
    }

    // close cluster connection
    cluster.close().get();
    return 0;
}
// #end::connection_lifecycle[]

void
connect_with_password()
{
    // #tag::password-auth[]
    auto options = couchbase::cluster_options("username", "password");

    auto [err, cluster] = couchbase::cluster::connect("couchbase://your-ip", options).get();
    if (err) {
        fmt::println("Unable to connect to the cluster: {}", err);
        return;
    }
    // #end::password-auth[]

    cluster.close().get();
}

void
connect_with_cluster_ca()
{
    // #tag::tls[]
    auto options = couchbase::cluster_options("username", "password");
    options.security().trust_certificate("/path/to/cluster.cert");

    auto [err, cluster] = couchbase::cluster::connect("couchbases://your-ip", options).get();
    if (err) {
        fmt::println("Unable to connect to the cluster: {}", err);
        return;
    }
    // #end::tls[]

    cluster.close().get();
}

void
connect_with_certificate()
{
    // #tag::certificate-auth[]
    auto options = couchbase::cluster_options(
      couchbase::certificate_authenticator("/path/to/client-cert.pem", "/path/to/client-key.pem"));
    // Leave this line out if a well-known CA or the Capella CA issued the cluster's certificate.
    options.security().trust_certificate("/path/to/ca-cert.pem");

    auto [err, cluster] = couchbase::cluster::connect("couchbases://your-ip", options).get();
    if (err) {
        fmt::println("Unable to connect to the cluster: {}", err);
        return;
    }
    // #end::certificate-auth[]

    cluster.close().get();
}

void
connect()
{
    std::string connection_string{ "127.0.0.1" }; // "couchbase://127.0.0.1"
    std::string username{ "Administrator" };          // "Administrator"
    std::string password{ "password" };          // "password"

    auto options = couchbase::cluster_options(username, password);
    // #tag::connect_line[]
    auto [err, cluster] = couchbase::cluster::connect(connection_string, options).get();
    // #end::connect_line[]
}

