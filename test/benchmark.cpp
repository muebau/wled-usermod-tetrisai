// Benchmark of the game logic on a PC (no WLED needed): plays headless and reports
// stones (AI decisions) per second and complete games per second.
// g++ -std=gnu++11 -O2 -I. test/benchmark.cpp -o benchmark && ./benchmark [seconds per run]
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "tetrisaigame.h"

using namespace tetrisai;

struct Result
{
  long stones;
  long games;
  double seconds;
};

// plays for the given time; every mistakeEvery-th stone is the worst move (0 = no mistakes)
static Result play(uint8_t width, uint8_t height, uint8_t lookAhead, uint8_t beamWidth, int mistakeEvery, double seconds)
{
  std::vector<uint8_t> memory(sizeof(TetrisAIGame) + TetrisAIGame::bufferSize(width, height, lookAhead), 0);
  TetrisAIGame& game = *reinterpret_cast<TetrisAIGame*>(memory.data());
  uint8_t* buffer = memory.data() + sizeof(TetrisAIGame);
  game.init(width, height, lookAhead, buffer);
  game.ai.beamWidth = beamWidth;

  Result result = { 0, 0, 0.0 };
  auto start = std::chrono::steady_clock::now();
  auto elapsed = [&start] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
  while (result.stones % 16 || elapsed() < seconds)
  {
    if (game.state == TetrisAIGame::FIND_BEST_MOVE)
    {
      game.ai.findWorstMove = mistakeEvery && result.stones % mistakeEvery == mistakeEvery - 1;
      while (game.state == TetrisAIGame::FIND_BEST_MOVE)
      {
        game.poll();
      }
      result.stones++;
      continue;
    }
    if (game.state == TetrisAIGame::GAME_OVER)
    {
      result.games++;
    }
    game.poll();
  }
  result.seconds = elapsed();
  return result;
}

int main(int argc, char** argv)
{
  double seconds = argc > 1 ? atof(argv[1]) : 3.0;
  srand(1);

  struct { uint8_t width, height, lookAhead, beam; int mistakeEvery; const char* note; } runs[] = {
    { 10, 20, 1, 0, 0, "standard Tetris grid" },
    { 10, 20, 2, 0, 0, "" },
    { 10, 20, 3, 0, 0, "" },
    { 10, 16, 2, 0, 0, "16x16 matrix with 'Show next' and border" },
    { 10, 16, 3, 0, 0, "" },
    { 32, 32, 2, 0, 0, "wide grid" },
    { 32, 32, 3, 0, 0, "" },
    { 32, 32, 3, 4, 0, "beam search, beamWidth 4" },
    { 10, 16, 2, 0, 32, "complete games: a mistake every 32 stones" },
    { 10, 16, 2, 0, 8, "complete games: a mistake every 8 stones" },
  };

  printf("grid   look ahead  beam  stones/s     games/s   ms/stone  note\n");
  for (auto& run : runs)
  {
    Result r = play(run.width, run.height, run.lookAhead, run.beam, run.mistakeEvery, seconds);
    printf("%2ux%-3u %6u %7u %11.1f %10.1f %9.3f  %s\n", run.width, run.height, run.lookAhead, run.beam,
           r.stones / r.seconds, r.games / r.seconds, 1000.0 * r.seconds / r.stones, run.note);
  }
  return 0;
}
