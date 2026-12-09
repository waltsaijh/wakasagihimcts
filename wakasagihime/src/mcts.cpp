#include "mcts.h"

#include <array>
#include <cmath>
#include <limits>
#include <algorithm>
#include <cstring>

#include "../lib/helper.h"
#include "../lib/movegen.h"
#include "utils.h"
#include "../lib/cdc.h"

// Playout policy: P(move) proportional to exp(K * v), v = value of the captured piece (0 if no capture)
constexpr double PLAYOUT_K = 3;
//                                   G     A     E     R     H     C     S
constexpr double CAPTURE_VALUE[] = { 1.0,  0.6,  0.5,  0.4,  0.3,  0.5,  0.2 };

static const std::array<int, Hidden + 1> captureWeight = [] {
    std::array<int, Hidden + 1> w;
    w.fill(100);
    for (int t = General; t <= Soldier; t++)
        w[t] = (int)std::lround(100 * std::exp(PLAYOUT_K * CAPTURE_VALUE[t]));
    return w;
}();

static Move pickPlayoutMove(const Position& pos, MoveList& moves) {
    int weights[MAX_MOVES];
    int total = 0, n = 0;
    for (Move mv : moves) {
        PieceType victim = pos.peek_piece_at(mv.to()).type;
        int w = (victim == NO_PIECE || mv.from() == mv.to()) ? 100 : captureWeight[victim];
        weights[n++] = w;
        total += w;
    }
    int r = rng(total);
    for (int i = 0; ; i++) {
        r -= weights[i];
        if (r < 0) return moves[i];
    }
}

// static uint32_t playoutCache[SIDE_NB][Soldier + 1][1024] = {};
// static uint32_t playoutStamp = 0;

double MonteCarloTreeSearcher::getUCB(const Node *node) {
    if (node->visits == 0)
        return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited

    double explorationTerm = node->parent->sqrtLogChildTotalVisits / node->sqrtVisits;
    double ucbTunedVariance = node->sampleVariance + VARIANCE_CORRECTION * explorationTerm;

    double nodeMean = node->mean();
    // double amafMean = node->amafVisits > 0 ? node->amafPlayerScore / node->amafVisits : 0.0;
    double ucbExploration = EXPLORATION * explorationTerm * std::sqrt(std::min(ucbTunedVariance, MAX_UCB_VARIANCE));

    // double visitsDouble = node->visits;
    // double beta = 1 / (1 + visitsDouble / node->amafVisits + 4 * visitsDouble * RAVE_WEIGHT);

    // return (1 - beta) * nodeMean + beta * amafMean + ucbExploration;
    return nodeMean + ucbExploration;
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
    rootSafeRed = cannotLose(pos, Red);
    rootSafeBlack = cannotLose(pos, Black);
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
    if (cannotLose(pos, Red) != rootSafeRed || cannotLose(pos, Black) != rootSafeBlack)
        return false;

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
        // childNode->piece = pos.peek_piece_at(mv.from()).type;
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

        // Material only changes on captures, so recheck only then
        if (moveCount == 0 || pos.drawCounter() == 0) {
            if (!rootSafeRed && cannotLose(pos, Red))     { redScore = SAFE_SIDE_SCORE; break; }
            if (!rootSafeBlack && cannotLose(pos, Black)) { redScore = 1 - SAFE_SIDE_SCORE; break; }
        }

        Move mv = pickPlayoutMove(pos, moves);
        // playouts.push_back({pos.due_up(), pos.peek_piece_at(mv.from()).type, mv});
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

// void MonteCarloTreeSearcher::backPropagateAMAF(Node *node, double redScore, std::vector<PlayerMove>& playoutsAtLeaf) {
//     playoutStamp++; // invalidates every entry of the previous playout, no clearing needed
//
//     for (PlayerMove& pm : playoutsAtLeaf) {
//         playoutCache[pm.player][pm.piece][uint16_t(pm.move) & 0x3FF] = playoutStamp;
//     }
//
//     Node *leafNode = node;
//     while (leafNode != nullptr) {
//         for (auto& child : leafNode->children) {
//             if (playoutCache[child->player][child->piece][uint16_t(child->move) & 0x3FF] == playoutStamp) {
//                 child->amafVisits += 1;
//                 child->amafPlayerScore += (child->player == Red) ? redScore : 1.0 - redScore;
//             }
//         }
//         if (leafNode->parent != nullptr)
//             playoutCache[leafNode->player][leafNode->piece][uint16_t(leafNode->move) & 0x3FF] = playoutStamp;
//         leafNode = leafNode->parent;
//     }
// }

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
    // Work on the root position in place and undo back to it at the end (avoids copying a Position per iteration)
    Position& pos = tree.rootPos;
    Node *node = tree.root.get();
    int depth = 0;

    // 1. Selection
    while (node->expanded && !node->children.empty()) {
        node = getBestChild(node);
        pos.do_move(node->move);
        depth++;
    }

    if (node->status == Status::Unknown) {
        node->status = getStatus(pos.winner());
    }

    // 2. Expansion
    // std::vector<PlayerMove> playoutsAtLeaf;
    if (node->status == Status::Ongoing
        && node->visits >= MIN_EXPANSION_VISITS
        && Node::liveNodes < MAX_NODES
        && getZScore(node) >= Z_SCORE_THRESHOLD) {
        expand(node, pos);

        // 3. Simulation
        for (auto &child : node->children) {
            pos.do_move(child->move);
            child->status = getStatus(pos.winner());

            double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
            for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
                // playoutsAtLeaf.clear();

                auto redScore = simulate(child.get(), pos);
                totalRedScore += redScore;
                totalRedScoreSquared += redScore * redScore;
                
                // backPropagateAMAF(child.get(), redScore, playoutsAtLeaf);
            }
            
            child->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
            child->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);

            updateAndPendToParent(child.get());
            pos.undo_move();
        }

        // Extra budget: N * (MAX_BUDGET_PER_CHILD - SIMULATIONS_PER_CHILD) playouts, allocated by UCB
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

        backPropagate(node);
        simulationCount += MAX_BUDGET_PER_CHILD * node->children.size();
    }
    else // haha C# go brrr
    {
        double totalRedScore = 0.0, totalRedScoreSquared = 0.0;
        for (int i = 0; i < SIMULATIONS_PER_CHILD; i += 1) {
            // playoutsAtLeaf.clear();

            auto redScore = simulate(node, pos);
            totalRedScore += redScore;
            totalRedScoreSquared += redScore * redScore;

            // backPropagateAMAF(node, redScore, playoutsAtLeaf);
        }
        
        node->updateScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);
        node->pendScore(totalRedScore, totalRedScoreSquared, SIMULATIONS_PER_CHILD);

        // if (node->status != Status::Ongoing)
        backPropagate(node);

        simulationCount += SIMULATIONS_PER_CHILD;
    }

    while (depth-- > 0)
        pos.undo_move();
}
