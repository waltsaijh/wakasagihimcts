#include "mcts.h"

#include <cmath>
#include <limits>

#include "../lib/helper.h"
#include "../lib/movegen.h"

// ---------------- Node ----------------

void Node::addVisit(int moreVisits) {
    visits += moreVisits;
    sqrtLogVisits = std::sqrt(std::log(visits));
    sqrtVisits = std::sqrt(visits);
}

double Node::nodeValue(double explorationParam) const {
    if (visits == 0)
        return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited

    double avgScore = score / visits;
    double explorationTerm = explorationParam * parent->sqrtLogVisits / sqrtVisits;

    return avgScore + explorationTerm;
}

// ---------------- MonteCarloTree ----------------

void MonteCarloTree::init(const Position& pos) {
    root = std::make_unique<Node>();
    root->status = Status::Ongoing;
    rootPos = pos;
}

double MonteCarloTree::redScoreOf(Color winner) {
    if (winner == Red) return 1.0;
    if (winner == Mystery) return 0.5;
    return 0.0;
}

Status MonteCarloTree::toStatus(Color winner) {
    switch (winner) {
        case Red:     return Status::RedWin;
        case Black:   return Status::BlackWin;
        case Mystery: return Status::Draw;
        default:      return Status::Ongoing;
    }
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
        case Status::RedWin:   return redScoreOf(Red);
        case Status::BlackWin: return redScoreOf(Black);
        case Status::Draw:     return redScoreOf(Mystery);
        default: break;
    }
    int result = pos.simulate(strategy_random);
    Color winner = (result > 0) ? pos.due_up() : (result < 0) ? ~pos.due_up() : Mystery;
    return redScoreOf(winner);
}

void MonteCarloTree::backPropagate(Node *node, double redScore, int visits) {
    while (node != nullptr) {
        node->addVisit(visits);

        node->score += (node->player == Red) ? redScore : visits - redScore;
        node = node->parent;
    }
}

void MonteCarloTree::iterate() {
    Position pos(rootPos);
    Node *node = root.get();

    // 1. Selection: descend by UCB until reaching an unexpanded node
    while (node->expanded) {
        node = selectBestScoreChild(node);
        pos.do_move(node->move);
    }
    if (node->status == Status::Unknown) {
        node->status = toStatus(pos.winner());
    }

    // 2. Expansion: on the second visit (a new leaf gets one playout first)
    if (node->status == Status::Ongoing && (node->visits > 0 || node == root.get())) {
        expandChildren(node, pos);
        node = selectBestScoreChild(node);
        pos.do_move(node->move);
        node->status = toStatus(pos.winner());
    }

    // 3. Simulation
    double redScore = simulate(node, pos);

    // 4. Backpropagation
    backPropagate(node, redScore, 1);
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
