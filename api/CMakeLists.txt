# Only the opt-in HTTP target needs these single-header dependencies.
set(deps "${CMAKE_CURRENT_BINARY_DIR}/include")
function(riskforge_header path url digest)
    get_filename_component(dir "${deps}/${path}" DIRECTORY)
    file(MAKE_DIRECTORY "${dir}")
    file(DOWNLOAD "${url}" "${deps}/${path}"
         EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON TIMEOUT 90)
endfunction()

# cpp-httplib v0.73.0 and nlohmann/json v3.12.0 (MIT).
riskforge_header(httplib.h
    "https://raw.githubusercontent.com/yhirose/cpp-httplib/ed77289bd395e72632b1b6870521cce2a590ad41/httplib.h"
    e319edbd4013038d77ed4ed682f82f9c143a656da5cd06cd7546495da76a6363)
riskforge_header(nlohmann/json.hpp
    "https://raw.githubusercontent.com/nlohmann/json/55f93686c01528224f448c19128836e7df245f72/single_include/nlohmann/json.hpp"
    aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63)

find_package(Threads REQUIRED)
add_library(riskforge_adapter STATIC Prices.cpp Service.cpp)
target_include_directories(riskforge_adapter SYSTEM PUBLIC "${deps}")
target_include_directories(riskforge_adapter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(riskforge_adapter PUBLIC qre)

if(QRE_BUILD_TESTS)
    target_sources(qre_tests PRIVATE tests/test_prices.cpp)
    target_link_libraries(qre_tests PRIVATE riskforge_adapter)
endif()

add_executable(riskforge_api main.cpp)
target_link_libraries(riskforge_api PRIVATE riskforge_adapter Threads::Threads)
if(WIN32)
    target_compile_definitions(riskforge_api PRIVATE _WIN32_WINNT=0x0A00 NOMINMAX)
    target_link_libraries(riskforge_api PRIVATE ws2_32)
endif()
if(MSVC)
    target_compile_options(riskforge_api PRIVATE /bigobj)
endif()

if(QRE_BUILD_TESTS)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME RiskForge.Http
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_http.py"
                "$<TARGET_FILE:riskforge_api>")
    add_test(NAME RiskForge.Staging
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_staging.py"
                "$<TARGET_FILE:riskforge_api>")
    set_tests_properties(RiskForge.Http RiskForge.Staging PROPERTIES TIMEOUT 90)
endif()
