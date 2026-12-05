# tests/event/CMakeLists.txt

# --- unit ---
add_executable(test_event_unit
    unit/test_evctl_unit.cpp
)
target_include_directories(test_event_unit PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}          # чтобы <fixtures/...> или "fixtures/..."
)
target_link_libraries(test_event_unit PRIVATE
    eventlib
    netlib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(test_event_unit
    PROPERTIES LABELS "unit" TIMEOUT 10
)

# --- integration ---
add_executable(test_event_integration
    integration/test_evctl_echo.cpp
)
target_include_directories(test_event_integration PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(test_event_integration PRIVATE
    eventlib
    netlib
    GTest::gtest_main
)

gtest_discover_tests(test_event_integration
    PROPERTIES LABELS "integration" TIMEOUT 30
)