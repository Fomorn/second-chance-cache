add_library(acp
    include/acp/Allocator.hpp src/Allocator.cpp
    include/acp/Pool.hpp      src/Pool.cpp
    include/acp/Cache.hpp
)
add_library(acp::acp ALIAS acp)

target_include_directories(acp PUBLIC include)
setup_warnings(acp)

if (NOT BUILD_TESTING STREQUAL OFF)
    enable_testing()
    find_package(GTest REQUIRED)
    include(GoogleTest)

    find_package(GTest REQUIRED)
    add_executable(runUnitTests tests/test_alloc.cpp tests/test_cache.cpp)
    target_link_libraries(runUnitTests PRIVATE acp::acp GTest::Main)
    setup_warnings(runUnitTests)
    gtest_discover_tests(runUnitTests)
endif()
