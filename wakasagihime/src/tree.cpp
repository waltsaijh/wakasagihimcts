#include "tree.h"

#include <algorithm>
#include <cmath>

void Node::pendScore(double moreRedScore, double moreRedScoreSquared, int moreVisits) {
    pendingRedScore += moreRedScore;
    pendingRedSquaredScore += moreRedScoreSquared;
    pendingVisits += moreVisits;
}

void Node::updateScore(double moreRedScore, double moreRedScoreSquared, int moreVisits) {
    visits += moreVisits;
    score += (player == Red) ? moreRedScore : moreVisits - moreRedScore;
    sumScoreSquared += (player == Red) ? moreRedScoreSquared : moreVisits - 2 * moreRedScore + moreRedScoreSquared; // sum of (1-x)^2 = N-2*score+{sum of score squared}
    
    if (parent != nullptr) {
        parent->childTotalVisits += moreVisits;
        parent->sqrtLogChildTotalVisits = std::sqrt(std::log(parent->childTotalVisits));
    }

    sqrtVisits = std::sqrt(visits);
    sampleVariance = std::max(0.0, sumScoreSquared / visits - mean() * mean());
}

void MCT::init(const Position& pos) {
    root = std::make_unique<Node>();
    root->status = Status::Ongoing;
    rootPos = pos;
}
