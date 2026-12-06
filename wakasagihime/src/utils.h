#ifndef UTILS_H
#define UTILS_H

#include <cmath>
#include <cstdint>
#include <limits>

#include "../lib/chess.h"
#include "../lib/movegen.h"
#include "../lib/types.h"
#include "tree.h"

constexpr double SCORE_FOR_EXTRA_PIECES = 0.15;

struct PlayerMove {
    Color player;
    // PieceType piece;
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

inline double getRedScore(const Position &pos, Color winner) {
    if (winner == Red) return 0.85 + SCORE_FOR_EXTRA_PIECES * (pos.count(Red) / 16.0);
    if (winner == Black) return 0.0 + SCORE_FOR_EXTRA_PIECES * (1 - pos.count(Black) / 16.0);
    return 0.5;
}

// Late-and-might-illegal winner, but it only takes one MoveList generation
inline Color getLAMIWinner(Position& pos, const MoveList& moves) {
    if (moves.size() == 0)
        return ~pos.due_up();
    return NO_COLOR;
}

constexpr double nonInferiorityZTest(const Node *a, const Node *b, double errorTolerance) {
    if (a->visits == 0 || b->visits == 0)
        return std::numeric_limits<double>::infinity();

    double diff = a->mean() - b->mean() + errorTolerance;
    double stdErr = std::sqrt((a->sampleVariance / a->visits) + (b->sampleVariance / b->visits));
    if (stdErr == 0.0)
        return (diff >= 0) ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();

    return diff / stdErr;
}

#endif // UTILS_H