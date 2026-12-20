cmake_minimum_required(VERSION 3.22 FATAL_ERROR)

project(poolup LANGUAGES CXX VERSION 0.1.0)

set(POOLUP_CXX_STANDARD 20)
set(POOLUP_CXX_STANDARD_REQUIRED ON)
set(POOLUP_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD ${POOLUP_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ${POOLUP_CXX_STANDARD_REQUIRED})
set(CMAKE_CXX_EXTENSIONS ${POOLUP_CXX_EXTENSIONS})

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Self-sufficient executables on Windows (without MinGW DLLs next door).
if(MINGW)
  add_link_options(-static -static-libgcc -static-libstdc++)
endif()

# Core without platform dependencies: headers only.
add_library(poolup_core INTERFACE)
target_include_directories(poolup_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(poolup_core INTERFACE cxx_std_20)

add_subdirectory(src/import)
add_subdirectory(src/core/resources)
add_subdirectory(src/core/audio)
add_subdirectory(src/core/game)

if(EMSCRIPTEN)
  # WebAssembly target: a JS/WASM module that loads the package in the browser.
  add_subdirectory(src/platform/wasm)

  add_executable(poolup_web web/poolup_bindings.cpp)
  target_link_libraries(poolup_web PRIVATE
    poolup_wasm_host
    poolup_game
    poolup_resources
    poolup_import
    poolup_audio
    poolup_core
  )
  set_target_properties(poolup_web PROPERTIES
    OUTPUT_NAME "poolup"
    SUFFIX ".js"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/web"
  )
  target_link_options(poolup_web PRIVATE
    "--bind"
    "-sALLOW_MEMORY_GROWTH=1"
    "-sFORCE_FILESYSTEM=1"
    "-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,HEAPU8"
    "-sEXPORTED_FUNCTIONS=_malloc,_free,_poolup_load_package,_poolup_load_executable,_poolup_run_frame,_poolup_key_down,_poolup_key_up,_poolup_mouse_move,_poolup_mouse_button,_poolup_text_input,_poolup_has_game"
    "-sNO_EXIT_RUNTIME=1"
    "-sINITIAL_MEMORY=64MB"
  )

  # Pack the original game next to the web build (the game is freeware, but the
  # redistribution is up to the holder, so the copy stays out of the versioning).
  set(POOLUP_MSF_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/Pool 'm Up/Media/PoolEmUp.MSF")
  option(POOLUP_WASM_BUNDLE_GAME
         " Copy local PoolEmUp.MSF to web/ no build WASM" ON)
  if(POOLUP_WASM_BUNDLE_GAME AND EXISTS "${POOLUP_MSF_SOURCE}")
    add_custom_command(TARGET poolup_web POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${POOLUP_MSF_SOURCE}"
              "$<TARGET_FILE_DIR:poolup_web>/PoolEmUp.MSF"
      COMMENT " Packaging PoolEmUp.MSF on build web")
  endif()
  # The executable supplies the original cursors (RT_GROUP_CURSOR resources).
  set(POOLUP_EXE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/Pool 'm Up/Pool 'm Up.exe")
  if(POOLUP_WASM_BUNDLE_GAME AND EXISTS "${POOLUP_EXE_SOURCE}")
    add_custom_command(TARGET poolup_web POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${POOLUP_EXE_SOURCE}"
              "$<TARGET_FILE_DIR:poolup_web>/Pool 'm Up.exe"
      COMMENT "Packaging Pool 'm Up.exe on build web")
  endif()
else()
  add_executable(poolup_cli apps/native/main.cpp)
  target_link_libraries(poolup_cli PRIVATE
    poolup_game
    poolup_resources
    poolup_import
    poolup_audio
    poolup_core
  )

  if(WIN32)
    set_target_properties(poolup_cli PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(poolup_cli PRIVATE user32 gdi32 winmm comdlg32 shell32)

    install(TARGETS poolup_cli RUNTIME DESTINATION ".")
    install(FILES docs/NATIVE_PACKAGE.md DESTINATION "." RENAME README.md)
    set(CPACK_GENERATOR "ZIP")
    set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/packages")
    set(CPACK_PACKAGE_FILE_NAME "poolup-${PROJECT_VERSION}-windows-${CMAKE_SYSTEM_PROCESSOR}")
    include(CPack)
  endif()

  enable_testing()
  add_subdirectory(tests)
endif()
