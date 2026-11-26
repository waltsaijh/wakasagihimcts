// Monte Carlo Tree Search
// ----------------------------------

#ifndef MCTS_H
#define MCTS_H

#include <cstdint>
#include <memory>
#include <vector>

#include "../lib/chess.h"
#include "../lib/types.h"

constexpr double SQRT_2 = 1.41421356237309;

enum class Status : uint8_t { Unknown, Ongoing, RedWin, BlackWin, Draw };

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

    void addVisit(int moreVisits);

    // Calculate the UCB score for this node
    double nodeValue(double explorationParam = SQRT_2) const;
};

class MonteCarloTree {
    public:
    std::unique_ptr<Node> root;
    Position rootPos;

    void init(const Position& pos);
    void iterate();

    // The move to play: the most visited root child
    Move bestMove() const;

    private:
    static double redScoreOf(Color winner);
    static Status toStatus(Color winner);

    Node* selectBestScoreChild(Node *node);
    void expandChildren(Node *node, const Position& pos);
    double simulate(Node *node, Position& pos);
    void backPropagate(Node *node, double redScore, int visits);
};

#endif
