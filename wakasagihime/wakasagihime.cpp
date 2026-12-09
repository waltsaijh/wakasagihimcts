// Wakasagihime
// Plays Chinese Dark Chess (Banqi)!

#include <memory>
#include <sstream>
#include <chrono>

#include "lib/chess.h"
#include "lib/helper.h"
#include "lib/marisa.h"
#include "lib/movegen.h"
#include "lib/types.h"
#include "src/mcts.h"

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

constexpr int MAX_SIMULATIONS = 100000; // MCTS iterations per move (unused)

// le fishe --> wtw
int main()
{
    std::string line;
    
    // The tree are not thrown away, hope we can have the info accumulated
    MonteCarloTreeSearcher mcts;

    /* read input board state */
    while (std::getline(std::cin, line)) {
        Position pos(line);
        MoveList moves(pos);

        if (pos.time_left() < 0) {
            continue;
        }

        if (moves.size() == 1) {
            info << moves[0];
            continue;
        }

        // When the opponent did one move, find the move done by opponent using a brute-force search;
        // Throw it away iff the move is somehow not found or not valid
        if (!mcts.tryRerootByReplyMove(pos))
            mcts.init(pos);
        
        std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        double timeLeft = pos.time_left() / 1000;
        while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < timeLeft - 0.5) { // Iterate until 0.5 second left
            mcts.iterate();
        }

        // Update position since MCT needs it
        Move move = mcts.getBestMove();
        pos.do_move(move);
        
        // Reroot based on my move
        mcts.moveRoot(pos, move);

        info << move;
    }
}

