add_executable(poolup_game_tests
  game_render_tests.cpp
)

target_link_libraries(poolup_game_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_game_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_game COMMAND poolup_game_tests)

add_executable(poolup_aim_tests
  aim_math_tests.cpp
)

target_link_libraries(poolup_aim_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_aim COMMAND poolup_aim_tests)

add_executable(poolup_physics_tests
  physics_tests.cpp
)

target_link_libraries(poolup_physics_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_physics COMMAND poolup_physics_tests)

add_executable(poolup_rules_tests
  rules_tests.cpp
)

target_link_libraries(poolup_rules_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_rules COMMAND poolup_rules_tests)

add_executable(poolup_game_panel_tests
  game_panel_tests.cpp
)

target_link_libraries(poolup_game_panel_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_game_panel COMMAND poolup_game_panel_tests)

add_executable(poolup_cursor_tests
  cursor_tests.cpp
)

target_link_libraries(poolup_cursor_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_cursor COMMAND poolup_cursor_tests)

add_executable(poolup_ball_sprite_tests
  ball_sprite_tests.cpp
)

target_link_libraries(poolup_ball_sprite_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_ball_sprite_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_ball_sprite COMMAND poolup_ball_sprite_tests)

add_executable(poolup_cue_control_tests
  cue_control_tests.cpp
)

target_link_libraries(poolup_cue_control_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_cue_control COMMAND poolup_cue_control_tests)

add_executable(poolup_table_layout_tests
  table_layout_tests.cpp
)

target_link_libraries(poolup_table_layout_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_table_layout_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_table_layout COMMAND poolup_table_layout_tests)

add_executable(poolup_cue_sprite_tests
  cue_sprite_tests.cpp
)

target_link_libraries(poolup_cue_sprite_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_cue_sprite_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_cue_sprite COMMAND poolup_cue_sprite_tests)

add_executable(poolup_game_sound_tests
  game_sound_tests.cpp
)

target_link_libraries(poolup_game_sound_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_game_sound COMMAND poolup_game_sound_tests)

add_executable(poolup_high_score_tests
  high_score_tests.cpp
)

target_link_libraries(poolup_high_score_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_high_score COMMAND poolup_high_score_tests)

add_executable(poolup_font_tests
  font_tests.cpp
)

target_link_libraries(poolup_font_tests PRIVATE
  poolup_game
  poolup_resources
)

target_compile_definitions(poolup_font_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_font COMMAND poolup_font_tests)

add_executable(poolup_widget_tests
  widget_tests.cpp
)

target_link_libraries(poolup_widget_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_widget COMMAND poolup_widget_tests)

add_executable(poolup_screen_manager_tests
  screen_manager_tests.cpp
)

target_link_libraries(poolup_screen_manager_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_screen_manager_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_screen_manager COMMAND poolup_screen_manager_tests)

add_executable(poolup_app_events_tests
  app_state_tests.cpp
)

target_link_libraries(poolup_app_events_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_app_events COMMAND poolup_app_events_tests)

add_executable(poolup_intro_tests
  intro_tests.cpp
)

target_link_libraries(poolup_intro_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_intro_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_intro COMMAND poolup_intro_tests)

add_executable(poolup_name_entry_tests
  name_entry_tests.cpp
)

target_link_libraries(poolup_name_entry_tests PRIVATE
  poolup_game
)

add_test(NAME poolup_name_entry COMMAND poolup_name_entry_tests)

add_executable(poolup_wedstrijd_tests
  wedstrijd_tests.cpp
)

target_link_libraries(poolup_wedstrijd_tests PRIVATE
  poolup_game
)

target_compile_definitions(poolup_wedstrijd_tests PRIVATE
  POOLUP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

add_test(NAME poolup_wedstrijd COMMAND poolup_wedstrijd_tests)
