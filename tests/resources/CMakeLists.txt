# Resource tests (MSF + decoders) against the actual file.
# The tests are skipped if the original MSF is not present (not versioned).
add_executable(poolup_resources_tests
  msf_tests.cpp
)

target_link_libraries(poolup_resources_tests PRIVATE
  poolup_resources
  poolup_core
)

target_compile_definitions(poolup_resources_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_resources COMMAND poolup_resources_tests)

add_executable(poolup_pe_resources_tests
  pe_resources_tests.cpp
)

target_link_libraries(poolup_pe_resources_tests PRIVATE
  poolup_resources
)

target_compile_definitions(poolup_pe_resources_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_pe_resources COMMAND poolup_pe_resources_tests)
