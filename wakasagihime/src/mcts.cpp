#include "mcts.h"

#include <cmath>
#include <limits>
#include <algorithm>

#include "../lib/helper.h"
#include "../lib/movegen.h"
#include "utils.h"

double MonteCarloTreeSearcher::ucbValue(const Node *node) {
    if (node->visits == 0)
        return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited

    double explorationTerm = node->parent->sqrtLogVisits / node->sqrtVisits;
    double ucbTunedVariance = node->upperBoundVariance + VARIANCE_CORRECTION * explorationTerm;

    return node->mean() + EXPLORATION * explorationTerm * std::sqrt(std::min(ucbTunedVariance, MAX_UCB_VARIANCE));
}

Node* MonteCarloTreeSearcher::selectBestScoreChild(const Node *node) {
    Node* bestChild = nullptr;
    double bestValue = -std::numeric_limits<double>::infinity();

    for (auto &child : node->children) {
        double value = ucbValue(child.get());
        if (value > bestValue) {
            bestValue = value;
            bestChild = child.get();
        }
    }
    return bestChild;
}

double MonteCarloTreeSearcher::transitionZScore(const Node *node) {
    if (node->parent == nullptr)
        return std::numeric_limits<double>::infinity();

    const Node *bestSibling = nullptr;
    for (auto &child : node->parent->children) {
        if (child.get() == node)
            continue;
        if (bestSibling == nullptr || child->visits > bestSibling->visits)
            bestSibling = child.get();
    }

    if (bestSibling == nullptr)
        return std::numeric_limits<double>::infinity();

    return nonInferZTest(node, bestSibling, SCORE_LOSS_TOLERANCE);
}

void MonteCarloTreeSearcher::init(const Position& pos) {
    tree.init(pos);
    expand(tree.root.get(), pos);
}

void MonteCarloTreeSearcher::expand(Node *node, const Position& pos) {
    MoveList moves(pos);
    node->children.reserve(moves.size());

    for (Move mv : moves) {
        auto childNode = std::make_unique<Node>();

        childNode->parent = node;
        childNode->player = pos.due_up();
        childNode->move = mv;
        node->children.push_back(std::move(childNode));
    }
    node->expanded = true;
}

double MonteCarloTreeSearcher::simulate(const Node *node, Position& pos) {
    switch (node->status) {
        case Status::RedWin:   return getRedScore(Red);
        case Status::BlackWin: return getRedScore(Black);
        case Status::Draw:     return getRedScore(Mystery);
        default: break;
    }

    int moveCount = 0;
    Color winner;
    while ((winner = pos.winner()) == NO_COLOR) {
        MoveList moves(pos);
        pos.do_move(strategy_random(moves));
        moveCount++;
    }

    for (; moveCount > 0; moveCount--)
        pos.undo_move();
    
    return getRedScore(winner);
}

void MonteCarloTreeSearcher::backpropagate(Node *node, double redScore, int moreVisits) {
    while (node != nullptr) {
        node->updateScore(redScore, moreVisits);
        node = node->parent;
    }
}

bool MonteCarloTreeSearcher::hasConverged(int maxIterations) const {
    const Node *root = tree.root.get();
    if (root->visits < maxIterations / 2)
        return false;

    const Node *best = nullptr;
    const Node *secondBest = nullptr;
    for (auto &child : root->children) {
        if (best == nullptr || child->visits > best->visits) {
            secondBest = best;
            best = child.get();
        } else if (secondBest == nullptr || child->visits > secondBest->visits) {
            secondBest = child.get();
        }
    }

    return secondBest != nullptr && best->visits - secondBest->visits > maxIterations - root->visits;
}

Move MonteCarloTreeSearcher::bestMove() const {
    const Node *best = nullptr;
    for (auto &child : tree.root->children) {
        if (best == nullptr || child->visits > best->visits) {
            best = child.get();
        }
    }
    return best->move;
}

void MonteCarloTreeSearcher::iterate() {
    Position pos(tree.rootPos);
    Node *node = tree.root.get();

    // 1. Selection
    while (node->expanded && !node->children.empty()) {
        node = selectBestScoreChild(node);
        pos.do_move(node->move);
    }

    if (node->status == Status::Unknown) {
        node->status = getStatus(pos.winner());
    }

    double zScore = transitionZScore(node);

    // 2. Expansion
    double totalRedScore = 0.0;
    int totalMoreVisits = 0;
    if (node->status == Status::Ongoing && node->visits >= MIN_EXPANSION_VISITS && zScore >= Z_SCORE_THRESHOLD) {
        expand(node, pos);

        // 3. Simulation
        for (auto &child : node->children) {
            pos.do_move(child->move);
            child->status = getStatus(pos.winner());

            double redScore = 0.0;
            for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
                redScore += simulate(child.get(), pos);
            }
            child->updateScore(redScore, SIMULATIONS_PER_CHILD);

            totalRedScore += redScore;
            totalMoreVisits += SIMULATIONS_PER_CHILD;

            pos.undo_move();
        }
    } else {
        for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
            totalRedScore += simulate(node, pos);
        }
        totalMoreVisits += SIMULATIONS_PER_CHILD;
    }

    // 4. Back-propagation
    backpropagate(node, totalRedScore, totalMoreVisits);
}
