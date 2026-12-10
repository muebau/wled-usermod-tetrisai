/******************************************************************************
  * @file           : gridbw.h
  * @brief          : contains the tetris grid as binary so black and white version
  ******************************************************************************
  * Copyright (c) muebau 2023
  * SPDX-License-Identifier: EUPL-1.2
  ******************************************************************************
*/

#ifndef TETRISAI_GRIDBW_H
#define TETRISAI_GRIDBW_H

#include <stdint.h>
#include <string.h>
#include "pieces.h"

namespace tetrisai {

// One bit per cell, one 32 bit mask per row (top to bottom), bit (width - 1 - x) is column x.
// The rows are not owned by the grid: the caller provides the memory (see TetrisAIGame::attach()).
class GridBW
{
private:
public:
    uint8_t width;
    uint8_t height;
    uint32_t* pixels;

    uint32_t fullLine() const
    {
        return width >= 32 ? UINT32_MAX : (1U << width) - 1;
    }

    // bit mask of row y of the shape when its left column is at column x
    uint32_t shapeRow(const PieceShape& shape, uint8_t y, uint8_t x) const
    {
        return (uint32_t)shape.rowBits[y] << (width - shape.width - x);
    }

    void placePiece(const PieceShape& shape, uint8_t x, uint8_t y)
    {
        for (uint8_t row = 0; row < shape.height; row++)
        {
            pixels[y + row] |= shapeRow(shape, row, x);
        }
    }

    // only valid for a piece that has been placed with placePiece() (it did not overlap anything)
    void erasePiece(const PieceShape& shape, uint8_t x, uint8_t y)
    {
        for (uint8_t row = 0; row < shape.height; row++)
        {
            pixels[y + row] &= ~shapeRow(shape, row, x);
        }
    }

    bool isLineFull(uint8_t y) const
    {
        return pixels[y] == fullLine();
    }

    bool hasFullLines(uint8_t firstRow = 0) const
    {
        for (uint8_t row = firstRow; row < height; row++)
        {
            if (isLineFull(row))
            {
                return true;
            }
        }
        return false;
    }

    void cleanupFullLines()
    {
        uint8_t offset = 0;

        //from "height - 1" to "0", so from bottom row to top
        for (uint8_t row = height; row-- > 0; )
        {
            //full line?
            if (isLineFull(row))
            {
                offset++;
                pixels[row] = 0x0;
                continue;
            }

            if (offset > 0)
            {
                pixels[row + offset] = pixels[row];
                pixels[row] = 0x0;
            }
        }
    }

    void reset()
    {
        memset(pixels, 0, height * sizeof(uint32_t));
    }
};

} // namespace tetrisai

#endif /* TETRISAI_GRIDBW_H */
