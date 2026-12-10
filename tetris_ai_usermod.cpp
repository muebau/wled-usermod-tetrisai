// Tetris AI effect usermod for WLED
// Copyright (c) muebau
// SPDX-License-Identifier: EUPL-1.2

#include "wled.h"
#include <type_traits>

#include "tetrisaigame.h"

// the usermod ID is defined in WLED's const.h, in case a WLED version does not have it
#ifndef USERMOD_ID_TETRISAI
#define USERMOD_ID_TETRISAI USERMOD_ID_UNSPECIFIED
#endif

namespace tetrisai {

static bool noFlashOnClear = false;
static uint16_t lineClearDelay = 750;       // ms the complete lines are shown before they are removed, 0: at once
static uint8_t beamWidth = 0;               // 0: the AI looks in all corners (exhaustive search)
static constexpr int MIN_GRID_WIDTH = 2;    // narrowest grid in which every piece has a rotation that fits
static constexpr int MAX_GRID_HEIGHT = 251; // 255 minus the 4 hidden rows on top (row indices are uint8_t)
static constexpr unsigned GAME_OVER_HOLD_MS = 1000; // show the filled field this long before a new game starts

// keys of the usermod settings
static const char _noFlashOnClear[] PROGMEM = "noFlashOnClear";
static const char _lineClearDelay[] PROGMEM = "lineClearDelay";
static const char _beamWidth[] PROGMEM = "beamWidth";

// The segment data holds this header followed by the grids of the game (see TetrisAIGame::attach()).
typedef struct TetrisAI_data
{
  unsigned long lastTime;
  unsigned long clearingStartTime;
  TetrisAIGame tetris;
  uint8_t   intelligence;
  bool      showNext;
  bool      showBorder;
  uint8_t   colorOffset;
  uint8_t   colorInc;
  uint8_t   mistakeCountdown;
  uint8_t   gameOverRows; // visible rows filled by the game over animation
  uint16_t segcols;
  uint16_t segrows;
  uint16_t segOffsetX;
  uint16_t segOffsetY;
  uint16_t effectWidth;
  uint16_t effectHeight;
} tetrisai_data;

// WLED zero-initialises the segment data, copies it with memcpy (transitions) and frees it without calling destructors
static_assert(std::is_trivially_copyable<TetrisAI_data>::value, "the segment data must be trivially copyable");
static_assert(sizeof(TetrisAI_data) % alignof(uint32_t) == 0, "the grids following the header must be aligned");

static void drawGrid(TetrisAIGame* tetris, TetrisAI_data* tetrisai_data)
{
  SEGMENT.fill(SEGCOLOR(1));

  //GRID
  uint8_t firstGameOverRow = tetris->grid.height - tetrisai_data->gameOverRows;
  for (auto index_y = HIDDEN_ROWS; index_y < tetris->grid.height; index_y++)
  {
    bool isRowClearing = tetris->state == TetrisAIGame::CLEAR_LINES && tetris->grid.gridBW.isLineFull(index_y);
    bool isGameOverRow = tetris->state == TetrisAIGame::GAME_OVER && index_y >= firstGameOverRow;
    for (auto index_x = 0; index_x < tetris->grid.width; index_x++)
    {
      CRGB color;
      uint8_t gridPixel = *tetris->grid.getPixel(index_x, index_y);
      if (isRowClearing) {
        if (noFlashOnClear) {
          color = CRGB::Gray; 
        } else {
          //flash color white and black every 200ms
          color = (strip.now % 200) < 150
            ? CRGB::Gray
            : CRGB::Black;
        }
      }
      //game over animation
      else if (isGameOverRow)
      {
        //use fg
        color = SEGCOLOR(0);
      }
      else if (gridPixel == 0) {
        //BG color
        color = SEGCOLOR(1);
      }
      else
      {
        //spread the color over the whole palette
        uint8_t colorIndex = gridPixel * 32;
        colorIndex += tetrisai_data->colorOffset;
        color = ColorFromPalette(SEGPALETTE, colorIndex, 255, NOBLEND);
      }

      SEGMENT.setPixelColorXY(tetrisai_data->segOffsetX + index_x, tetrisai_data->segOffsetY + index_y - HIDDEN_ROWS, color);
    }
  }

  //NEXT PIECE AREA
  if (tetrisai_data->showNext)
  {
    //BORDER
    if (tetrisai_data->showBorder)
    {
      //draw a line 6 pixels from right with the border color
      for (auto index_y = 0; index_y < tetrisai_data->effectHeight; index_y++)
      {
        SEGMENT.setPixelColorXY(tetrisai_data->segOffsetX + tetrisai_data->effectWidth - 6, tetrisai_data->segOffsetY + index_y, SEGCOLOR(2));
      }
    }

    //NEXT PIECE
    int piecesOffsetX = tetrisai_data->effectWidth - 4;
    int piecesOffsetY = 1;
    for (uint8_t nextPieceIdx = 1; nextPieceIdx < tetris->nLookAhead; nextPieceIdx++)
    {
      uint8_t pieceNbrOffsetY = (nextPieceIdx - 1) * 5;

      const Piece& piece = tetris->bag.piecesQueue[nextPieceIdx];
      const PieceShape& shape = piece.getShape();
      uint8_t colIdx = (piece.getColorIndex() * 32) + tetrisai_data->colorOffset;

      for (uint8_t pieceY = 0; pieceY < shape.height; pieceY++)
      {
        for (uint8_t pieceX = 0; pieceX < shape.width; pieceX++)
        {
          if (shape.getPixel(pieceX, pieceY))
          {
            SEGMENT.setPixelColorXY(tetrisai_data->segOffsetX + piecesOffsetX + pieceX, tetrisai_data->segOffsetY + piecesOffsetY + pieceNbrOffsetY + pieceY, ColorFromPalette(SEGPALETTE, colIdx, 255, NOBLEND));
          }
        }
      }
    }
  }
}

////////////////////////////
//     2D Tetris AI       //
////////////////////////////
static void mode_2DTetrisAI()
{
  if (!strip.isMatrix || !SEGMENT.is2D())
  {
    // not a 2D set-up
    SEGMENT.fill(SEGCOLOR(0));
    return;
  }

  const uint16_t cols = SEGMENT.virtualWidth();
  const uint16_t rows = SEGMENT.virtualHeight();

  //range 0 - 2 (not including current)
  uint8_t nLookAhead = SEGMENT.intensity ? (SEGMENT.intensity >> 7) + 2 : 1;

  // without look ahead there are no next pieces to show; the border belongs to the 'next' section
  const bool showNext = SEGMENT.check1 && nLookAhead > 1;
  const bool showBorder = showNext && SEGMENT.check2;

  //not more than 32 columns and 251 rows as this is the limit of this implementation
  int gridWidth = cols > MAX_GRID_WIDTH ? MAX_GRID_WIDTH : cols;
  uint8_t gridHeight = rows > MAX_GRID_HEIGHT ? MAX_GRID_HEIGHT : rows;
  uint16_t effectWidth = 0;

  // do we need space for the 'next' section?
  if (showNext)
  {
    //does it get too tight?
    if (gridWidth + 5 > cols)
    {
      // yes, so make the grid smaller
      // make space for the piece and one pixel of space
      gridWidth = (gridWidth - ((gridWidth + 5) - cols));
    }
    effectWidth += 5;

    // do we need space for a border?
    if (showBorder)
    {
      if (gridWidth + 5 + 1 > cols)
      {
        gridWidth -= 1;
      }
      effectWidth += 1;
    }
  }

  // keep a playable grid on very narrow segments (the 'next' section gets clipped)
  if (gridWidth < MIN_GRID_WIDTH) gridWidth = MIN_GRID_WIDTH;
  effectWidth += gridWidth;

  // the grids of the game follow the header in the segment data
  if (!SEGENV.allocateData(sizeof(TetrisAI_data) + TetrisAIGame::bufferSize(gridWidth, gridHeight, nLookAhead)))
  {
    SEGMENT.fill(SEGCOLOR(0));
    return;
  }
  TetrisAI_data* tetrisai_data = reinterpret_cast<TetrisAI_data*>(SEGENV.data);
  TetrisAIGame* tetris = &tetrisai_data->tetris;
  uint8_t* gameBuffer = SEGENV.data + sizeof(TetrisAI_data);

  //range 0 - 1024ms => 1024/255 ~ 4
  uint16_t msDelayMove = 1024 - (4 * SEGMENT.speed);
  uint16_t msDelayGameOver = msDelayMove / 4;

  //range 0 - 15
  tetrisai_data->colorInc = SEGMENT.custom2 >> 4;

  bool newGame = false;
  if (tetris->nLookAhead != nLookAhead
    || tetrisai_data->segcols != cols
    || tetrisai_data->segrows != rows
    || tetrisai_data->showNext != showNext
    || tetrisai_data->showBorder != showBorder
  )
  {
    tetrisai_data->segcols = cols;
    tetrisai_data->segrows = rows;
    tetrisai_data->showNext = showNext;
    tetrisai_data->showBorder = showBorder;
    tetrisai_data->effectWidth = effectWidth;
    tetrisai_data->effectHeight = gridHeight;

    tetrisai_data->segOffsetX = cols > tetrisai_data->effectWidth ? ((cols - tetrisai_data->effectWidth) / 2) : 0;
    tetrisai_data->segOffsetY = rows > tetrisai_data->effectHeight ? ((rows - tetrisai_data->effectHeight) / 2) : 0;

    tetris->init(gridWidth, gridHeight, nLookAhead, gameBuffer, hw_random());
    tetrisai_data->clearingStartTime = 0;
    tetrisai_data->gameOverRows = 0;
    SEGMENT.fill(SEGCOLOR(1));
    newGame = true;
  }

  // the segment data may have been moved or copied since the last frame
  tetris->attach(gameBuffer);

  // change the settings of the AI between searches only (a search can take several frames)
  if (!tetris->ai.searching)
  {
    tetris->ai.beamWidth = beamWidth;

    // a new game starts with the default weights, so apply the intelligence again
    if (newGame || tetrisai_data->intelligence != SEGMENT.custom1)
    {
      tetrisai_data->intelligence = SEGMENT.custom1;
      float dui = 0.2f - (0.2f * (tetrisai_data->intelligence / 255.0f));

      tetris->ai.aHeight = -0.510066f + dui;
      tetris->ai.fullLines = 0.760666f - dui;
      tetris->ai.holes = -0.35663f + dui;
      tetris->ai.bumpiness = -0.184483f + dui;
    }
  }

  if (tetris->state == TetrisAIGame::CLEAR_LINES && tetris->grid.gridBW.hasFullLines(HIDDEN_ROWS))
  {
    // show the full lines for a moment before they are removed (lines in the hidden rows go at once)
    if (tetrisai_data->clearingStartTime == 0) {
      tetrisai_data->clearingStartTime = strip.now;
    }
    if (strip.now - tetrisai_data->clearingStartTime >= lineClearDelay)
    {
      tetrisai_data->clearingStartTime = 0;
      tetris->poll();
    }
    drawGrid(tetris, tetrisai_data);
  }
  else if (tetris->state == TetrisAIGame::ANIMATE_MOVE)
  {
    if (strip.now - tetrisai_data->lastTime > msDelayMove)
    {
      drawGrid(tetris, tetrisai_data);
      tetrisai_data->colorOffset += tetrisai_data->colorInc;
      tetrisai_data->lastTime = strip.now;
      tetris->poll();
    }
  }
  else if (tetris->state == TetrisAIGame::GAME_OVER)
  {
    // AI: below section was generated by an AI
    // fill the visible rows from bottom to top, then show the filled field for a moment
    if (tetrisai_data->gameOverRows < tetris->height)
    {
      if (SEGMENT.speed == 255)
      {
        // fastest speed: show the game over screen at once (useful for very large grids)
        tetrisai_data->gameOverRows = tetris->height;
        tetrisai_data->lastTime = strip.now;
      }
      else if (strip.now - tetrisai_data->lastTime > msDelayGameOver)
      {
        tetrisai_data->gameOverRows++;
        tetrisai_data->colorOffset += tetrisai_data->colorInc;
        tetrisai_data->lastTime = strip.now;
      }
    }
    else if (strip.now - tetrisai_data->lastTime > GAME_OVER_HOLD_MS)
    {
      tetrisai_data->gameOverRows = 0;
      tetris->poll();
    }
    // keep the filled field on screen until the new game draws its first move
    if (tetris->state == TetrisAIGame::GAME_OVER)
    {
      drawGrid(tetris, tetrisai_data);
    }
    // AI: end
  }
  else if (tetris->state == TetrisAIGame::FIND_BEST_MOVE)
  {
    // AI: below section was generated by an AI
    // "Mistake free" (custom3) is the number of good moves between two mistakes
    if (!tetris->ai.searching)
    {
      bool mistake = SEGMENT.check3 && tetrisai_data->mistakeCountdown == 0;
      if (mistake)
      {
        tetrisai_data->mistakeCountdown = SEGMENT.custom3;
      }
      else if (SEGMENT.check3)
      {
        tetrisai_data->mistakeCountdown--;
      }
      tetris->ai.findWorstMove = mistake;
    }

    // search for half a frame, the search continues in the next frame (keeps WLED responsive on large grids)
    unsigned long searchStart = micros();
    do
    {
      tetris->poll();
    } while (tetris->state == TetrisAIGame::FIND_BEST_MOVE && micros() - searchStart < FRAMETIME * 500UL);
    // AI: end
  }
  else
  {
    tetris->poll();
  }
} // mode_2DTetrisAI()
static const char _data_FX_MODE_2DTETRISAI[] PROGMEM = "Tetris AI@!,Look ahead,Intelligence,Rotate color,Mistake free,Show next,Border,Mistakes;Game Over,!,Border;!;2;sx=127,ix=64,c1=255,c2=0,c3=31,o1=1,o2=1,o3=0,pal=11";

class TetrisAIUsermod : public Usermod
{

private:
  static const char _name[];

public:
  void setup() override
  {
    strip.addEffect(255, &mode_2DTetrisAI, _data_FX_MODE_2DTETRISAI);
  }

  void addToConfig(JsonObject& root) override
  {
    JsonObject top = root.createNestedObject(FPSTR(_name));
    top[FPSTR(_noFlashOnClear)] = noFlashOnClear;
    top[FPSTR(_lineClearDelay)] = lineClearDelay;
    top[FPSTR(_beamWidth)] = beamWidth;
  }

  bool readFromConfig(JsonObject& root) override
  {
    JsonObject top = root[FPSTR(_name)];
    bool configComplete = !top.isNull();
    configComplete &= getJsonValue(top[FPSTR(_noFlashOnClear)], noFlashOnClear);
    configComplete &= getJsonValue(top[FPSTR(_lineClearDelay)], lineClearDelay);
    configComplete &= getJsonValue(top[FPSTR(_beamWidth)], beamWidth);
    if (beamWidth > MAX_BEAM_WIDTH) beamWidth = MAX_BEAM_WIDTH;
    return configComplete;
  }

  void appendConfigData(Print& settingsScript) override
  {
    settingsScript.print(F("addInfo('TetrisAI:lineClearDelay',1,'ms, 0 = remove complete lines at once');"
                           "addInfo('TetrisAI:beamWidth',1,'0 = perfect look ahead, 1-8 = faster: follow only the best moves');"));
  }

  void loop() override
  {

  }

  uint16_t getId() override
  {
    return USERMOD_ID_TETRISAI;
  }
};

const char TetrisAIUsermod::_name[] PROGMEM = "TetrisAI";

} // namespace tetrisai

static tetrisai::TetrisAIUsermod tetrisAIUsermod;
REGISTER_USERMOD(tetrisAIUsermod);
