// Chinese Dark Chess: move generation
// ----------------------------------
// Still very Stockfishy but not entirely now

#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "types.h"
#include <algorithm>

// stockfish uses 256, so it's probably enough
constexpr int MAX_MOVES = 256;

/*
 * Generate legal moves.
 * @internal
 * @note    Use the MoveList class directly.
 */
Move *generate(const Position &pos, MoveType m, Color c, PieceType pieceType, Move *moveList);

class MoveList {
    private:
    Move moveList[MAX_MOVES], *last;

    public:
    /*
     * Generates and stores legal moves.
     *
     * @param   m   Type of moves to generate.
     *              Options: {All [default], Moving, Flipping}
     *              Setting this to Flipping is equivalent to setting _pt_ to Hidden.
     * @param   c   Color whose moves to generate.
     *              Defaults to the side to play.
     *              Ignored when generating flips.

     * @param   pos The position whose moves to generate.
     * @param   pt  Only generate moves for this piece type.
     *              Defaults to ALL_PIECES if not specified.
     */
    explicit MoveList(const Position &pos, MoveType m = All, Color c = Mystery)
      : last(generate(pos, m, c, ALL_PIECES, moveList))
    {}
    explicit MoveList(const Position &pos, PieceType pt, MoveType m = All, Color c = Mystery)
      : last(generate(pos, m, c, pt, moveList))
    {}

    /*
     * Generate moves and appends them to this MoveList.
     * The same moves may be added again, to remove them use deduplicate() below.
     * The capacity is 256 moves, exceeding this number is undefined behaviour.
     *
     * @param   Same as above, but _pt_ must be specified.
     */
    void extend_moves(const Position &pos, PieceType pt, MoveType m = All, Color c = Mystery)
    {
        last = generate(pos, m, c, pt, (Move *)end());
    }

    /*
     * Removes duplicate moves from this MoveList.
     * This changes the orders of the moves arbitrarily.
     * @note    This showcases the ability to use functions like std::sort
     *          on MoveList, for more examples see lib/helper.h
     */
    void deduplicate()
    {
        std::sort(this->begin(), this->end());
        last = std::unique(this->begin(), this->end());
    }

    /*
     * Index the MoveList like an array.
     */
    constexpr Move operator[](size_t index) { return moveList[index]; }

    Move *begin() { return moveList; }
    Move *end() { return last; }
    const Move *begin() const { return moveList; }
    const Move *end() const { return last; }
    size_t size() const { return last - moveList; }
};

#endif