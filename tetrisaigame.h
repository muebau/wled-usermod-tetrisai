/******************************************************************************
  * @file           : tetrisaigame.h
  * @brief          : main tetris functions
  ******************************************************************************
  * Copyright (c) muebau 2022
  * SPDX-License-Identifier: EUPL-1.2
  ******************************************************************************
*/

#ifndef TETRISAIGAME_H
#define TETRISAIGAME_H

#include <stdint.h>
#include <stddef.h>
#include "pieces.h"
#include "gridcolor.h"
#include "tetrisbag.h"
#include "tetrisai.h"

namespace tetrisai {

constexpr uint8_t HIDDEN_ROWS = 4; // rows on top of the grid where new pieces appear

// The game does not allocate memory. Its grids live in a buffer provided by the
// caller (see bufferSize() and attach()), so the whole game state can be copied
// with memcpy (WLED does that for transitions).
class TetrisAIGame
{
private:
    bool animateFallOfPiece(Piece* piece, bool skip)
    {
        if (skip || piece->y >= piece->landingY)
        {
            piece->y = piece->landingY;
            grid.gridBW.placePiece(piece->getShape(), piece->x, piece->landingY);
            grid.placePiece(piece, piece->x, piece->y);
            return false;
        }
        else
        {
            // eraese last drawing
            grid.erasePiece(piece, piece->x, piece->y);

            //move piece down
            piece->y++;

            // draw piece
            grid.placePiece(piece, piece->x, piece->y);

            return true;
        }
    }

public:
    uint8_t width;
    uint8_t height;
    uint8_t nLookAhead;
    TetrisBag bag;
    GridColor grid;
    TetrisAI ai;
    uint32_t* searchGrids;
    enum States { INIT, TEST_GAME_OVER, CLEAR_LINES, GET_NEXT_PIECE, FIND_BEST_MOVE, ANIMATE_MOVE, GAME_OVER } state;

    // bytes the caller has to provide for a game of this size
    static size_t bufferSize(uint8_t width, uint8_t height, uint8_t nLookAhead)
    {
        size_t rows = height + HIDDEN_ROWS;
        return rows * sizeof(uint32_t) * (1 + nLookAhead) + rows * width;
    }

    // seed: start of the random piece sequence, e.g. from a hardware random number generator
    void init(uint8_t width, uint8_t height, uint8_t nLookAhead, uint8_t* buffer, uint32_t seed)
    {
        this->width = width;
        this->height = height;
        this->nLookAhead = nLookAhead;
        grid.width = width;
        grid.height = height + HIDDEN_ROWS;
        grid.gridBW.width = width;
        grid.gridBW.height = height + HIDDEN_ROWS;
        attach(buffer);
        grid.reset();
        bag.init(nLookAhead, seed);
        ai.init();
        state = INIT;
    }

    // connects the game to its buffer: black and white grid, search grids for the AI, color grid.
    // Call before every use: the buffer may have been moved or copied since the last call.
    void attach(uint8_t* buffer)
    {
        size_t rows = height + HIDDEN_ROWS;
        grid.gridBW.pixels = reinterpret_cast<uint32_t*>(buffer);
        searchGrids = grid.gridBW.pixels + rows;
        grid.pixels = buffer + rows * sizeof(uint32_t) * (1 + nLookAhead);
    }

    bool animateFall(bool skip)
    {
        return animateFallOfPiece(&(bag.piecesQueue[0]), skip);
    }

    bool isGameOver()
    {
        //if there is something in the 4 lines of the hidden area the game is over
        return grid.gridBW.pixels[0] || grid.gridBW.pixels[1] || grid.gridBW.pixels[2] || grid.gridBW.pixels[3];
    }

    void poll()
    {
        switch (state)
        {
            case INIT:
                reset();
                state = TEST_GAME_OVER;
                break;
            case TEST_GAME_OVER:
                if (isGameOver())
                {
                    state = GAME_OVER;
                }
                else
                {
                    state = GET_NEXT_PIECE;
                }
                break;
            case CLEAR_LINES:
                grid.cleanupFullLines();
                state = TEST_GAME_OVER;
                break;
            case GET_NEXT_PIECE:
                bag.queuePiece();
                state = FIND_BEST_MOVE;
                break;
            case FIND_BEST_MOVE:
                if (!ai.searching)
                {
                    ai.startSearch(grid.gridBW, bag.piecesQueue, searchGrids);
                }
                // one move of the current piece per poll, so the caller can spread the search over several frames
                if (ai.searchStep(grid.gridBW.width, grid.gridBW.height, bag.piecesQueue, nLookAhead, searchGrids))
                {
                    state = ANIMATE_MOVE;
                }
                break;
            case ANIMATE_MOVE:
                if (!animateFall(false))
                {
                    // complete lines are removed before the game over test: a piece that sticks
                    // into the hidden rows does not end the game if its lines are cleared
                    state = CLEAR_LINES;
                }
                break;
            case GAME_OVER:
                state = INIT;
                break;
        }
    }

    void reset()
    {
        grid.reset();
        bag.reset();
        ai.searching = false;
    }
};

} // namespace tetrisai

#endif /* TETRISAIGAME_H */
