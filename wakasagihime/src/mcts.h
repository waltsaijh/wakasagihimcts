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
constexpr double SCORE_LOSS_TOLERANCE = 0.1;
constexpr double Z_SCORE_THRESHOLD = 1.282;

// Early playout termination: score of a side that can no longer lose
constexpr double SAFE_SIDE_SCORE = 0.6;

// constexpr double RAVE_WEIGHT = 0.001;

class MonteCarloTreeSearcher {
    public:
    MCT tree;
    int simulationCount = 0;
    // Whether a side already cannot lose at the root; no early termination for it then
    bool rootSafeRed = false;
    bool rootSafeBlack = false;

    void init(const Position& pos);
    void moveRoot(const Position& pos, const Move& move);
    bool tryRerootByReplyMove(const Position& pos);
    void iterate();

    bool hasConverged(int maxIterations) const;
    Move getBestMove() const;

    static double getUCB(const Node *node);
    static Node* getBestChild(const Node *node);
    static double getZScore(const Node *node);

    static void expand(Node *node, const Position& pos);
    double simulate(const Node *node, Position& pos) const;
    static void updateAndPendToParent(Node *node);
    static void backPropagate(Node *node);
    // static void backPropagateAMAF(Node *node, double redScore, std::vector<PlayerMove>& playoutsAtLeaf);
};

#endif // MCTS_H
