# Zip importer security tests.
# Run only when a C++20 compiler is available.

add_executable(poolup_zip_security_tests zip_reader_tests.cpp)
target_link_libraries(poolup_zip_security_tests PRIVATE poolup_import poolup_core)

add_test(NAME poolup_zip_security COMMAND poolup_zip_security_tests)

# Pure SHA-256 (used by the normalizer to validate the game packages).
add_executable(poolup_sha256_tests sha256_tests.cpp)
target_link_libraries(poolup_sha256_tests PRIVATE poolup_import poolup_core)

add_test(NAME poolup_sha256 COMMAND poolup_sha256_tests)

set_tests_properties(poolup_zip_security PROPERTIES
    TIMEOUT 30
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

set_tests_properties(poolup_sha256 PROPERTIES
    TIMEOUT 30
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
