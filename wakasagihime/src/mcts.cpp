#include "mcts.h"

#include <cmath>
#include <limits>
#include <algorithm>

#include "../lib/helper.h"
#include "../lib/movegen.h"
#include "utils.h"

// ---------------- Node ----------------

void Node::updateScoreParams() {
    sqrtLogVisits = std::sqrt(std::log(visits));
    sqrtVisits = std::sqrt(visits);
    upperBoundVariance = (score / visits) * (1 - (score / visits));
}

double Node::nodeValue() const {
    if (visits == 0)
        return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited

    double avgScore = score / visits;
    double explorationTerm = parent->sqrtLogVisits / sqrtVisits;
    double ucbTunedVariance = upperBoundVariance + VARIANCE_CORRECTION * explorationTerm;

    return avgScore + EXPLORATION * explorationTerm * std::sqrt(std::min(ucbTunedVariance, MAX_UCB_VARIANCE));
}

// ---------------- MonteCarloTree ----------------

void MonteCarloTree::init(const Position& pos) {
    root = std::make_unique<Node>();
    root->status = Status::Ongoing;
    rootPos = pos;
}

Node* MonteCarloTree::selectBestScoreChild(Node *node) {
    Node* bestChild = nullptr;
    double bestValue = -std::numeric_limits<double>::infinity();

    for (auto &child : node->children) {
        double value = child->nodeValue();
        if (value > bestValue) {
            bestValue = value;
            bestChild = child.get();
        }
    }
    return bestChild;
}

void MonteCarloTree::expandChildren(Node *node, const Position& pos) {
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

double MonteCarloTree::simulate(Node *node, Position& pos) {
    switch (node->status) {
        case Status::RedWin:   return getRedScore(Red);
        case Status::BlackWin: return getRedScore(Black);
        case Status::Draw:     return getRedScore(Mystery);
        default: break;
    }
    int result = pos.simulate(strategy_random);
    Color winner = (result > 0) ? pos.due_up() : (result < 0) ? ~pos.due_up() : Mystery;
    return getRedScore(winner);
}

void MonteCarloTree::updateScore(Node *node, double redScore, int moreVisits) {
    node->visits += moreVisits;
    node->score += (node->player == Red) ? redScore : moreVisits - redScore;

    node->updateScoreParams();
}

void MonteCarloTree::iterate() {
    Position pos(rootPos);
    Node *node = root.get();

    // 1. Selection
    while (node->expanded) {
        node = selectBestScoreChild(node);
        pos.do_move(node->move);
    }

    if (node->status == Status::Unknown) {
        node->status = getStatus(pos.winner());
    }

    // 2. Expansion
    double totalRedScore = 0.0;
    int totalMoreVisits = 0;
    if (node->status == Status::Ongoing) {
        expandChildren(node, pos);

        // 3. Simulation
        for (auto &child : node->children) {
            pos.do_move(child->move);
            child->status = getStatus(pos.winner());

            double redScore = 0.0;
            for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
                redScore += simulate(child.get(), pos);
            }
            updateScore(child.get(), redScore, SIMULATIONS_PER_CHILD);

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
    while (node != nullptr) {
        updateScore(node, totalRedScore, totalMoreVisits);
        node = node->parent;
    }
}

Move MonteCarloTree::bestMove() const {
    Node *best = nullptr;
    for (auto &child : root->children) {
        if (best == nullptr || child->visits > best->visits) {
            best = child.get();
        }
    }
    return best->move;
}
