add_library(poolup_game STATIC
  aim_math.cpp
  app_state.cpp
  ball_sprite.cpp
  cue_control.cpp
  cue_sprite.cpp
  font.cpp
  game_core_stub.cpp
  game_state.cpp
  game_panel.cpp
  game_sound.cpp
  high_score.cpp
  ini.cpp
  intro.cpp
  menu.cpp
  name_entry.cpp
  orientation.cpp
  physics/force_curve.cpp
  physics/simulator.cpp
  rules.cpp
  screen_manager.cpp
  wedstrijd.cpp
  widget.cpp
)

target_link_libraries(poolup_game PUBLIC poolup_core poolup_resources)
