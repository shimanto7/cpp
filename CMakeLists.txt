cmake_minimum_required(VERSION 3.16)
project(robinhood_agent CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler flags
add_compile_options(-Wall -Wextra -O2)

# ---- Dependencies -------------------------------------------------------

find_package(CURL REQUIRED)

# nlohmann/json — try installed package first, else fetch it
find_package(nlohmann_json 3.10 QUIET)
if (NOT nlohmann_json_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

find_package(Threads REQUIRED)

# ---- Sources ------------------------------------------------------------

set(SOURCES
    src/config.cpp
    src/http_client.cpp
    src/robinhood_api.cpp
    src/account.cpp
    src/market_data.cpp
    src/order_manager.cpp
    src/risk_manager.cpp
    src/strategies/moving_average_strategy.cpp
    src/strategies/rsi_strategy.cpp
    src/decision_engine.cpp
    src/agent_core.cpp
    src/monitor.cpp
    src/main.cpp
)

# ---- Executable ---------------------------------------------------------

add_executable(robinhood_agent ${SOURCES})

target_include_directories(robinhood_agent PRIVATE include)

target_link_libraries(robinhood_agent
    PRIVATE
    CURL::libcurl
    nlohmann_json::nlohmann_json
    Threads::Threads
)

# ---- Install config directory -------------------------------------------

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/config)
configure_file(
    ${CMAKE_SOURCE_DIR}/config/agent_config.json.example
    ${CMAKE_BINARY_DIR}/config/agent_config.json.example
    COPYONLY
)

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "CURL: ${CURL_VERSION_STRING}")
