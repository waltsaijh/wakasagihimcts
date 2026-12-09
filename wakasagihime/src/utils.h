#ifndef UTILS_H
#define UTILS_H

#include <cmath>
#include <cstdint>
#include <limits>

#include "../lib/chess.h"
#include "../lib/movegen.h"
#include "../lib/types.h"
#include "tree.h"

// Piece values, indexed by PieceType: G A E R H C S
constexpr int PIECE_VALUE[7] = { 7, 5, 4, 5, 3, 4, 1 };
// Total value of one side's pieces at the start of the game (7 + 2*5 + 2*4 + 2*5 + 2*3 + 2*4 + 5*1)
constexpr int INITIAL_MATERIAL = 54;

// Red wins in [WIN_BASE, 1], red loses in [0, 1 - WIN_BASE]; the more material the winner keeps, the better
constexpr double WIN_BASE = 0.8;
// A draw lies in [0.5 - DRAW_RANGE, 0.5 + DRAW_RANGE] depending on the material balance
constexpr double DRAW_RANGE = 0.1;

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

// Total value of the pieces of `c`
inline int getMaterial(const Position &pos, Color c) {
    int total = 0;
    for (int t = General; t <= Soldier; t++)
        total += PIECE_VALUE[t] * pos.count(c, PieceType(t));
    return total;
}

// Score from red's point of view, in [0, 1]
inline double getRedScore(const Position &pos, Color winner) {
    if (winner == Red)
        return WIN_BASE + (1 - WIN_BASE) * getMaterial(pos, Red) / (double)INITIAL_MATERIAL;
    if (winner == Black)
        return (1 - WIN_BASE) * (1 - getMaterial(pos, Black) / (double)INITIAL_MATERIAL);

    // Draw: material balance in [-1, 1]
    int red = getMaterial(pos, Red), black = getMaterial(pos, Black);
    double balance = (red + black > 0) ? (double)(red - black) / (red + black) : 0.0;
    return 0.5 + DRAW_RANGE * balance;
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