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

constexpr int MAX_SIMULATIONS = 100000; // MCTS iterations per move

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

        MonteCarloTreeSearcher mcts;
        mcts.init(pos);
        
        std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        double timeLeft = pos.time_left() / 1000;
        while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < timeLeft - std::min(1.0, timeLeft * 0.95)) {
            mcts.iterate();
        }

        // while (mcts.simulationCount < MAX_SIMULATIONS && !mcts.hasConverged(MAX_SIMULATIONS)) {
        //     mcts.iterate();
        // }

        info << mcts.getBestMove();
    }
}

