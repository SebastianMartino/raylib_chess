/**
 * @file ai.c
 * @brief Built-in minimax AI with optional Stockfish UCI backend.
 */
#include "ai.h"
#include "board.h"
#include "moves.h"
#include "game.h"
#include "input.h"
#include "engine.h"
#include <stddef.h>
#include <raylib.h>

#define AI_MATE_SCORE 30000
#define AI_DRAW_SCORE 0
#define AI_INF 32000
#define AI_REPEAT_PENALTY 120
#define AI_THINK_SECONDS 0.35f
#define AI_VS_AI_THINK_SECONDS 0.45f

#define SEARCH_MAX_DEPTH 16
#define SEARCH_PATH_MAX 64

static const char *LEVEL_NAMES[] = {
    "Casual", "Easy", "Novice", "Normal", "Hard",
    "Strong", "Expert", "Master", "Grandmaster", "Elite"
};

static const int PIECE_VALUE[] = {0, 100, 320, 330, 500, 900, 0};

static const int PST_PAWN[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0
};

static const int PST_KNIGHT[64] = {
    -50,-40,-30,-30,-30,-30,-40,-50,
    -40,-20,  0,  0,  0,  0,-20,-40,
    -30,  0, 10, 15, 15, 10,  0,-30,
    -30,  5, 15, 20, 20, 15,  5,-30,
    -30,  0, 15, 20, 20, 15,  0,-30,
    -30,  5, 10, 15, 15, 10,  5,-30,
    -40,-20,  0,  5,  5,  0,-20,-40,
    -50,-40,-30,-30,-30,-30,-40,-50
};

static const int PST_BISHOP[64] = {
    -20,-10,-10,-10,-10,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5, 10, 10,  5,  0,-10,
    -10,  5,  5, 10, 10,  5,  5,-10,
    -10,  0, 10, 10, 10, 10,  0,-10,
    -10, 10, 10, 10, 10, 10, 10,-10,
    -10,  5,  0,  0,  0,  0,  5,-10,
    -20,-10,-10,-10,-10,-10,-10,-20
};

static const int PST_ROOK[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
     5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
     0,  0,  0,  5,  5,  0,  0,  0
};

static const int PST_QUEEN[64] = {
    -20,-10,-10, -5, -5,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5,  5,  5,  5,  0,-10,
     -5,  0,  5,  5,  5,  5,  0, -5,
      0,  0,  5,  5,  5,  5,  0, -5,
    -10,  5,  5,  5,  5,  5,  0,-10,
    -10,  0,  5,  0,  0,  0,  0,-10,
    -20,-10,-10, -5, -5,-10,-10,-20
};

static const int PST_KING_MID[64] = {
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -20,-30,-30,-40,-40,-30,-30,-20,
    -10,-20,-20,-20,-20,-20,-20,-10,
     20, 20,  0,  0,  0,  0, 20, 20,
     20, 30, 10,  0,  0, 10, 30, 20
};

static ChessColor ai_color_for_mode(AiMode mode) {
    if (mode == AI_MODE_HUMAN_WHITE) {
        return COLOR_BLACK;
    }
    if (mode == AI_MODE_HUMAN_BLACK) {
        return COLOR_WHITE;
    }
    return COLOR_WHITE;
}

static int mirror_square(int square) {
    return 63 - square;
}

static int piece_square_bonus(PieceKind kind, int square, ChessColor color) {
    int sq = color == COLOR_WHITE ? square : mirror_square(square);
    switch (kind) {
    case PAWN:   return PST_PAWN[sq];
    case KNIGHT: return PST_KNIGHT[sq];
    case BISHOP: return PST_BISHOP[sq];
    case ROOK:   return PST_ROOK[sq];
    case QUEEN:  return PST_QUEEN[sq];
    case KING:   return PST_KING_MID[sq];
    default:     return 0;
    }
}

static int evaluate_for_side(const Board *board, ChessColor side) {
    int score = 0;
    for (int sq = 0; sq < 64; sq++) {
        Piece piece = board_piece_at(board, sq);
        if (piece_is_empty(piece)) {
            continue;
        }
        int value = PIECE_VALUE[piece.kind] + piece_square_bonus(piece.kind, sq, piece.color);
        if (piece.color == side) {
            score += value;
        } else {
            score -= value;
        }
    }
    if (board_in_check(board, side)) {
        score -= 40;
    }
    if (board_in_check(board, color_opposite(side))) {
        score += 40;
    }
    return score;
}

static int move_order_score(const Board *board, Move move) {
    Piece captured = board_piece_at(board, move.to);
    if (!piece_is_empty(captured)) {
        Piece mover = board_piece_at(board, move.from);
        return 10000 + PIECE_VALUE[captured.kind] * 10 - PIECE_VALUE[mover.kind];
    }
    if (move.is_en_passant) {
        return 9000;
    }
    if (move.promotion != PIECE_NONE) {
        return 8000 + PIECE_VALUE[move.promotion];
    }
    return 0;
}

static void sort_moves(const Board *board, MoveList *moves) {
    for (int i = 0; i < moves->count; i++) {
        int best = i;
        int best_score = move_order_score(board, moves->items[i]);
        for (int j = i + 1; j < moves->count; j++) {
            int score = move_order_score(board, moves->items[j]);
            if (score > best_score) {
                best_score = score;
                best = j;
            }
        }
        if (best != i) {
            Move tmp = moves->items[i];
            moves->items[i] = moves->items[best];
            moves->items[best] = tmp;
        }
    }
}

static int count_hash_in_path(const uint64_t *path, int path_len, uint64_t hash) {
    int count = 0;
    for (int i = 0; i < path_len; i++) {
        if (path[i] == hash) {
            count++;
        }
    }
    return count;
}

static int count_hash_in_game(const Game *game, uint64_t hash) {
    int count = 0;
    for (int i = 0; i < game->position_count; i++) {
        if (game->position_hashes[i] == hash) {
            count++;
        }
    }
    return count;
}

static int negamax(Game *game, int depth, int alpha, int beta,
                   uint64_t *path, int path_len) {
    uint64_t hash = board_hash(&game->board);
    if (count_hash_in_path(path, path_len, hash) >= 2) {
        return AI_DRAW_SCORE;
    }

    MoveList moves;
    board_generate_legal_moves(&game->board, &moves);

    if (moves.count == 0) {
        if (board_in_check(&game->board, game->board.side_to_move)) {
            return -AI_MATE_SCORE + depth;
        }
        return AI_DRAW_SCORE;
    }

    if (game->board.halfmove_clock >= 100) {
        return AI_DRAW_SCORE;
    }

    if (depth == 0) {
        return evaluate_for_side(&game->board, game->board.side_to_move);
    }

    sort_moves(&game->board, &moves);

    if (path_len < SEARCH_PATH_MAX) {
        path[path_len] = hash;
    }

    int best = -AI_INF;
    for (int i = 0; i < moves.count; i++) {
        Game child;
        child.board = game->board;
        child.last_from = -1;
        child.last_to = -1;
        child.result = GAME_PLAYING;
        child.position_count = game->position_count;
        for (int p = 0; p < game->position_count; p++) {
            child.position_hashes[p] = game->position_hashes[p];
        }

        if (!game_apply_move_raw(&child, moves.items[i])) {
            continue;
        }

        int next_len = path_len < SEARCH_PATH_MAX ? path_len + 1 : path_len;
        int score = -negamax(&child, depth - 1, -beta, -alpha, path, next_len);
        if (score > best) {
            best = score;
        }
        if (score > alpha) {
            alpha = score;
        }
        if (alpha >= beta) {
            break;
        }
    }

    return best;
}

static int builtin_search_depth(int level) {
    if (level < 1) {
        level = 1;
    }
    if (level > 6) {
        return 6;
    }
    return level;
}

static int engine_search_depth(int level) {
    static const int depths[] = {0, 0, 0, 0, 0, 0, 0, 8, 10, 12, 15};
    if (level < AI_MIN_LEVEL) {
        level = AI_MIN_LEVEL;
    }
    if (level > AI_MAX_LEVEL) {
        level = AI_MAX_LEVEL;
    }
    return depths[level];
}

static bool use_engine_for_level(int level) {
    return level >= 7 && engine_available();
}

static bool choose_builtin_move(const Game *game, int depth, int level, Move *out) {
    MoveList moves;
    board_generate_legal_moves(&game->board, &moves);
    if (moves.count == 0) {
        return false;
    }

    sort_moves(&game->board, &moves);

    Game scratch = *game;
    scratch.last_from = -1;
    scratch.last_to = -1;

    int best_score = -AI_INF;
    Move candidates[MAX_MOVES];
    int candidate_count = 0;
    uint64_t path[SEARCH_PATH_MAX];
    int path_len = 0;
    uint64_t root_hash = board_hash(&game->board);
    if (path_len < SEARCH_PATH_MAX) {
        path[path_len++] = root_hash;
    }

    for (int i = 0; i < moves.count; i++) {
        Game child = scratch;
        if (!game_apply_move_raw(&child, moves.items[i])) {
            continue;
        }

        uint64_t child_hash = board_hash(&child.board);
        int game_repeats = count_hash_in_game(game, child_hash);
        int score = -negamax(&child, depth - 1, -AI_INF, AI_INF, path, path_len);

        if (game_repeats >= 2) {
            score -= AI_REPEAT_PENALTY * (game_repeats - 1);
        }

        if (score > best_score) {
            best_score = score;
            candidate_count = 0;
            candidates[candidate_count++] = moves.items[i];
        } else if (score == best_score && candidate_count < MAX_MOVES) {
            candidates[candidate_count++] = moves.items[i];
        }
    }

    if (candidate_count == 0) {
        return false;
    }

    int pick = 0;
    if (level <= 2 && candidate_count > 1) {
        pick = GetRandomValue(0, candidate_count - 1);
    } else if (level == 3 && candidate_count > 1 && GetRandomValue(0, 99) < 25) {
        int limit = candidate_count < 3 ? candidate_count : 3;
        pick = GetRandomValue(0, limit - 1);
    }

    *out = candidates[pick];
    return true;
}

static bool choose_move(const AiState *ai, const Game *game, Move *out) {
    if (use_engine_for_level(ai->level)) {
        if (engine_best_move(&game->board, engine_search_depth(ai->level), out)) {
            return true;
        }
    }
    return choose_builtin_move(game, builtin_search_depth(ai->level), ai->level, out);
}

void ai_init(AiState *ai) {
    ai->mode = AI_MODE_OFF;
    ai->level = AI_DEFAULT_LEVEL;
    ai->think_delay = AI_THINK_SECONDS;
    ai->think_elapsed = 0.0f;
}

void ai_cycle_mode(AiState *ai) {
    ai->mode = (AiMode)(((int)ai->mode + 1) % 4);
    ai->think_elapsed = 0.0f;
}

void ai_adjust_level(AiState *ai, int delta) {
    int level = ai->level + delta;
    if (level < AI_MIN_LEVEL) {
        level = AI_MIN_LEVEL;
    }
    if (level > AI_MAX_LEVEL) {
        level = AI_MAX_LEVEL;
    }
    ai->level = level;
}

const char *ai_level_name(int level) {
    if (level < AI_MIN_LEVEL) {
        level = AI_MIN_LEVEL;
    }
    if (level > AI_MAX_LEVEL) {
        level = AI_MAX_LEVEL;
    }
    return LEVEL_NAMES[level - 1];
}

bool ai_should_move(const AiState *ai, const Game *game) {
    if (ai->mode == AI_MODE_OFF) {
        return false;
    }
    if (game->result == GAME_CHECKMATE || game->result == GAME_STALEMATE ||
        game->result == GAME_DRAW) {
        return false;
    }
    if (ai->mode == AI_MODE_VS_AI) {
        return true;
    }
    return game->board.side_to_move == ai_color_for_mode(ai->mode);
}

bool ai_is_human_turn(const AiState *ai, const Game *game) {
    if (!ai || ai->mode == AI_MODE_OFF) {
        return true;
    }
    if (ai->mode == AI_MODE_VS_AI) {
        return false;
    }
    if (ai->mode == AI_MODE_HUMAN_WHITE) {
        return game->board.side_to_move == COLOR_WHITE;
    }
    return game->board.side_to_move == COLOR_BLACK;
}

bool ai_is_thinking(const AiState *ai, const Game *game) {
    if (!ai_should_move(ai, game)) {
        return false;
    }
    float delay = ai->mode == AI_MODE_VS_AI ? AI_VS_AI_THINK_SECONDS : ai->think_delay;
    return ai->think_elapsed < delay;
}

const char *ai_mode_label(const AiState *ai) {
    switch (ai->mode) {
    case AI_MODE_OFF:          return "2 Player";
    case AI_MODE_HUMAN_WHITE:  return "Vs AI (You White)";
    case AI_MODE_HUMAN_BLACK:  return "Vs AI (You Black)";
    case AI_MODE_VS_AI:        return "AI vs AI";
    default:                   return "AI";
    }
}

bool ai_get_hint(const AiState *ai, const Game *game, Move *out) {
    return choose_move(ai, game, out);
}

void ai_update(AiState *ai, Game *game, InputState *input) {
    if (!ai_should_move(ai, game)) {
        ai->think_elapsed = 0.0f;
        return;
    }

    float delay = ai->mode == AI_MODE_VS_AI ? AI_VS_AI_THINK_SECONDS : ai->think_delay;
    ai->think_elapsed += GetFrameTime();
    if (ai->think_elapsed < delay) {
        return;
    }

    Move best;
    if (choose_move(ai, game, &best)) {
        game_apply_move(game, best);
        input_reset(input);
        input_clear_hint(input);
    }

    ai->think_elapsed = 0.0f;
}
