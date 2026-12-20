add_library(poolup_audio STATIC
  mixer.cpp
)

target_link_libraries(poolup_audio PUBLIC poolup_core)
