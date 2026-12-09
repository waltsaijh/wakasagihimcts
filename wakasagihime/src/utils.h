#ifndef UTILS_H
#define UTILS_H

#include <cmath>
#include <cstdint>
#include <limits>

#include "../lib/chess.h"
#include "../lib/movegen.h"
#include "../lib/types.h"
#include "tree.h"

// Piece values
constexpr int PIECE_VALUE[7] = { 7, 5, 4, 5, 3, 4, 1 };
constexpr int INITIAL_MATERIAL = 54; // Material = Total value

// Red wins in [WIN_BASE, 1], red loses in [0, 1 - WIN_BASE]
constexpr double WIN_BASE = 0.8;
// Draw in [0.5 - DRAW_RANGE, 0.5 + DRAW_RANGE]
constexpr double DRAW_RANGE = 0.1;

struct PlayerMove {
    Color player;
    Move move;
};

constexpr Status getStatus(Color winner) {
    switch (winner) {
        case Red:     return Status::RedWin;
        case Black:   return Status::BlackWin;
        case Mystery: return Status::Draw;
        default:      return Status::Ongoing;
    }
}

inline Square toSquare(Board b) {
    return b ? Square(__builtin_ctzll(b)) : SQ_NONE;
}

inline int getMaterial(const Position &pos, Color c) {
    int total = 0;
    for (int t = General; t <= Soldier; t++)
        total += PIECE_VALUE[t] * pos.count(c, PieceType(t));
    return total;
}

inline double getRedWinScore(Color winner, int material) {
    if (winner == Red)
        return WIN_BASE + (1 - WIN_BASE) * material / (double)INITIAL_MATERIAL;
    return (1 - WIN_BASE) * (1 - material / (double)INITIAL_MATERIAL);
}

// Score from red's point of view, in [0, 1]
inline double getRedScore(const Position &pos, Color winner) {
    if (winner == Red || winner == Black)
        return getRedWinScore(winner, getMaterial(pos, winner));

    // Draw: material balance in [-1, 1]
    int red = getMaterial(pos, Red), black = getMaterial(pos, Black);
    double balance = (red + black > 0) ? (double)(red - black) / (red + black) : 0.0;
    return 0.5 + DRAW_RANGE * balance;
}

// Late-and-might-illegal winner, but it only takes 1 MoveList gen
inline Color getLAMIWinner(Position& pos, const MoveList& moves) {
    if (moves.size() == 0)
        return ~pos.due_up();
    return NO_COLOR;
}

// // If my performance is NOT 10% (errorTolerance) worse than best sibling
// constexpr double nonInferiorityZTest(const Node *a, const Node *b, double errorTolerance) {
//     if (a->visits == 0 || b->visits == 0)
//         return std::numeric_limits<double>::infinity();
//
//     double diff = a->mean() - b->mean() + errorTolerance;
//     double stdErr = std::sqrt((a->sampleVariance / a->visits) + (b->sampleVariance / b->visits));
//     if (stdErr == 0.0)
//         return (diff >= 0) ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
//
//     return diff / stdErr;
// }

#endif // UTILS_H
