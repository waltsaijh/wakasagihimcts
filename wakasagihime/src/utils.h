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

// True if `c` owns a non-cannon piece that no enemy piece can ever capture
inline bool cannotLose(const Position &pos, Color c) {
    Color enemy = (c == Red) ? Black : Red;

    // A cannon can capture anything
    if (pos.count(enemy, Cannon)) return false;

    // General: only a General or a Soldier can capture it
    if (pos.count(c, General) && !pos.count(enemy, General) && !pos.count(enemy, Soldier)) return true;

    // Soldier: every non-cannon piece except the General can capture it
    if (pos.count(c, Soldier) && !pos.count(enemy, Advisor) && !pos.count(enemy, Elephant)
        && !pos.count(enemy, Chariot) && !pos.count(enemy, Horse) && !pos.count(enemy, Soldier)) return true;

    // Advisor to Horse: safe if the enemy has nothing of equal or higher rank
    if (pos.count(enemy, General) || pos.count(enemy, Advisor)) return false;
    if (pos.count(c, Advisor)) return true;

    if (pos.count(enemy, Elephant)) return false; // If enemy has an elephant, and we have no rank higher than it
    if (pos.count(c, Elephant)) return true; // If we have an elephant, and enemy has no rank higher than it

    if (pos.count(enemy, Chariot)) return false; // same logic as above
    if (pos.count(c, Chariot)) return true;

    if (pos.count(enemy, Horse)) return false;
    return pos.count(c, Horse) > 0;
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