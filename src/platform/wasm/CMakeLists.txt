# Compiled only when EMSCRIPTEN is active (see root CMakeLists).
add_library(poolup_wasm_host STATIC
  wasm_host.cpp
)

target_link_libraries(poolup_wasm_host PUBLIC
  poolup_game
  poolup_resources
  poolup_import
  poolup_core
)

target_include_directories(poolup_wasm_host PUBLIC
  ${CMAKE_SOURCE_DIR}/include
)
