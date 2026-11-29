#include "mcts.h"

#include <cmath>
#include <limits>
#include <algorithm>
#include <cstring>

#include "../lib/helper.h"
#include "../lib/movegen.h"
#include "utils.h"

static bool playoutCache[2][1024] = { { false } };

double MonteCarloTreeSearcher::getUCB(const Node *node) {
    if (node->visits == 0)
        return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited

    double explorationTerm = node->parent->sqrtLogChildTotalVisits / node->sqrtVisits;
    double ucbTunedVariance = node->sampleVariance + VARIANCE_CORRECTION * explorationTerm;

    double nodeMean = node->mean();
    double amafMean = node->amafVisits > 0 ? node->amafPlayerScore / node->amafVisits : 0.0;
    double ucbExploration = EXPLORATION * explorationTerm * std::sqrt(std::min(ucbTunedVariance, MAX_UCB_VARIANCE));

    double visitsDouble = node->visits;
    double beta = 1 / (1 + visitsDouble / node->amafVisits + 4 * visitsDouble * RAVE_WEIGHT);

    return (1 - beta) * nodeMean + beta * amafMean + ucbExploration;
}

Node* MonteCarloTreeSearcher::getBestChild(const Node *node) {
    Node* bestChild = nullptr;
    double bestValue = -std::numeric_limits<double>::infinity();

    for (auto &child : node->children) {
        double value = getUCB(child.get());
        if (value > bestValue) {
            bestValue = value;
            bestChild = child.get();
        }
    }
    return bestChild;
}

double MonteCarloTreeSearcher::getZScore(const Node *node) {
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

    return nonInferiorityZTest(node, bestSibling, SCORE_LOSS_TOLERANCE);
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

double MonteCarloTreeSearcher::simulate(const Node *node, Position& pos, std::vector<PlayerMove>& playouts) {
    switch (node->status) {
        case Status::RedWin:   return getRedScore(Red);
        case Status::BlackWin: return getRedScore(Black);
        case Status::Draw:     return getRedScore(Mystery);
        default: break;
    }

    double redScore;
    int moveCount = 0;
    while (true) {
        if (pos.drawCounter() >= 30) {
            redScore = getRedScore(Mystery);
            break;
        }

        Color winner;
        MoveList moves(pos);
        if ((winner = getLAMIWinner(pos, moves)) != NO_COLOR) {
            redScore = getRedScore(winner);
            break;
        }

        Move mv = strategy_random(moves);
        playouts.push_back({pos.due_up(), mv});
        pos.do_move(mv);
        moveCount++;
    }

    for (; moveCount > 0; moveCount--)
        pos.undo_move();
    return redScore;
}

void MonteCarloTreeSearcher::updateAndPendToParent(Node *node) {
    if (node->pendingVisits == 0)
        return;
    
    node->parent->updateScore(node->pendingRedScore, node->pendingRedSquaredScore, node->pendingVisits);
    node->parent->pendScore(node->pendingRedScore, node->pendingRedSquaredScore, node->pendingVisits);
    
    node->pendingRedScore = 0;
    node->pendingVisits = 0;
    node->pendingRedSquaredScore = 0;
}

void MonteCarloTreeSearcher::backPropagate(Node *node) {
    if (node->pendingVisits == 0)
        return;
    
    Node *currNode = node->parent;
    while (currNode != nullptr) {
        currNode->updateScore(node->pendingRedScore, node->pendingRedSquaredScore, node->pendingVisits);
        currNode = currNode->parent;
    }

    node->pendingRedScore = 0;
    node->pendingVisits = 0;
    node->pendingRedSquaredScore = 0;
}

void MonteCarloTreeSearcher::backPropagateAMAF(Node *node, double redScore, std::vector<PlayerMove>& playoutsAtLeaf) {
    std::memset(playoutCache, false, sizeof(playoutCache));
    
    for (PlayerMove& pm : playoutsAtLeaf) {
        playoutCache[pm.player][uint16_t(pm.move) & 0x3FF] = true;
    }

    Node *leafNode = node;
    while (leafNode != nullptr) {
        for (auto& child : leafNode->children) {
            if (playoutCache[child->player][uint16_t(child->move) & 0x3FF]) {
                child->amafVisits += 1;
                child->amafPlayerScore += (child->player == Red) ? redScore : 1.0 - redScore;
            }
        }
        if (leafNode->parent != nullptr)
            playoutCache[leafNode->player][uint16_t(leafNode->move) & 0x3FF] = true;
        leafNode = leafNode->parent;
    }
}

bool MonteCarloTreeSearcher::hasConverged(int maxIterations) const {
    const Node *root = tree.root.get();
    if (simulationCount < maxIterations / 2)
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

    return secondBest != nullptr && best->visits - secondBest->visits > maxIterations - simulationCount;
}

Move MonteCarloTreeSearcher::getBestMove() const {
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
        node = getBestChild(node);
        pos.do_move(node->move);
    }

    if (node->status == Status::Unknown) {
        node->status = getStatus(pos.winner());
    }

    // 2. Expansion
    std::vector<PlayerMove> playoutsAtLeaf;
    if (node->status == Status::Ongoing
        && node->visits >= MIN_EXPANSION_VISITS
        && getZScore(node) >= Z_SCORE_THRESHOLD) {
        expand(node, pos);

        // 3. Simulation
        for (auto &child : node->children) {
            pos.do_move(child->move);
            child->status = getStatus(pos.winner());

            double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
            for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
                playoutsAtLeaf.clear();

                auto redScore = simulate(child.get(), pos, playoutsAtLeaf);
                totalRedScore += redScore;
                totalRedScoreSquared += redScore * redScore;
                
                backPropagateAMAF(child.get(), redScore, playoutsAtLeaf);
            }
            
            child->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
            child->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);

            updateAndPendToParent(child.get());
            pos.undo_move();
        }
        backPropagate(node);
        simulationCount += SIMULATIONS_PER_CHILD * node->children.size();
    }
    else // haha C# go brrr
    {
        double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
        for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
            playoutsAtLeaf.clear();

            auto redScore = simulate(node, pos, playoutsAtLeaf);
            totalRedScore += redScore;
            totalRedScoreSquared += redScore * redScore;

            backPropagateAMAF(node, redScore, playoutsAtLeaf);
        }
        
        node->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
        node->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);

        // if (node->status != Status::Ongoing)
        backPropagate(node);

        simulationCount += SIMULATIONS_PER_CHILD;
    }
}
