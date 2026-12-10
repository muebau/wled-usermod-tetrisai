/******************************************************************************
  * @file           : rating.h
  * @brief          : contains the tetris rating of a grid
  ******************************************************************************
  * Copyright (c) muebau 2022
  * SPDX-License-Identifier: EUPL-1.2
  ******************************************************************************
*/

#ifndef TETRISAI_RATING_H
#define TETRISAI_RATING_H

#include <stdint.h>

namespace tetrisai {

constexpr uint8_t MAX_GRID_WIDTH = 32; // grid rows are stored as 32 bit masks

// The metrics of the heuristic for one grid. The column heights are kept, so
// placing a piece can update the rating without scanning the grid.
struct Rating
{
    uint8_t columnHeights[MAX_GRID_WIDTH];
    uint16_t aggregatedHeight;
    uint16_t holes;
    uint16_t bumpiness;
};

} // namespace tetrisai

#endif /* TETRISAI_RATING_H */
