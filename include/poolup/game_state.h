#ifndef POOLUP_GAME_STATE_H
#define POOLUP_GAME_STATE_H

#include <cstdint>
#include <string>

namespace poolup::game {

// Single game status: execution fields (host) + starting fields.
struct GameState {
    // Execution / host
    bool running = false;
    bool game_over = false;
    bool bonus_round = false;
    std::uint64_t frame = 0;

    // Partida
    int players = 1;
    int current_player = 0;
    int scores[2] = {0, 0};
    int balls_remaining = 15;
    int balls_potted[2] = {0, 0};
    int turn_count = 0;
    std::string game_phase = "playing";
    bool ball_in_hand = false;
    int fouls[2] = {0, 0};
    int jokers[2] = {0, 0};

    GameState() = default;

    void set_players(int count);
    void pot_ball(int player_index, const std::string& ball_type);
    void foul(int player_index, int penalty = 250);
    void next_turn();
    [[nodiscard]] bool is_game_over() const;
    void start_bonus_round();
    void end_bonus_round();
    [[nodiscard]] GameState clone() const;
};

struct GameSaveData {
    std::string player1_name = "Player 1";
    std::string player2_name = "Player 2";
    int player1_score = 0;
    int player2_score = 0;
    int current_player = 0;
    int balls_remaining = 15;
    int balls_potted_p1 = 0;
    int balls_potted_p2 = 0;
    int turn_count = 0;
    std::string game_mode = "single";
    bool bonus_round = false;
    int bonus_score = 0;
};

} // namespace poolup::game

#endif // POOLUP_GAME_STATE_H
