/******************************************************************************
  * @file           : gridcolor.h
  * @brief          : contains the tetris grid as 8bit indexed color version
  ******************************************************************************
  * Copyright (c) muebau 2023
  * SPDX-License-Identifier: EUPL-1.2
  ******************************************************************************
*/

#ifndef TETRISAI_GRIDCOLOR_H
#define TETRISAI_GRIDCOLOR_H
#include <stdint.h>
#include <string.h>
#include "gridbw.h"

namespace tetrisai {

// One color index per cell (0 = empty), plus the black and white version of the grid.
// The pixels are not owned by the grid: the caller provides the memory (see TetrisAIGame::attach()).
class GridColor
{
private:
public:
    uint8_t width;
    uint8_t height;
    GridBW gridBW;
    uint8_t* pixels;

    void placePiece(const Piece* piece, uint8_t x, uint8_t y)
    {
        const PieceShape& shape = piece->getShape();
        uint8_t colorIndex = piece->getColorIndex();
        for (uint8_t pieceY = 0; pieceY < shape.height; pieceY++)
        {
            for (uint8_t pieceX = 0; pieceX < shape.width; pieceX++)
            {
                if (shape.getPixel(pieceX, pieceY))
                {
                    *getPixel(x + pieceX, y + pieceY) = colorIndex;
                }
            }
        }
    }

    void erasePiece(const Piece* piece, uint8_t x, uint8_t y)
    {
        const PieceShape& shape = piece->getShape();
        for (uint8_t pieceY = 0; pieceY < shape.height; pieceY++)
        {
            for (uint8_t pieceX = 0; pieceX < shape.width; pieceX++)
            {
                if (shape.getPixel(pieceX, pieceY))
                {
                    *getPixel(x + pieceX, y + pieceY) = 0;
                }
            }
        }
    }

    void cleanupFullLines()
    {
        uint8_t offset = 0;
        //from "height - 1" to "0", so from bottom row to top
        for (uint8_t y = height; y-- > 0; )
        {
            if (gridBW.isLineFull(y))
            {
                offset++;
                for (uint8_t x = 0; x < width; x++)
                {
                    pixels[y * width + x] = 0;
                }
                continue;
            }

            if (offset > 0)
            {
                if (gridBW.pixels[y])
                {
                    for (uint8_t x = 0; x < width; x++)
                    {
                        pixels[(y + offset) * width + x] = pixels[y * width + x];
                        pixels[y * width + x] = 0;
                    }
                }
            }
        }
        gridBW.cleanupFullLines();
    }

    uint8_t* getPixel(uint8_t x, uint8_t y)
    {
        return &pixels[y * width + x];
    }

    void reset()
    {
        memset(pixels, 0, width * height);
        gridBW.reset();
    }
};

} // namespace tetrisai

#endif /* TETRISAI_GRIDCOLOR_H */
