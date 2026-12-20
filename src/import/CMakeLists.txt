# Importers: Secure ZIP, Inflate, Standardizer and Setup Extractor.
add_library(poolup_import STATIC
  zip/zip_reader.cpp
  zip/inflate.cpp
  normalizer.cpp
  setup/setup_extractor.cpp
)

target_link_libraries(poolup_import PUBLIC poolup_core)
target_include_directories(poolup_import PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/zip
)
