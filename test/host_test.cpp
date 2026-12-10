// Host test for the TetrisAI game logic (no WLED needed).
// g++ -std=gnu++11 -g -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -I. test/host_test.cpp -o host_test && ./host_test
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "tetrisaigame.h"

using namespace tetrisai;

static int failures = 0;

static void check(bool condition, const char* what)
{
  if (!condition)
  {
    printf("FAILED: %s\n", what);
    failures++;
  }
}

// a game and its buffer, zero-initialised like WLED's segment data
struct TestGame
{
  std::vector<uint8_t> memory;
  TetrisAIGame* game;
  uint8_t* buffer;

  TestGame(uint8_t width, uint8_t height, uint8_t nLookAhead, uint8_t beamWidth = 0, uint32_t seed = 1)
    : memory(sizeof(TetrisAIGame) + TetrisAIGame::bufferSize(width, height, nLookAhead), 0)
  {
    game = reinterpret_cast<TetrisAIGame*>(memory.data());
    buffer = memory.data() + sizeof(TetrisAIGame);
    game->init(width, height, nLookAhead, buffer, seed);
    game->ai.beamWidth = beamWidth;
  }

  // a byte copy of the whole state, as WLED makes it for transitions
  TestGame(const TestGame& other) : memory(other.memory)
  {
    game = reinterpret_cast<TetrisAIGame*>(memory.data());
    buffer = memory.data() + sizeof(TetrisAIGame);
  }

  // one poll the way the effect does it: re-attach, finish line clears and searches
  void poll(bool mistake = false)
  {
    game->attach(buffer);
    if (game->state == TetrisAIGame::FIND_BEST_MOVE)
    {
      game->ai.findWorstMove = mistake;
      while (game->state == TetrisAIGame::FIND_BEST_MOVE)
      {
        game->poll();
      }
      return;
    }
    game->poll();
  }
};

// plays until `pieces` moves have been made, returns a checksum of the moves
static unsigned long play(TestGame& test, long pieces, int mistakeEvery, long* gameOvers)
{
  unsigned long checksum = 0;
  long moves = 0;
  while (moves < pieces)
  {
    if (test.game->state == TetrisAIGame::FIND_BEST_MOVE)
    {
      moves++;
      test.poll(mistakeEvery && moves % mistakeEvery == 0);
      const Piece& piece = test.game->bag.piecesQueue[0];
      checksum = checksum * 31 + piece.x * 7 + piece.rotation * 3 + piece.landingY;
      continue;
    }
    if (test.game->state == TetrisAIGame::GAME_OVER && gameOvers)
    {
      (*gameOvers)++;
    }
    test.poll();
  }
  return checksum;
}

// the AI drops a vertical I into a well and clears 4 lines
static void testCompleteLines()
{
  TestGame test(4, 8, 1);
  TetrisAIGame* game = test.game;
  GridBW& grid = game->grid.gridBW;
  for (uint8_t row = grid.height - 4; row < grid.height; row++)
  {
    grid.pixels[row] = 0b1110; // rightmost column empty
  }
  game->bag.piecesQueue[0] = Piece(0); // I
  game->ai.startSearch(grid, game->bag.piecesQueue, game->searchGrids);
  while (!game->ai.searchStep(grid.width, grid.height, game->bag.piecesQueue, 1, game->searchGrids))
  {
  }
  const Piece& piece = game->bag.piecesQueue[0];
  check(piece.rotation == 0 && piece.x == 3 && piece.landingY == grid.height - 4, "vertical I into the well");
}

// a byte copy of a running game continues exactly like the original (the random numbers are part of the game)
static void testMemcpyCopy()
{
  TestGame original(10, 20, 3);
  play(original, 50, 0, nullptr);
  while (original.game->state != TetrisAIGame::FIND_BEST_MOVE) original.poll();
  original.poll(); // finish one search
  TestGame copy(original);
  unsigned long a = play(original, 200, 5, nullptr);
  unsigned long b = play(copy, 200, 5, nullptr);
  check(a == b, "a byte copy of the game plays the same moves");
}

// the shapes built at compile time match the definition of the pieces
static void testPieceShapes()
{
  for (uint8_t index = 0; index < numPieces; index++)
  {
    const PieceData& data = piecesData[index];
    Piece piece(index);
    check(piece.getRotationCount() == data.rotCount, "rotation count");
    check(piece.getColorIndex() == data.colorIndex, "color index");
    for (uint8_t rotation = 0; rotation < data.rotCount; rotation++)
    {
      const PieceRotation& r = data.rotations[rotation];
      PieceShape shape = piece.getShape(rotation);
      check(shape.width == r.width && shape.height == r.height, "shape size");
      int cells = 0;
      for (uint8_t x = 0; x < r.width; x++)
      {
        int top = -1, bottom = -1;
        for (uint8_t y = 0; y < r.height; y++)
        {
          // the rotation is stored bottom-right aligned in a 4x4 box, bit 15 is the top left cell
          bool cell = (r.rows >> (15 - 4 * (4 - r.height + y) - (4 - r.width + x))) & 0x1;
          check(shape.getPixel(x, y) == cell, "shape cell");
          if (cell)
          {
            cells++;
            if (top < 0) top = y;
            bottom = y;
          }
        }
        check(top == shape.columnTop[x] && bottom == shape.columnBottom[x], "column top and bottom");
      }
      check(cells == 4, "a tetromino has 4 cells");
    }
  }
}

// every 7 pieces contain each piece once; the seed selects the sequence
static void testBag()
{
  const uint32_t seeds[] = { 1, 2, 0, 0xffffffff };
  unsigned long sequences[4];
  for (int s = 0; s < 4; s++)
  {
    TetrisBag bag;
    bag.init(1, seeds[s]);
    unsigned long sequence = 0;
    for (int group = 0; group < 100; group++)
    {
      uint8_t seen = 0;
      for (int i = 0; i < numPieces; i++)
      {
        if (group || i) bag.queuePiece();
        seen |= 1 << bag.piecesQueue[0].pieceIndex;
        sequence = sequence * 7 + bag.piecesQueue[0].pieceIndex;
      }
      check(seen == (1 << numPieces) - 1, "7 different pieces in a bag");
    }
    sequences[s] = sequence;
  }
  check(sequences[0] != sequences[1] && sequences[2] != sequences[3], "different seeds, different pieces");
}

int main()
{
  testPieceShapes();
  testBag();
  testCompleteLines();
  testMemcpyCopy();

  struct { uint8_t width, height, lookAhead, beam; long pieces; int mistakeEvery; } runs[] = {
    { 10, 20, 1, 0, 20000, 0 },
    { 10, 20, 2, 0, 5000, 0 },
    { 10, 20, 3, 0, 300, 0 },
    { 10, 20, 3, 4, 3000, 0 },
    { 2, 16, 3, 0, 3000, 0 },
    { 3, 16, 3, 0, 3000, 0 },
    { 4, 8, 2, 0, 5000, 0 },
    { 32, 16, 1, 0, 3000, 0 },
    { 32, 8, 2, 0, 2000, 0 },
    { 32, 8, 3, 8, 2000, 0 },
    { 8, 251, 1, 0, 3000, 0 },
    { 5, 1, 2, 0, 3000, 0 },
    { 10, 20, 2, 0, 5000, 3 },
    { 6, 10, 3, 2, 2000, 2 },
  };
  for (auto& run : runs)
  {
    TestGame test(run.width, run.height, run.lookAhead, run.beam);
    long gameOvers = 0;
    play(test, run.pieces, run.mistakeEvery, &gameOvers);
    printf("%2ux%-3u look ahead %u beam %u mistakes %d: %ld pieces, %ld game overs\n",
           run.width, run.height, run.lookAhead, run.beam, run.mistakeEvery, run.pieces, gameOvers);
  }

  printf(failures ? "%d check(s) FAILED\n" : "all checks passed\n", failures);
  return failures ? 1 : 0;
}
