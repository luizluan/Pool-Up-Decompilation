# Resources: MSF player + RIW/RAX/RWAV. decoders
add_library(poolup_resources STATIC
  msf/msf_reader.cpp
  decode/image_decoder.cpp
  decode/audio_decoder.cpp
  pe/pe_resources.cpp
)

target_link_libraries(poolup_resources PUBLIC poolup_core)
