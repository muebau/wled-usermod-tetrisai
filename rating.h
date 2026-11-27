/******************************************************************************
  * @file           : rating.h
  * @brief          : contains the tetris rating of a grid
  ******************************************************************************
  * @attention
  *
  * Copyright (c) muebau 2022
  * All rights reserved.</center></h2>
  *
  ******************************************************************************
*/

#ifndef __RATING_H__
#define __RATING_H__

#include <stdint.h>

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

#endif /* __RATING_H__ */
