#ifndef MCTS_H
#define MCTS_H

#include <vector>

#include "../lib/chess.h"
#include "../lib/types.h"
#include "tree.h"
#include "utils.h"

// UCB tuned w/ variances
constexpr double VARIANCE_CORRECTION = 1.41421356237309;
constexpr double MAX_UCB_VARIANCE = 0.25;
constexpr double EXPLORATION = 0.5;

// Expansion
constexpr int SIMULATIONS_PER_CHILD = 5;
constexpr int MAX_BUDGET_PER_CHILD = 20;
constexpr int MIN_EXPANSION_VISITS = 20;
// Stop growing the tree beyond this (about 200 MB; the memory limit is 400 MB)
constexpr int MAX_NODES = 1500000;

// Transition probability
// constexpr double SCORE_LOSS_TOLERANCE = 0.1;
// constexpr double Z_SCORE_THRESHOLD = 1.282;

// Progressive pruning (soft): a child is cut once its [mean - RD*sigma, mean + RD*sigma] lies
// entirely below a sibling's, where sigma is the standard error of the mean
constexpr int PP_MIN_VISITS = 1000;
constexpr double PP_RD = 3.0;
constexpr double PP_SIGMA_EQUALITY = 0.01; // Only children with sigma below this are compared
constexpr double PP_UNPRUNE_MARGIN = 0.005; // Hysteresis: a pruned child is reactivated only once it clears the cut by this much

class MonteCarloTreeSearcher {
    public:
    MCT tree;
    int simulationCount = 0;

    void init(const Position& pos);
    void moveRoot(const Position& pos, const Move& move);
    bool tryRerootByReplyMove(const Position& pos);
    void iterate();

    bool hasConverged(int maxIterations) const;
    Move getBestMove() const;

    static double getUCB(const Node *node);
    static Node* getBestChild(const Node *node);
    // static double getZScore(const Node *node);

    static void expand(Node *node, const Position& pos);
    double simulate(const Node *node, Position& pos) const;
    static void updateAndPendToParent(Node *node);
    static void backPropagate(Node *node);
    static void progressivePrune(Node *node);
    static void prune(Node *node);
    static void unprune(Node *node);
    static void applyToAncestors(Node *node, int sign);
};

#endif // MCTS_H
