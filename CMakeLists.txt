cmake_minimum_required(VERSION 3.16)
project(QuantRiskEngine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(qre
    src/RiskEngine.cpp
    src/PeriodReport.cpp
    src/RiskReport.cpp
    src/Backtest.cpp
    src/Date.cpp
    src/MarketData.cpp
    src/ReturnCalculator.cpp
    src/Statistics.cpp
    src/CovarianceCalculator.cpp
    src/Portfolio.cpp
    src/RiskMetrics.cpp
    src/VolatilityModels.cpp
    src/MonteCarlo.cpp
    src/ExtremeValueTheory.cpp
    src/HiddenMarkovModel.cpp
    src/StochasticVolatility.cpp)
target_include_directories(qre PUBLIC include)
if(MSVC)
    target_compile_options(qre PRIVATE /W4)
else()
    target_compile_options(qre PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

add_executable(qre_demo apps/main.cpp)
target_link_libraries(qre_demo PRIVATE qre)

option(QRE_BUILD_TESTS "Build unit tests" ON)
if(QRE_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "Skip test dependency installation" FORCE)
    FetchContent_MakeAvailable(googletest)
    enable_testing()
    add_executable(qre_tests
        tests/test_risk_engine.cpp
        tests/test_risk_report.cpp
        tests/test_backtest.cpp
        tests/test_market_data.cpp
        tests/test_statistics.cpp
        tests/test_portfolio.cpp
        tests/test_risk_metrics.cpp
        tests/test_volatility_models.cpp
        tests/test_monte_carlo.cpp
        tests/test_extreme_value_theory.cpp
        tests/test_hidden_markov_model.cpp
        tests/test_stochastic_volatility.cpp)
    target_link_libraries(qre_tests PRIVATE qre GTest::gtest_main)
    target_compile_definitions(qre_tests PRIVATE
        QRE_SAMPLE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/sample_prices.csv"
        QRE_TEST_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    include(GoogleTest)
    gtest_discover_tests(qre_tests)

    add_test(NAME Demo.Module7 COMMAND qre_demo
        --data "${CMAKE_CURRENT_SOURCE_DIR}/data/sample_prices.csv"
        --report "${CMAKE_CURRENT_BINARY_DIR}/module7-test.csv"
        --symbols TECH,BANK --weights 0.6,0.4 --confidence 95
        --max-var 0 --max-drawdown 0)
    set_tests_properties(Demo.Module7 PROPERTIES PASS_REGULAR_EXPRESSION "ALERT daily_var")
    add_test(NAME Demo.MetricCsv COMMAND qre_demo --csv
        "${CMAKE_CURRENT_SOURCE_DIR}/data/sample_prices.csv" TECH=0.6 BANK=0.4)
    set_tests_properties(Demo.MetricCsv PROPERTIES
        PASS_REGULAR_EXPRESSION "as_of_date,metric,scope,value,status,note")
    add_test(NAME Demo.Summary COMMAND qre_demo --summary)
    set_tests_properties(Demo.Summary PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        PASS_REGULAR_EXPRESSION "PORTFOLIO monte_carlo_var")
endif()

include(GNUInstallDirs)
install(TARGETS qre
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/qre DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

option(RISKFORGE_BUILD_API "Build the optional RiskForge HTTP service" OFF)
if(RISKFORGE_BUILD_API)
    add_subdirectory(api)
endif()
