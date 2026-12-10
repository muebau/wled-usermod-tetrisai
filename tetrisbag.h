/******************************************************************************
  * @file           : tetrisbag.h
  * @brief          : the tetris implementation of a random piece generator
  ******************************************************************************
  * Copyright (c) muebau 2022
  * SPDX-License-Identifier: EUPL-1.2
  ******************************************************************************
*/

#ifndef TETRISAI_TETRISBAG_H
#define TETRISAI_TETRISBAG_H

#include <stdint.h>
#include "pieces.h"

namespace tetrisai {

constexpr uint8_t MAX_LOOK_AHEAD = 3; // number of pieces known to the AI, the current one included

class TetrisBag
{
private:
    // xorshift32: the game has its own random numbers, so other code using rand() is
    // not affected and a byte copy of the game continues with the same pieces
    uint32_t nextRandom()
    {
        randomState ^= randomState << 13;
        randomState ^= randomState >> 17;
        randomState ^= randomState << 5;
        return randomState;
    }

public:
    uint8_t queueLength;
    uint8_t bagIdx;
    uint8_t bag[numPieces];
    Piece piecesQueue[MAX_LOOK_AHEAD];
    uint32_t randomState;

    void init(uint8_t queueLength, uint32_t seed)
    {
        this->queueLength = queueLength;
        randomState = seed ? seed : 0x9e3779b9; // xorshift never leaves the state 0
        reset();
    }

    void shuffleBag()
    {
        uint8_t temp;
        uint8_t swapIdx;
        for (int index = numPieces - 1; index > 0; index--)
        {
            //get candidate to swap (Fisher-Yates: the piece may also stay in place)
            swapIdx = nextRandom() % (index + 1);

            //swap it!
            temp = bag[swapIdx];
            bag[swapIdx] = bag[index];
            bag[index] = temp;
        }
    }

    Piece getNextPiece()
    {
        bagIdx++;
        if (bagIdx >= numPieces)
        {
            shuffleBag();
            bagIdx = 0;
        }
        return Piece(bag[bagIdx]);
    }

    void queuePiece()
    {
        //move queue to left
        for (uint8_t i = 1; i < queueLength; i++) {
            piecesQueue[i - 1] = piecesQueue[i];
        }
        piecesQueue[queueLength - 1] = getNextPiece();
    }

    void reset()
    {
        //will shuffle the bag at first use
        bagIdx = numPieces - 1;

        for (uint8_t bagIndex = 0; bagIndex < numPieces; bagIndex++)
        {
            bag[bagIndex] = bagIndex;
        }

        //will init the queue
        for (uint8_t index = 0; index < queueLength; index++)
        {
            queuePiece();
        }
    }
};

} // namespace tetrisai

#endif /* TETRISAI_TETRISBAG_H */
