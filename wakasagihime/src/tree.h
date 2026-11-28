#ifndef TREE_H
#define TREE_H

#include <memory>
#include <vector>

#include "../lib/chess.h"
#include "../lib/types.h"

enum class Status : uint8_t { Unknown, Ongoing, RedWin, BlackWin, Draw };

// A node of the Monte-Carlo tree
struct Node {
    Node* parent = nullptr; // The parent node
    std::vector<std::unique_ptr<Node>> children; // The child nodes

    Color player = NO_COLOR; // The player who made the move to reach this node
    Move move; // The move that led to this node

    double score = 0; // The total score of this node from simulations (from `player`'s view)
    int visits = 0; // The number of simulations accounted to this node

    bool expanded = false; // Whether this node has been expanded (and generated children)
    Status status = Status::Unknown; // The status of the game at this node

    // Caches
    double sqrtLogVisits = 0.0;
    double sqrtVisits = 0.0;
    double upperBoundVariance = 0.0; // Raw Bernoulli variance mu * (1 - mu)

    double mean() const { return score / visits; }

    // Add `moreVisits` simulations whose total score (from Red's view) is `redScore`
    void updateScore(double redScore, int moreVisits);
    void updateScoreParams();
};

// The Monte-Carlo tree
struct MCT {
    std::unique_ptr<Node> root;
    Position rootPos;

    // Create a new (unexpanded) root for `pos`
    void init(const Position& pos);
};

#endif // TREE_H
