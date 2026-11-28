#ifndef UTILS_H
#define UTILS_H

#include "../lib/types.h"
#include "tree.h"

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

constexpr double nonInferZTest(const Node *a, const Node *b, double errorTolerance) {
    if (a->visits == 0 || b->visits == 0)
        return std::numeric_limits<double>::infinity();

    double diff = a->mean() - b->mean() + errorTolerance;
    double stdErr = std::sqrt((a->upperBoundVariance / a->visits) + (b->upperBoundVariance / b->visits));
    if (stdErr == 0.0)
        return (diff >= 0) ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();

    return diff / stdErr;
}

#endif // UTILS_H