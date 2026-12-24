cmake_minimum_required(VERSION 3.17)
include(cmake/CPM.cmake)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
project(docs_cxx)

macro(define_example name)
    add_executable(${name} src/${name}.cxx)
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/private)
    target_link_libraries(
            ${name}
            ${CMAKE_THREAD_LIBS_INIT}
            fmt::fmt
            taocpp::json
            couchbase_cxx_client)
endmacro()

macro(define_otel_example name)
    define_example(${name})
    target_link_libraries(
            ${name}
            opentelemetry_metrics
            opentelemetry_trace
            opentelemetry_exporter_otlp_http
            opentelemetry_exporter_otlp_http_metric)
endmacro()

macro(define_fle_example name)
    add_executable(${name} src/${name}.cxx)
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/private)
    target_link_libraries(
            ${name}
            ${CMAKE_THREAD_LIBS_INIT}
            fmt::fmt
            taocpp::json
            couchbase_cxx_encryption
            couchbase_cxx_client)
endmacro()

cpmaddpackage(
        NAME
        fmt
        GIT_TAG
        11.2.0
        VERSION
        11.2.0
        GITHUB_REPOSITORY
        "fmtlib/fmt"
        EXCLUDE_FROM_ALL ON
        OPTIONS
        "FMT_INSTALL OFF"
        "FMT_UNICODE OFF"
        "FMT_DOC OFF"
        "BUILD_SHARED_LIBS OFF"
        "CMAKE_C_VISIBILITY_PRESET hidden"
        "CMAKE_CXX_VISIBILITY_PRESET hidden"
        "CMAKE_POSITION_INDEPENDENT_CODE ON"
)

cpmaddpackage(
        NAME
        couchbase_cxx_client
        GIT_TAG
        main
        VERSION
        1.2.0
        GITHUB_REPOSITORY
        "couchbase/couchbase-cxx-client"
        OPTIONS
        "COUCHBASE_CXX_CLIENT_EMBED_MOZILLA_CA_BUNDLE OFF"
        "COUCHBASE_CXX_CLIENT_STATIC_BORINGSSL ON"
        "COUCHBASE_CXX_CLIENT_BUILD_OPENTELEMETRY ON"
        "COUCHBASE_CXX_CLIENT_INSTALL ON"
        "COUCHBASE_CXX_CLIENT_BUILD_SHARED ON"
        "COUCHBASE_CXX_CLIENT_BUILD_STATIC OFF")

cpmaddpackage(
        NAME
        couchbase_cxx_encryption
        GIT_TAG
        1.0.0
        VERSION
        1.0.0
        GITHUB_REPOSITORY
        "couchbase/couchbase-cxx-encryption"
        OPTIONS
        "COUCHBASE_CXX_ENCRYPTION_INSTALL ON")

cpmaddpackage(
        NAME
        nlohmann_json
        GIT_TAG
        v3.12.0
        VERSION
        3.12.0
        GITHUB_REPOSITORY
        "nlohmann/json"
        EXCLUDE_FROM_ALL ON)

file(GLOB_RECURSE SOURCES "${PROJECT_SOURCE_DIR}/src/*.cxx")

define_example(minimal)
define_example(kv_operations)
define_example(subdocument)
define_example(queries)
define_example(query_index_manager)
define_example(client_settings)
define_example(transactions)
define_example(data_model)
define_example(transcoding)
target_link_libraries(transcoding nlohmann_json::nlohmann_json)
define_fle_example(field_level_encryption)
define_otel_example(observability)
