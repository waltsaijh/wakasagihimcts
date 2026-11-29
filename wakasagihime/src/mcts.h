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
constexpr double EXPLORATION = 1;

// Expansion
constexpr int SIMULATIONS_PER_CHILD = 10;
constexpr int MIN_EXPANSION_VISITS = 30;

// Transition probability
constexpr double SCORE_LOSS_TOLERANCE = 0.15;
constexpr double Z_SCORE_THRESHOLD = 1.282;

constexpr double RAVE_WEIGHT = 0.001;

class MonteCarloTreeSearcher {
    public:
    MCT tree;
    int simulationCount = 0;

    void init(const Position& pos);
    void iterate();

    bool hasConverged(int maxIterations) const;
    Move getBestMove() const;

    static double getUCB(const Node *node);
    static Node* getBestChild(const Node *node);
    static double getZScore(const Node *node);

    static void expand(Node *node, const Position& pos);
    static double simulate(const Node *node, Position& pos, std::vector<PlayerMove>& playoutsAtLeaf);
    static void updateAndPendToParent(Node *node);
    static void backPropagate(Node *node);
    static void backPropagateAMAF(Node *node, double redScore, std::vector<PlayerMove>& playoutsAtLeaf);
};

#endif // MCTS_H
