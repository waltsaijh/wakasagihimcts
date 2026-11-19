// Wakasagihime
// Plays Chinese Dark Chess (Banqi)!

#include <sstream>
#include "../../wakasagihime/lib/chess.h"
#include "../../wakasagihime/lib/helper.h"
#include "../../wakasagihime/lib/marisa.h"
#include "../../wakasagihime/lib/movegen.h"
#include "../../wakasagihime/lib/types.h"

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

// le fishe
// main() function for use as an adjudicator
int main()
{
    std::string line;
    std::string command;

    Position *pos = nullptr;
    Move mv;
    WinCon wc;

    while (std::getline(std::cin, line)) {
        std::istringstream iss(line);
        iss >> command;

        // START <mode>
        // mode: 0: all face up, 1: all hidden, 2: custom
        if (command.compare("START") == 0) {
            int mode;
            std::string custom_start;

            if (!(iss >> mode)) {
                info << "ERR Bad Command\n";
                continue;
            }
            if (mode > 1 && !(iss >> custom_start)) {
                info << "ERR Bad Command\n";
                continue;
            }
            if (pos != nullptr) {
                delete pos;
            }

            if (mode > 1) {
                pos = new Position(custom_start);
            } else {
                pos = new Position();
                pos->add_collection();
                pos->setup(mode);
            }
            info << "OK\n";

            continue;
        }

        // STATE
        if (command.compare("STATE") == 0) {
            if (pos == nullptr) {
                info << "ERR Run START first\n";
                continue;
            }

            std::string bag = "";
            for (Piece &p : pos->get_collection()) {
                bag += (char)p;
            }

            Color winner = pos->winner(&wc);
            switch (winner) {
                case NO_COLOR:
                info << "IN-PLAY\n\n" << pos->toFEN();
                break;

                case Red:
                info << "RED WINS\n" << wc.to_string() << "\n" << pos->toFEN();
                break;

                case Black:
                info << "BLACK WINS\n" << wc.to_string() << "\n" << pos->toFEN();
                break;

                case Mystery:
                info << "DRAW\n" << wc.to_string() << "\n" << pos->toFEN();
                break;

                default:
                info << "ERR Wakasagi hurt herself in confusion\n";
                return 1;
            }

            info << "\n" << bag << "\n" << pos->drawCounter() << "\nOK\n";
            continue;
        }

        // MOVE <from> <to> / FLIP <square>
        if (command.compare("MOVE") == 0 || command.compare("FLIP") == 0) {
            if (pos == nullptr) {
                info << "ERR Run START first\n";
                continue;
            }

            std::istringstream iss_again(line);
            if (!(iss_again >> mv)) {
                info << "ERR Invalid Move Format\n";
                continue;
            }
            pos->do_move(mv);
            info << "OK\n";
            continue;
        }

        // QUIT
        if (command.compare("QUIT") == 0) {
            if (pos != nullptr) {
                delete pos;
            }
            info << "BYE\n";
            return 0;
        }

        info << "ERR Unknown command\n";
    }
}
