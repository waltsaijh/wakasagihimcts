// Wakasagihime
// Plays Chinese Dark Chess (Banqi)!

#include <cmath>
#include <limits>
#include <memory>
#include <sstream>
#include <vector>
#include "lib/chess.h"
#include "lib/helper.h"
#include "lib/marisa.h"
#include "lib/movegen.h"
#include "lib/types.h"

// Girls are preparing...
__attribute__((constructor)) void prepare()
{
    // Prepare the distance table
    for (Square i = SQ_A1; i < SQUARE_NB; i += 1) {
        for (Square j = SQ_A1; j < SQUARE_NB; j += 1) {
            SquareDistance[i][j] = distance<Rank>(i, j) + distance<File>(i, j);
        }
    }

    // Prepare the attack table (regular)
    Direction dirs[4] = { NORTH, SOUTH, EAST, WEST };
    for (Square sq = SQ_A1; is_okay(sq); sq += 1) {
        Board a = 0;
        for (Direction d : dirs) {
            a |= safe_destination(sq, d);
        }
        PseudoAttacks[sq] = a;
    }

    // Prepare magic
    init_magic<Cannon>(cannonTable, cannonMagics);
}

constexpr int ITERATIONS = 20000; // MCTS iterations per move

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

    void refreshVisitCache() {
        sqrtLogVisits = std::sqrt(std::log(visits));
        sqrtVisits = std::sqrt(visits);
    }

    // Calculate the UCB score for this node
    double nodeValue(double explorationParam = 1.41421356) const {
        if (visits == 0)
            return std::numeric_limits<double>::infinity(); // Encourage exploration of unvisited
        
        double averageScore = score / visits;
        double explorationTerm = explorationParam * parent->sqrtLogVisits / sqrtVisits;
        return averageScore + explorationTerm;
    }
};

class Tree {
    public:
    std::unique_ptr<Node> root;
    Position rootPos;
    
    void init(const Position& pos) {
        root = std::make_unique<Node>();
        root->status = Status::Ongoing;
        rootPos = pos;
    }

    Node* selectBestScoreChild(Node *node) {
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

    void expandChildren(Node *node, const Position& pos) {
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

    // Score of one game for Red: win 1, draw 0.5, loss 0
    static double redScoreOf(Color winner) {
        if (winner == Red) return 1.0;
        if (winner == Mystery) return 0.5;
        return 0.0;
    }

    static Status toStatus(Color winner) {
        switch (winner) {
            case Red:     return Status::RedWin;
            case Black:   return Status::BlackWin;
            case Mystery: return Status::Draw;
            default:      return Status::Ongoing;
        }
    }

    // Returns Red's score: the known result if terminal, otherwise one random playout
    double simulate(Node *node, Position& pos) {
        switch (node->status) {
            case Status::RedWin:   return redScoreOf(Red);
            case Status::BlackWin: return redScoreOf(Black);
            case Status::Draw:     return redScoreOf(Mystery);
            default: break;
        }
        // pos.simulate() is relative to the side to move at the leaf
        int result = pos.simulate(strategy_random);
        Color winner = (result > 0) ? pos.due_up() : (result < 0) ? ~pos.due_up() : Mystery;
        return redScoreOf(winner);
    }

    // redScore: Red's total score over `visits` games
    void backPropagate(Node *node, double redScore, int visits) {
        while (node != nullptr) {
            node->visits += visits;
            // Each node is scored from its own player's point of view
            node->score += (node->player == Red) ? redScore : visits - redScore;

            node->refreshVisitCache();
            node = node->parent;
        }
    }

    void iterate() {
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

    // The move to play: the most visited root child
    Move bestMove() const {
        Node *best = nullptr;
        for (auto &child : root->children) {
            if (best == nullptr || child->visits > best->visits) {
                best = child.get();
            }
        }
        return best->move;
    }
};

// le fishe
int main()
{
    std::string line;    
    /* read input board state */
    while (std::getline(std::cin, line)) {
        Position pos(line);
        MoveList moves(pos);

        // NEW
        if (pos.time_left() < 0) {
            continue;
        }

        if (moves.size() == 1) {
            info << moves[0];
            continue;
        }

        Tree tree;
        tree.init(pos);
        for (int i = 0; i < ITERATIONS; i += 1) {
            tree.iterate();
        }
        /* output the move */
        info << tree.bestMove();
    }
}

