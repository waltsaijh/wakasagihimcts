#ifndef UTILS_H
#define UTILS_H

#include "../lib/types.h"

enum class Status : uint8_t { Unknown, Ongoing, RedWin, BlackWin, Draw };

constexpr Status getStatus(Color winner) {
    switch (winner) {
        case Red:     return Status::RedWin;
        case Black:   return Status::BlackWin;
        case Mystery: return Status::Draw;
        default:      return Status::Ongoing;
    }
}

constexpr double getRedScore(Color winner) {
    if (winner == Red) return 1.0;
    if (winner == Mystery) return 0.5;
    return 0.0;
}

#endif // UTILS_H