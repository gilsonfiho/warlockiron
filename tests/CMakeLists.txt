file(GLOB_RECURSE WARLOCK_TEST_SOURCES CONFIGURE_DEPENDS *.cpp)
add_executable(warlock_tests ${WARLOCK_TEST_SOURCES})
target_link_libraries(warlock_tests PRIVATE warlock_backend doctest::doctest)
target_compile_definitions(warlock_tests PRIVATE
    WARLOCK_TEST_ASSETS="${CMAKE_SOURCE_DIR}/assets")
warlock_set_warnings(warlock_tests)
add_test(NAME warlock_tests COMMAND warlock_tests)
