// Monte Carlo Tree Search
// ----------------------------------

#ifndef MCTS_H
#define MCTS_H

#include <memory>
#include <vector>

#include "../lib/chess.h"
#include "../lib/types.h"
#include "utils.h"

constexpr double VARIANCE_CORRECTION = 1.41421356237309;
constexpr double MAX_UCB_VARIANCE = 0.25;
constexpr double EXPLORATION = 1;

constexpr int SIMULATIONS_PER_CHILD = 10;

struct Node {
    Node* parent = nullptr; // The parent node
    std::vector<std::unique_ptr<Node>> children; // The child nodes

    Color player = NO_COLOR; // The player who made the move to reach this node
    Move move; // The move that led to this node

    double score = 0; // The total score of this node from simulations
    int visits = 0; // The number of times this node has been visited

    bool expanded = false; // Whether this node has been expanded (and generated children)
    Status status = Status::Unknown; // The status of the game at this node

    double sqrtLogVisits = 0.0;
    double sqrtVisits = 0.0;
    double upperBoundVariance = 0.0;

    void updateScoreParams();
    double nodeValue() const;
};

class MonteCarloTree {
    public:
    std::unique_ptr<Node> root;
    Position rootPos;

    void init(const Position& pos);
    void iterate();

    // The move to play: the most visited root child
    Move bestMove() const;
    void updateScore(Node *node, double redScore, int moreVisits);

    Node* selectBestScoreChild(Node *node);
    void expandChildren(Node *node, const Position& pos);
    double simulate(Node *node, Position& pos);
};

#endif
