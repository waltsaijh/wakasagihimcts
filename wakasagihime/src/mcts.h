#ifndef MCTS_H
#define MCTS_H

#include "../lib/chess.h"
#include "../lib/types.h"
#include "tree.h"
#include "utils.h"

// UCB tuned w/ variances
constexpr double VARIANCE_CORRECTION = 1.41421356237309;
constexpr double MAX_UCB_VARIANCE = 0.25;
constexpr double EXPLORATION = 1;

// Progressive pruning
constexpr int MIN_PRUNING_VISITS = 50;
constexpr double PRUNING_FACTOR = 2.5;

// Expansion
constexpr int SIMULATIONS_PER_CHILD = 10;
constexpr int MIN_EXPANSION_VISITS = 30;

// Transition probability
constexpr double SCORE_LOSS_TOLERANCE = 0.15;
constexpr double Z_SCORE_THRESHOLD = 1.282;

class MonteCarloTreeSearcher {
    public:
    MCT tree;

    // Create a new root for `pos` and expand it
    void init(const Position& pos);
    void iterate();

    bool hasConverged(int maxIterations) const;
    Move bestMove() const;

    private:
    // Policies
    static double ucbValue(const Node *node);
    static Node* selectBestScoreChild(const Node *node);
    static double transitionZScore(const Node *node);

    // Tree operations
    static void expand(Node *node, const Position& pos);
    static double simulate(const Node *node, Position& pos);
    static void backpropagate(Node *node, double redScore, int moreVisits);
};

#endif // MCTS_H
