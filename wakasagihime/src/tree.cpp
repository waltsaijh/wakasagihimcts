#include "tree.h"

#include <cmath>

void Node::updateScore(double redScore, int moreVisits) {
    visits += moreVisits;
    score += (player == Red) ? redScore : moreVisits - redScore;

    updateScoreParams();
}

void Node::updateScoreParams() {
    sqrtLogVisits = std::sqrt(std::log(visits));
    sqrtVisits = std::sqrt(visits);
    upperBoundVariance = mean() * (1 - mean());
}

void MCT::init(const Position& pos) {
    root = std::make_unique<Node>();
    root->status = Status::Ongoing;
    rootPos = pos;
}
