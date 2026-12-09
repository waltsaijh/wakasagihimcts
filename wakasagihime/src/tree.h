#ifndef TREE_H
#define TREE_H

#include <cstdint>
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
    // PieceType piece = NO_PIECE; // The piece that made `move`

    double score = 0.0; // The total score of this node from simulations (from `player`'s view)
    double sumScoreSquared = 0.0; // The total squared score of this node from simulations (from `player`'s view)
    int visits = 0; // The number of simulations accounted to this node

    bool expanded = false; // Whether this node has been expanded (and generated children)
    Status status = Status::Unknown; // The status of the game at this node

    double pendingRedScore = 0.0;
    double pendingRedSquaredScore = 0.0;
    int pendingVisits = 0;

    // double amafPlayerScore = 0.0;
    // int amafVisits = 0;

    // Caches
    double sqrtVisits = 0.0;
    int childTotalVisits = 0;
    double sqrtLogChildTotalVisits = 0.0; // Sometimes child's visits
    double sampleVariance = 0.0; // Sample variance: mean of squared score minus squared of mean score

    double mean() const { return score / visits; }

    // Number of nodes currently alive, used to bound memory usage
    static inline int liveNodes = 0;
    Node() { liveNodes++; }
    ~Node() { liveNodes--; }

    void pendScore(double redScore, double redScoreSquared, int moreVisits);
    void updateScore(double redScore, double redScoreSquared, int moreVisits);
};

// The Monte-Carlo tree
struct MCT {
    std::unique_ptr<Node> root;
    Position rootPos;

    // Create a new (unexpanded) root for `pos`
    void init(const Position& pos);
};

#endif // TREE_H
