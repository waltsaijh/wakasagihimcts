// Chinese Dark Chess: move generation
// ----------------------------------
// This is literally Stockfish

#include "movegen.h"
#include "chess.h"
#include "types.h"

Move *generate_flips(const Position &pos, Move *moveList)
{
    for (Square sq : BoardIter(pos.pieces(Hidden))) {
        *moveList++ = Move(sq, sq);
    }
    return moveList;
}

Move *generate_moves(const Color c, const PieceType pt, const Position &pos, Move *moveList)
{
    Board bb = pos.pieces(c, pt);
    if (bb == 0) {
        return moveList;
    }

    Board pieces = pos.pieces();
    Board target = pos.subordinates(c, pt) | ~pieces;
    for (Square from : BoardIter(bb)) {
        Board attacks = attacks_bb(pt, from, pieces) & target;
        for (Square to : BoardIter(attacks)) {
            *moveList++ = Move(from, to);
        }
    }
    return moveList;
}

Move *generate_pt(const Color c, const PieceType pt, const Position &pos, Move *moveList)
{
    if (pt == Hidden) {
        return generate_flips(pos, moveList);
    }
    return generate_moves(c, pt, pos, moveList);
}

// Optimized wrapper that generates all moves
Move *generate_all(const Color c, const Position &pos, Move *moveList)
{
    Board blacklist = pos.pieces(c) | pos.pieces(Hidden, Duck);
    for (PieceType pt = General; pt <= Horse; pt += 1) {
        Board pcs  = pos.pieces(c, pt);
        Board mask = pt == General ? blacklist | pos.pieces(~c, Soldier) : blacklist;
        for (Square from : BoardIter(pcs)) {
            // since there's no cannon case here we use the PseudoAttacks table directly
            for (Square to : BoardIter(PseudoAttacks[from] & ~mask)) {
                *moveList++ = Move(from, to);
            }
        }
        blacklist |= pos.pieces(~c, pt);
    }

    // Cannons
    {
        Board cannons = pos.pieces(c, Cannon);
        Board mask    = pos.pieces(c) | pos.pieces(Hidden);
        for (Square from : BoardIter(cannons)) {
            Board dests = attacks_bb(Cannon, from, pos.pieces()) & ~mask;
            for (Square to : BoardIter(dests)) {
                *moveList++ = Move(from, to);
            }
        }
        blacklist |= pos.pieces(~c, Cannon);
    }

    // Soldiers
    {
        Board soldiers = pos.pieces(c, Soldier);
        Board mask     = blacklist & ~pos.pieces(~c, General);
        for (Square from : BoardIter(soldiers)) {
            Board dests = PseudoAttacks[from] & ~mask;
            for (Square to : BoardIter(PseudoAttacks[from] & ~mask)) {
                *moveList++ = Move(from, to);
            }
        }
    }
    return moveList;
}

Move *generate(
    const Position &pos,
    const MoveType m,
    const Color c,
    const PieceType pieceType,
    Move *moveList
)
{
    assert(pieceType < SHOWN_PIECE_TYPE_NB || pieceType == ALL_PIECES);

    Color c_fin      = c == Mystery ? pos.due_up() : c;
    PieceType pt_fin = m == Flipping ? Hidden : pieceType;

    if (pt_fin == ALL_PIECES) {
        moveList = generate_all(c_fin, pos, moveList);
        if (m == All) {
            moveList = generate_pt(c_fin, Hidden, pos, moveList);
        }
        return moveList;
    } else {
        return generate_pt(c_fin, pt_fin, pos, moveList);
    }
}
