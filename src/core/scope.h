#pragma once
#include "envelope.h"
#include <cstdio>
#include <cstring>

namespace chip {
struct Column {
  uint32_t seq = 0;
  uint16_t low[2] = {4095, 4095}, high[2]{};
  int depth = 32, bpm = 120, hz = 48;
  bool ext = false;
  void sample(int i, uint16_t code) {
    low[i] = std::min(low[i], code);
    high[i] = std::max(high[i], code);
  }
};
struct Frame {
  uint8_t rows[64][16]{};
  void pixel(int x, int y) { rows[y][x / 8] |= 128 >> (x % 8); }
  void text(int x, int y, const char *s) {
    // Three columns per glyph, with a six-pixel character advance.
    const char chars[] = "0123456789b INTEXBPMHz";
    const uint8_t glyph[][3] = {
        {31, 17, 31}, {18, 31, 16}, {29, 21, 23}, {21, 21, 31}, {7, 4, 31},
        {23, 21, 29}, {31, 21, 29}, {1, 1, 31},   {31, 21, 31}, {23, 21, 31},
        {31, 20, 28}, {0, 0, 0},    {17, 31, 17}, {31, 6, 31},  {1, 31, 1},
        {31, 21, 17}, {27, 4, 27},  {31, 21, 10}, {31, 5, 7},   {31, 2, 31},
        {31, 4, 31},  {26, 22, 18}};
    for (; *s; ++s, x += 6) {
      const char *p = std::strchr(chars, *s);
      if (!p)
        continue;
      for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 5; ++row)
          if (glyph[p - chars][col] & (1 << row))
            pixel(x + col, y + 1 + row);
    }
  }
};
class Scope {
  Column history[120]{};
  unsigned next = 0;
  uint32_t expected = 0;

public:
  void push(Column c) {
    unsigned gap = std::min<uint32_t>(120, c.seq - expected);
    while (gap--) {
      history[next] = Column{};
      next = (next + 1) % 120;
    }
    history[next] = c;
    next = (next + 1) % 120;
    expected = c.seq + 1;
  }
  Frame render() const {
    Frame f;
    auto &c = history[(next + 119) % 120];
    char status[24];
    std::snprintf(status, sizeof status, "%db %s %dBPM %dHz", c.depth,
                  c.ext ? "EXT" : "INT", c.bpm, c.hz);
    f.text(0, 0, status);
    f.text(0, 20, "1");
    f.text(0, 47, "2");
    for (int x = 0; x < 120; ++x) {
      auto &column = history[(next + x) % 120];
      for (int i = 0; i < 2; ++i) {
        if (column.low[i] > column.high[i])
          continue;
        int bottom = 36 + 27 * i;
        for (int y = bottom - (24 * column.high[i] + 2047) / 4095;
             y <= bottom - (24 * column.low[i] + 2047) / 4095; ++y)
          f.pixel(x + 8, y);
      }
    }
    return f;
  }
};
} // namespace chip
