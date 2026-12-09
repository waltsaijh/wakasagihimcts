#include "mcts.h"

#include <array>
#include <cmath>
#include <limits>
#include <algorithm>
#include <cstring>
#include <vector>

#include "../lib/helper.h"
#include "../lib/movegen.h"
#include "utils.h"
#include "../lib/cdc.h"

// So that we can present a double with int
constexpr int CAPTURE_WEIGHT_SCALING_FACTOR = 100;
constexpr double PLAYOUT_K = 3;
//                                   G     A     E     R     H     C     S
constexpr double CAPTURE_VALUE[] = { 1.0,  0.6,  0.5,  0.4,  0.3,  0.5,  0.2 };

// Temperature formula: e^(kV); Converting it into integer since we use so-called "better" rng which produces an integer
static const std::array<int, Hidden + 1> captureWeight = [] {
    std::array<int, Hidden + 1> w;
    w.fill(CAPTURE_WEIGHT_SCALING_FACTOR);
    for (int t = General; t <= Soldier; t++)
        w[t] = (int)std::lround(CAPTURE_WEIGHT_SCALING_FACTOR * std::exp(PLAYOUT_K * CAPTURE_VALUE[t]));
    return w;
}();

// Weighted random choice for moves: capture move weight = captureWeight[:], normal move weight = CAPTURE_WEIGHT_SCALING_FACTOR
static Move pickPlayoutMove(const Position& pos, MoveList& moves) {
    int weights[MAX_MOVES];
    int total = 0, n = 0;
    for (Move mv : moves) {
        PieceType victim = pos.peek_piece_at(mv.to()).type;
        int w = (victim == NO_PIECE || mv.from() == mv.to()) ? CAPTURE_WEIGHT_SCALING_FACTOR : captureWeight[victim];
        weights[n++] = w;
        total += w;
    }
    int r = rng(total);
    for (int i = 0; ; i++) {
        r -= weights[i];
        if (r < 0) return moves[i];
    }
}

// UCB1-Tuned
double MonteCarloTreeSearcher::getUCB(const Node *node) {
    if (node->visits == 0)
        return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited

    double explorationTerm = node->parent->sqrtLogChildTotalVisits / node->sqrtVisits;
    double ucbTunedVariance = node->sampleVariance + VARIANCE_CORRECTION * explorationTerm;

    double nodeMean = node->mean();
    double ucbExploration = EXPLORATION * explorationTerm * std::sqrt(std::min(ucbTunedVariance, MAX_UCB_VARIANCE));

    return nodeMean + ucbExploration;
}

Node* MonteCarloTreeSearcher::getBestChild(const Node *node) {
    Node* bestChild = nullptr;
    double bestValue = -std::numeric_limits<double>::infinity();

    for (auto &child : node->children) {
        if (child->pruned)
            continue;
        double value = getUCB(child.get());
        if (value > bestValue) {
            bestValue = value;
            bestChild = child.get();
        }
    }
    return bestChild;
}

// double MonteCarloTreeSearcher::getZScore(const Node *node) {
//     if (node->parent == nullptr)
//         return std::numeric_limits<double>::infinity();
//
//     const Node *bestSibling = nullptr;
//     for (auto &child : node->parent->children) {
//         if (child.get() == node || child->pruned)
//             continue;
//         if (bestSibling == nullptr || child->visits > bestSibling->visits)
//             bestSibling = child.get();
//     }
//
//     if (bestSibling == nullptr)
//         return std::numeric_limits<double>::infinity();
//
//     return nonInferiorityZTest(node, bestSibling, SCORE_LOSS_TOLERANCE);
// }

void MonteCarloTreeSearcher::init(const Position& pos) {
    tree.init(pos);
    expand(tree.root.get(), pos);
}

void MonteCarloTreeSearcher::moveRoot(const Position& pos, const Move& move) {
    for (auto &child : tree.root->children) {
        if (child->move != move)
            continue;
    
        Node *newRoot = child.release();
        newRoot->parent = nullptr;

        tree.root.reset(newRoot);
        tree.rootPos = pos;
        return;
    }
}

bool MonteCarloTreeSearcher::tryRerootByReplyMove(const Position& pos) {
    if (!tree.root) return false; // No tree at first round

    for (auto &reply: tree.root->children) {
        tree.rootPos.do_move(reply->move);
        if (tree.rootPos.pieces(Red) == pos.pieces(Red) && tree.rootPos.pieces(Black) == pos.pieces(Black)) {
            moveRoot(pos, reply->move);
            return true;
        }

        tree.rootPos.undo_move();
    }
    return false;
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

double MonteCarloTreeSearcher::simulate(const Node *node, Position& pos) const {
    switch (node->status) {
        case Status::RedWin:   return getRedScore(pos, Red);
        case Status::BlackWin: return getRedScore(pos, Black);
        case Status::Draw:     return getRedScore(pos, Mystery);
        default: break;
    }

    double redScore;
    int moveCount = 0;
    while (true) {
        if (pos.drawCounter() >= 30) {
            redScore = getRedScore(pos, Mystery);
            break;
        }

        Color winner;
        MoveList moves(pos);
        if ((winner = getLAMIWinner(pos, moves)) != NO_COLOR) {
            redScore = getRedScore(pos, winner);
            break;
        }

        Move mv = pickPlayoutMove(pos, moves);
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

static double standardError(const Node *node) {
    return std::sqrt(node->sampleVariance / node->visits);
}

void MonteCarloTreeSearcher::progressivePrune(Node *node) {
    const int n = (int)node->children.size();
    
    double standardErrs[MAX_MOVES];
    std::fill(standardErrs, standardErrs + n, -1.0);

    int bestIndex = -1;
    double bestLowerScore = -std::numeric_limits<double>::infinity();
    
    // For each child, store the standard error to cache if it's valid in PP comparison
    for (int i = 0; i < n; i++) {
        const Node *child = node->children[i].get();
        if (child->pruned)
            continue;
        
        if (child->visits < PP_MIN_VISITS)
            continue;

        double se = standardError(child);
        if (se >= PP_SIGMA_EQUALITY)
            continue;
            
        standardErrs[i] = se;
        
        double lower = child->mean() - PP_RD * se;
        if (lower > bestLowerScore) {
            bestLowerScore = lower;
            bestIndex = i;
        }
    }
    // Soft pruning: even with a single active child, pruned children must still be rechecked
    if (bestIndex < 0)
        return;

    for (int i = 0; i < n; i++) {
        Node *child = node->children[i].get();
        if (i == bestIndex)
            continue;

        if (child->pruned) {
            // A pruned child's statistics are frozen; reactivate it once it is no longer statistically inferior,
            // with a margin (hysteresis) so children near the threshold do not flip back and forth
            if (child->mean() + PP_RD * standardError(child) >= bestLowerScore + PP_UNPRUNE_MARGIN)
                unprune(child);
        } else if (standardErrs[i] >= 0
                   && child->mean() + PP_RD * standardErrs[i] < bestLowerScore) {
            // Progressive pruning formula: If my upper score is worse than best lower score
            prune(child);
        }
    }
}

void MonteCarloTreeSearcher::prune(Node *node) {
    node->pruned = true;
    applyToAncestors(node, -1);
}

void MonteCarloTreeSearcher::unprune(Node *node) {
    node->pruned = false;
    applyToAncestors(node, +1);
}

// Add (sign = +1) or remove (sign = -1) the statistics of `node` to/from all of its ancestors
void MonteCarloTreeSearcher::applyToAncestors(Node *node, int sign) {
    int visits = node->visits;
    double redScore = (node->player == Red) ? node->score : visits - node->score;
    double redScoreSquared = (node->player == Red) ? node->sumScoreSquared : node->sumScoreSquared + visits - 2 * node->score;

    Node *parent = node->parent;
    parent->childTotalVisits += sign * visits;
    parent->sqrtLogChildTotalVisits = parent->childTotalVisits > 1 ? std::sqrt(std::log(parent->childTotalVisits)) : 0.0;

    // Back propagate the change
    for (Node *curr = parent; curr != nullptr; curr = curr->parent)
        curr->updateScore(sign * redScore, sign * redScoreSquared, sign * visits);
}

// Unused
bool MonteCarloTreeSearcher::hasConverged(int maxIterations) const {
    const Node *root = tree.root.get();
    if (simulationCount < maxIterations / 2)
        return false;

    const Node *best = nullptr;
    const Node *secondBest = nullptr;
    for (auto &child : root->children) {
        if (child->pruned)
            continue;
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
        if (child->pruned)
            continue;
        if (best == nullptr || child->visits > best->visits) {
            best = child.get();
        }
    }
    return best->move;
}

void MonteCarloTreeSearcher::iterate() {
    // Work on the root position in place and undo back to it at the end (avoids copying a Position per iteration)
    Position& pos = tree.rootPos;
    Node *node = tree.root.get();
    int depth = 0;

    // 1. Selection & Progressive Pruning
    while (node->expanded && !node->children.empty()) {
        progressivePrune(node);
        node = getBestChild(node);
        pos.do_move(node->move);
        depth++;
    }

    if (node->status == Status::Unknown) {
        node->status = getStatus(pos.winner());
    }

    // 2. Expansion: visit count (transition probs commented out)
    if (node->status == Status::Ongoing
        && node->visits >= MIN_EXPANSION_VISITS
        && Node::liveNodes < MAX_NODES
        // && getZScore(node) >= Z_SCORE_THRESHOLD
        ) {
        expand(node, pos);

        // 3. Simulation: all-ends-at-once + implementation #2 (some budget for each, then some budget for best score child)
        for (auto &child : node->children) {
            pos.do_move(child->move);
            child->status = getStatus(pos.winner());

            double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
            for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
                auto redScore = simulate(child.get(), pos);
                totalRedScore += redScore;
                totalRedScoreSquared += redScore * redScore;
            }
            
            child->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD); // Update my score
            child->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD); // Pend the propagation task

            updateAndPendToParent(child.get()); // Pend it to parent
            pos.undo_move();
        }

        // Extra budget are for the child with best score
        int extraBudget = (int)node->children.size() * (MAX_BUDGET_PER_CHILD - SIMULATIONS_PER_CHILD);
        for (int used = 0; used < extraBudget; used += SIMULATIONS_PER_CHILD) {
            Node *child = getBestChild(node);
            pos.do_move(child->move);

            double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
            for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
                auto redScore = simulate(child, pos);
                totalRedScore += redScore;
                totalRedScoreSquared += redScore * redScore;
            }

            child->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
            child->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
            updateAndPendToParent(child);
            pos.undo_move();
        }

        // Backpropagate the changes once after simulation
        backPropagate(node);
        simulationCount += MAX_BUDGET_PER_CHILD * node->children.size();
    }
    else // haha C# go brrr
    {
        double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
        for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
            auto redScore = simulate(node, pos);
            totalRedScore += redScore;
            totalRedScoreSquared += redScore * redScore;
        }
        
        node->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
        node->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);

        backPropagate(node);

        simulationCount += SIMULATIONS_PER_CHILD;
    }

    while (depth-- > 0)
        pos.undo_move();
}
