#include <poolup/game_state.h>

namespace poolup::game {

void GameState::set_players(int count) {
    players = count;
    current_player = 0;
    scores[0] = scores[1] = 0;
    balls_potted[0] = balls_potted[1] = 0;
    fouls[0] = fouls[1] = 0;
    jokers[0] = jokers[1] = (count == 2) ? 3 : 0;
}

void GameState::pot_ball(int player_index, const std::string& /*ball_type*/) {
    if (!(player_index >= 0 && player_index < players)) return;
    balls_potted[player_index]++;
    balls_remaining--;
    scores[player_index]++;
}

void GameState::foul(int player_index, int penalty) {
    if (!(player_index >= 0 && player_index < players)) return;
    fouls[player_index] += penalty;
    ball_in_hand = true;
    if (players == 2) current_player = 1 - current_player;
}

void GameState::next_turn() {
    if (players == 2) current_player = 1 - current_player;
    turn_count++;
}

[[nodiscard]] bool GameState::is_game_over() const {
    return balls_remaining == 0 && game_phase != "bonus";
}

void GameState::start_bonus_round() {
    game_phase = "bonus";
    ball_in_hand = false;
}

void GameState::end_bonus_round() {
    game_phase = "game_over";
}

[[nodiscard]] GameState GameState::clone() const {
    GameState s;
    s.running = running;
    s.game_over = game_over;
    s.bonus_round = bonus_round;
    s.frame = frame;
    s.players = players;
    s.current_player = current_player;
    s.scores[0] = scores[0]; s.scores[1] = scores[1];
    s.balls_remaining = balls_remaining;
    s.balls_potted[0] = balls_potted[0]; s.balls_potted[1] = balls_potted[1];
    s.turn_count = turn_count;
    s.game_phase = game_phase;
    s.ball_in_hand = ball_in_hand;
    s.fouls[0] = fouls[0]; s.fouls[1] = fouls[1];
    s.jokers[0] = jokers[0]; s.jokers[1] = jokers[1];
    return s;
}

} // namespace poolup::game
