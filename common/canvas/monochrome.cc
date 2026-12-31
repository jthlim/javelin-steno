//---------------------------------------------------------------------------

#include "monochrome.h"

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_MONOCHROME

//---------------------------------------------------------------------------

#include "javelin/font/monochrome/font.h"
#include "javelin/str.h"
#include "javelin/uint24.h"
#include "javelin/utf8_pointer.h"

//---------------------------------------------------------------------------

struct StenoLayoutKeyData {
  uint8_t x, y;
  uint8_t width, height;
};

//---------------------------------------------------------------------------

inline uint32_t CalculateBitIndex(uint32_t x, uint32_t y) {
#if JAVELIN_CANVAS_LAYOUT == JAVELIN_CANVAS_LAYOUT_ROW_MAJOR
  return y * JAVELIN_CANVAS_WIDTH + x;
#elif JAVELIN_CANVAS_LAYOUT == JAVELIN_CANVAS_LAYOUT_COLUMN_MAJOR
  return x * JAVELIN_CANVAS_HEIGHT + y;
#else
#error Unsupported rotation
#endif
}

void Canvas::SetPixel(uint32_t x, uint32_t y) {
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) [[unlikely]] {
    return;
  }

  const size_t bitIndex = CalculateBitIndex(x, y);
  const size_t bitMask = 1 << (bitIndex & 7);

#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
  int scratch;
  asm volatile(R"(
    cmp   %3, #0
    ldrb  %0, %1
    ite   eq
    biceq %0, %2
    orrne %0, %2
    strb  %0, %1
  )"
               : "=&l"(scratch), "+m"(buffer8[bitIndex / 8])
               : "l"(bitMask), "r"(drawColor)
               : "cc");
#else
  uint8_t *p = &buffer8[bitIndex / 8];
  if (drawColor) {
    *p |= bitMask;
  } else {
    *p &= ~bitMask;
  }
#endif
}

void Canvas::Clear() {
  dirty = true;
  Mem::Clear(buffer32);
}

void Canvas::DrawLine(int x0, int y0, int x1, int y1) {
  dirty = true;

  // Use balanced Bresenham's line algorithm:
  // https://en.wikipedia.org/wiki/Bresenham's_line_algorithm
  int sx = 1;
  asm volatile("" : "+r"(sx));
  int sy = -sx;
  int dx = x1 - x0;
  if (dx < 0) {
    sx = sy;
    dx = -dx;
  }
  int dy = y1 - y0;
  if (dy > 0) {
    sy = 1;
    dy = -dy;
  }
  int error = dx + dy;

  if (uint32_t(x0) < JAVELIN_CANVAS_WIDTH &&
      uint32_t(x1) < JAVELIN_CANVAS_WIDTH &&
      uint32_t(y0) < JAVELIN_CANVAS_HEIGHT &&
      uint32_t(y1) < JAVELIN_CANVAS_HEIGHT) [[likely]] {
    // No bounds checking needed.
    const size_t endBitIndex = CalculateBitIndex(x1, y1);
    uint8_t *const buffer = buffer8;
    if (drawColor) {
      while (true) {
        const size_t bitIndex = CalculateBitIndex(x0, y0);
        uint8_t *p = &buffer[bitIndex / 8];
        *p |= 1 << (bitIndex & 7);

        if (bitIndex == endBitIndex) [[unlikely]] {
          return;
        }

        const int e2 = 2 * error;

#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
        asm(R"(
          cmp %7, %3
          itt ge
          addge %0, %3
          addge %1, %4
          cmp %7, %5
          itt le
          addle %0, %5
          addle %2, %6
        )"
            : "+r"(error), "+r"(x0), "+r"(y0)
            : "r"(dy), "r"(sx), "r"(dx), "r"(sy), "r"(e2)
            : "cc");
#else
        if (e2 >= dy) {
          error += dy;
          x0 += sx;
        }
        if (e2 <= dx) {
          error += dx;
          y0 += sy;
        }
#endif
      }
    } else {
      while (true) {
        const size_t bitIndex = CalculateBitIndex(x0, y0);
        uint8_t *p = &buffer[bitIndex / 8];
        *p &= ~(1 << (bitIndex & 7));

        if (bitIndex == endBitIndex) [[unlikely]] {
          return;
        }

        const int e2 = 2 * error;

#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
        asm(R"(
            cmp %7, %3
            itt ge
            addge %0, %3
            addge %1, %4
            cmp %7, %5
            itt le
            addle %0, %5
            addle %2, %6
          )"
            : "+r"(error), "+r"(x0), "+r"(y0)
            : "r"(dy), "r"(sx), "r"(dx), "r"(sy), "r"(e2)
            : "cc");
#else
        if (e2 >= dy) {
          error += dy;
          x0 += sx;
        }
        if (e2 <= dx) {
          error += dx;
          y0 += sy;
        }
#endif
      }
    }
  } else {
    while (true) {
      SetPixel(x0, y0);
      if (x0 == x1 && y0 == y1) [[unlikely]] {
        return;
      }

      const int e2 = 2 * error;
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
      asm(R"(
        cmp %7, %3
        itt ge
        addge %0, %3
        addge %1, %4
        cmp %7, %5
        itt le
        addle %0, %5
        addle %2, %6
      )"
          : "+r"(error), "+r"(x0), "+r"(y0)
          : "r"(dy), "r"(sx), "r"(dx), "r"(sy), "r"(e2)
          : "cc");
#else
      if (e2 >= dy) {
        error += dy;
        x0 += sx;
      }
      if (e2 <= dx) {
        error += dx;
        y0 += sy;
      }
#endif
    }
  }
}

void Canvas::DrawRect(int left, int top, int right, int bottom) {
  if (right < 0 || bottom < 0 || left >= JAVELIN_CANVAS_WIDTH ||
      top >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }
  if (left < 0) {
    left = 0;
  }
  if (right >= JAVELIN_CANVAS_WIDTH) {
    right = JAVELIN_CANVAS_WIDTH;
  }

  if (top < 0) {
    top = 0;
  }
  if (bottom >= JAVELIN_CANVAS_HEIGHT) {
    bottom = JAVELIN_CANVAS_HEIGHT;
  }

  dirty = true;

#if JAVELIN_CANVAS_LAYOUT == JAVELIN_CANVAS_LAYOUT_ROW_MAJOR
  const int height = bottom - top;
  uint32_t *p = &buffer32[top * (JAVELIN_CANVAS_WIDTH / 32) + (left >> 5)];

  const int startX = left & -32;
  const int endX = (right + 31) & -32;

  for (int x = startX; x < endX; x += 32) {
    uint32_t mask = 0xffffffff;
    if (x < left) {
      mask &= mask << (left - x);
    }
    if (x + 32 > right) {
      mask &= mask >> (x + 32 - right);
    }
    uint32_t *row = p;
    if (drawColor) {
      for (int y = 0; y < height; ++y, row += JAVELIN_CANVAS_WIDTH / 32) {
        *row |= mask;
      }
    } else {
      for (int y = 0; y < height; ++y, row += JAVELIN_CANVAS_WIDTH / 32) {
        *row &= ~mask;
      }
    }
    p++;
  }
#else
  const int width = right - left;

  uint32_t *p = &buffer32[left * (JAVELIN_CANVAS_HEIGHT / 32) + (top >> 5)];

  const int startY = top & -32;
  const int endY = (bottom + 31) & -32;

  for (int y = startY; y < endY; y += 32) {
    uint32_t mask = 0xffffffff;
    if (y < top) {
      mask &= mask << (top - y);
    }
    if (y + 32 > bottom) {
      mask &= mask >> (y + 32 - bottom);
    }
    uint32_t *row = p;
    if (drawColor) {
      for (int x = 0; x < width; ++x, row += JAVELIN_CANVAS_HEIGHT / 32) {
        *row |= mask;
      }
    } else {
      for (int x = 0; x < width; ++x, row += JAVELIN_CANVAS_HEIGHT / 32) {
        *row &= ~mask;
      }
    }
    p++;
  }
#endif
}

void Canvas::DrawBitmapImage(int x, int y, int width, int height,
                             const uint8_t *data) {
  // It's all off the screen.
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT || width <= 0 ||
      height <= 0) {
    return;
  }

  if (y + height <= 0) {
    return;
  }

  const size_t bytesPerColumn = (height + 7) >> 3;

  if (x < 0) {
    width += x;
    if (width <= 0) {
      return;
    }
    data -= bytesPerColumn * x;
    x = 0;
  }

  dirty = true;

#if JAVELIN_CANVAS_LAYOUT == JAVELIN_CANVAS_LAYOUT_ROW_MAJOR
  int endX = x + width;
  if (endX > JAVELIN_CANVAS_WIDTH) {
    endX = JAVELIN_CANVAS_WIDTH;
  }

  if (y < 0 || y + int(bytesPerColumn * 8) > JAVELIN_CANVAS_HEIGHT) {
    // Fall back to slow method if y clipping is required.
    const int startH = y < 0 ? -y : 0;
    const int endH =
        y + height > JAVELIN_CANVAS_HEIGHT ? JAVELIN_CANVAS_HEIGHT - y : height;
    const int startY = y + startH;

    uint8_t *const py = &buffer8[startY * (JAVELIN_CANVAS_WIDTH / 8)];
    for (; x < endX; ++x, data += bytesPerColumn) {
      const uint8_t mask = 1 << (x & 7);
      uint8_t *p = py + (x >> 3);

      for (int h = startH; h < endH; ++h, p += JAVELIN_CANVAS_WIDTH / 8) {
        if (data[h >> 3] & (1 << (h & 7))) {
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
          int scratch;
          asm volatile(R"(
          cmp   %3, #0
          ldrb  %0, %1
          ite   eq
          biceq %0, %2
          orrne %0, %2
          strb  %0, %1
        )"
                       : "=&l"(scratch), "+m"(*p)
                       : "l"(mask), "r"(drawColor)
                       : "cc");
#else
          if (drawColor) {
            *p |= mask;
          } else {
            *p &= ~mask;
          }
#endif
        }
      }
    }
    return;
  }

  uint32_t mask = 0x1010101 << (x & 7);

  uint8_t *const py = &buffer8[y * (JAVELIN_CANVAS_WIDTH / 8)];
  if (drawColor) {
    for (; x < endX; ++x) {
      uint8_t *p = py + (x >> 3);

      for (int h = 0; h < height; h += 8, p += JAVELIN_CANVAS_WIDTH) {
        uint32_t pixels = *data++;
        if (pixels == 0) {
          continue;
        }

        uint8_t *localP = p;
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
        int scratch;
        asm volatile(R"(
          .align 2
          1:
            ldrb  %1, [%2]
            lsrs  %0, #1
            it    cs
            orrcs %1, %3
            strb  %1, [%2], %4
            bne   1b
          )"
                     : "+l"(pixels), "=&l"(scratch), "+r"(localP)
                     : "l"(mask), "i"(JAVELIN_CANVAS_WIDTH / 8)
                     : "cc", "memory");
#else
        for (; pixels; localP += JAVELIN_CANVAS_WIDTH / 8, pixels >>= 1) {
          if (pixels & 1) {
            *localP |= mask;
          }
        }
#endif
      }

      mask = (mask << 1) | (mask >> 31);
    }
  } else {
    for (; x < endX; ++x) {
      uint8_t *p = py + (x >> 3);

      for (int h = 0; h < height; h += 8, p += JAVELIN_CANVAS_WIDTH) {
        uint32_t pixels = *data++;
        if (pixels == 0) {
          continue;
        }

        uint8_t *localP = p;
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
        int scratch;
        asm volatile(R"(
          .align 2
          1:
            ldrb  %1, [%2]
            lsrs  %0, #1
            it    cs
            biccs %1, %3
            strb  %1, [%2], %4
            bne   1b
          )"
                     : "+l"(pixels), "=&l"(scratch), "+r"(localP)
                     : "l"(mask), "i"(JAVELIN_CANVAS_WIDTH / 8)
                     : "cc", "memory");
#else
        for (; pixels; localP += JAVELIN_CANVAS_WIDTH / 8, pixels >>= 1) {
          if (pixels & 1) {
            *localP &= ~mask;
          }
        }
#endif
      }

      mask = (mask << 1) | (mask >> 31);
    }
  }

#else

  const int startY = y >> 3;
  const int yShift = y & 7;
  const int endY = (y + height + 7) >> 3;

  uint8_t *p = &buffer8[x * (JAVELIN_CANVAS_HEIGHT / 8)];

  const int endX = x + width;
  if (endX > JAVELIN_CANVAS_WIDTH) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }

  if (drawColor) {
    while (width > 0) {
      const uint8_t *column = data;
      data += bytesPerColumn;

      if (startY >= 0) {
        const int bits = column[0] << yShift;
        int pixels = p[startY];
        pixels |= bits;
        p[startY] = pixels;
      }

      for (int yy = startY + 1; yy < endY; ++yy, ++column) {
        if (uint32_t(yy) >= JAVELIN_CANVAS_HEIGHT / 8) [[unlikely]] {
          if (yy < 0) {
            continue;
          }
          break;
        }

        // This compiles to a conditional byte or word load, with no branches.
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
        int bits;
        if (column < data - 1) {
          bits = *(uint16_t *)column;
        } else {
          bits = *column;
        }
        bits >>= (8 - yShift);
#else
        int bits = (column[0] >> (8 - yShift));
        if (column < data - 1) {
          bits |= column[1] << yShift;
        }
#endif

        int pixels = p[yy];
        pixels |= bits;
        p[yy] = pixels;
      }

      p += JAVELIN_CANVAS_HEIGHT / 8;
      --width;
    }
  } else {
    while (width > 0) {
      const uint8_t *column = data;
      data += bytesPerColumn;

      if (startY >= 0) {
        const int bits = column[0] << yShift;
        int pixels = p[startY];
        pixels &= ~bits;
        p[startY] = pixels;
      }

      for (int yy = startY + 1; yy < endY; ++yy, ++column) {
        if (uint32_t(yy) >= JAVELIN_CANVAS_HEIGHT / 8) [[unlikely]] {
          if (yy < 0) {
            continue;
          }
          break;
        }

        // This compiles to a conditional byte or word load, with no branches.
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
        int bits;
        if (column < data - 1) {
          bits = *(uint16_t *)column;
        } else {
          bits = *column;
        }
        bits >>= (8 - yShift);
#else
        int bits = (column[0] >> (8 - yShift));
        if (column < data - 1) {
          bits |= column[1] << yShift;
        }
#endif

        int pixels = p[yy];
        pixels &= ~bits;
        p[yy] = pixels;
      }

      p += JAVELIN_CANVAS_HEIGHT / 8;
      --width;
    }
  }
#endif
}

void Canvas::DrawLuminanceRange(int x, int y, int width, int height,
                                const uint8_t *data, int min, int max) {
  // It's all off the screen.
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const int imageWidth = width;
  if (y < 0) {
    height += y;
    if (height <= 0) {
      return;
    }
    data -= y * width;
    y = 0;
  }
  if (height > JAVELIN_CANVAS_HEIGHT - y) {
    height = JAVELIN_CANVAS_HEIGHT - y;
  }

  if (x < 0) {
    width += x;
    if (width <= 0) {
      return;
    }
    data -= x;
    x = 0;
  }
  if (width > JAVELIN_CANVAS_WIDTH - x) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }
  const int dataAdvance = imageWidth - width;

  dirty = true;

#if JAVELIN_CANVAS_LAYOUT == JAVELIN_CANVAS_LAYOUT_ROW_MAJOR
  const int endX = x + width;
  const int endY = y + height;
  for (; y < endY; ++y, data += dataAdvance) {
    uint8_t *py = &buffer8[y * (JAVELIN_CANVAS_WIDTH / 8)];

    for (int xx = x; xx < endX; ++xx) {
      const int32_t v = *data++;
      if (min <= v && v < max) {
        const int mask = 1 << (xx & 7);
        uint8_t *px = py + (xx >> 3);
        if (drawColor) {
          *px |= mask;
        } else {
          *px &= ~mask;
        }
      }
    }
  }
#else
  uint8_t *p = &buffer8[x * (JAVELIN_CANVAS_HEIGHT / 8)];

  for (int yy = 0; yy < height; ++yy, data += dataAdvance) {
    const uint32_t yyy = y + yy;
    uint8_t *px = p + (yyy >> 3);
    const int bit = 1 << (yyy & 7);
    for (int xx = 0; xx < width; ++xx, px += (JAVELIN_CANVAS_HEIGHT / 8)) {
      const int32_t v = *data++;
      if (min <= v && v < max) {
        if (drawColor) {
          *px |= bit;
        } else {
          *px &= ~bit;
        }
      }
    }
  }
#endif
}

void Canvas::DrawText(int x, int y, const Font *font, TextAlignment alignment,
                      const char *text) {
  Utf8Pointer utf8p(text);
  y -= font->baseline;

  switch (alignment) {
  case TextAlignment::LEFT:
    break;
  case TextAlignment::MIDDLE:
    x -= font->GetStringWidth(text) >> 1;
    break;
  case TextAlignment::RIGHT:
    x -= font->GetStringWidth(text);
    break;
  }

  for (;;) {
    const uint32_t c = *utf8p++;
    if (c == 0) {
      return;
    }

    const uint8_t *data = font->GetCharacterData(c);
    if (data) {
      const uint32_t width = font->GetCharacterWidth(c);
      DrawBitmapImage(x, y, width, font->height, data);
      x += width;
    }
    x += font->spacing;
  }
}

void Canvas::DrawWpm(int wpm) {
  Clear();

  char buffer[16];
  Str::Sprintf(buffer, "%d", wpm);
#if JAVELIN_CANVAS_WIDTH >= 130 && JAVELIN_CANVAS_HEIGHT >= 128
  const Font *font = &Font::HUGE_DIGITS;
#elif JAVELIN_CANVAS_WIDTH >= 64
  const Font *font = &Font::LARGE_DIGITS;
#else
  const Font *font = &Font::MEDIUM_DIGITS;
#endif
  DrawText(JAVELIN_CANVAS_WIDTH / 2, JAVELIN_CANVAS_HEIGHT * 2 / 5 + 16, font,
           TextAlignment::MIDDLE, buffer);

  font = &Font::DEFAULT;
  DrawText(JAVELIN_CANVAS_WIDTH / 2,
           JAVELIN_CANVAS_HEIGHT * 3 / 4 + font->height / 2, font,
           TextAlignment::MIDDLE, "wpm");
}

void Canvas::DrawStrokes(int strokes) {
  Clear();

  char buffer[16];
  Str::Sprintf(buffer, "%zu", strokes);

#if JAVELIN_CANVAS_WIDTH >= 130 && JAVELIN_CANVAS_HEIGHT >= 128
  const Font *font =
      Str::Length(buffer) <= 3 ? &Font::HUGE_DIGITS : &Font::LARGE_DIGITS;
#elif JAVELIN_CANVAS_WIDTH >= 128
  const Font *font = &Font::LARGE_DIGITS;
#elif JAVELIN_CANVAS_WIDTH >= 64
  const Font *font =
      Str::Length(buffer) <= 3 ? &Font::LARGE_DIGITS : &Font::MEDIUM_DIGITS;
#else
  const Font *font =
      Str::Length(buffer) <= 2 ? &Font::MEDIUM_DIGITS : &Font::SMALL_DIGITS;
#endif
  DrawText(JAVELIN_CANVAS_WIDTH / 2, JAVELIN_CANVAS_HEIGHT * 2 / 5 + 16, font,
           TextAlignment::MIDDLE, buffer);

  font = &Font::DEFAULT;
  DrawText(JAVELIN_CANVAS_WIDTH / 2,
           JAVELIN_CANVAS_HEIGHT * 3 / 4 + font->height / 2, font,
           TextAlignment::MIDDLE, "strokes");
}

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_WIDTH >= 96 && JAVELIN_CANVAS_HEIGHT >= 64

constexpr int STENO_LAYOUT_IMAGE_WIDTH = 0x59;
constexpr int STENO_LAYOUT_IMAGE_HEIGHT = 0x32;

constexpr uint8_t stenoLayoutImage[] = {
    0xdf, 0xff, 0xff, 0xff, 0x01, 0x00, 0x00, 0x51, 0x00, 0x00, 0x00, 0x03,
    0x00, 0x00, 0x51, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x00,
    0x00, 0x04, 0x00, 0x00, 0x51, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x51,
    0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x00, 0x00, 0x03, 0x00,
    0x00, 0xd1, 0xff, 0xff, 0xff, 0x01, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0x01, 0x00, 0x00, 0x51, 0x00,
    0x28, 0x00, 0x03, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x06, 0x00, 0x00,
    0x51, 0x00, 0x28, 0x00, 0x04, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x04,
    0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x28,
    0x00, 0x03, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0x01, 0x00, 0x00, 0x11,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0x01, 0x00,
    0x00, 0x51, 0x00, 0x28, 0x00, 0x03, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00,
    0x06, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x04, 0x00, 0x00, 0x51, 0x00,
    0x28, 0x00, 0x04, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x06, 0x00, 0x00,
    0x51, 0x00, 0x28, 0x00, 0x03, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0x01,
    0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xd1, 0xff, 0xef,
    0xff, 0xf1, 0xff, 0x00, 0x51, 0x00, 0x28, 0x00, 0x13, 0x80, 0x01, 0x51,
    0x00, 0x28, 0x00, 0x16, 0x00, 0x03, 0x51, 0x00, 0x28, 0x00, 0x14, 0x00,
    0x02, 0x51, 0x00, 0x28, 0x00, 0x14, 0x00, 0x02, 0x51, 0x00, 0x28, 0x00,
    0x16, 0x00, 0x03, 0x51, 0x00, 0x28, 0x00, 0x13, 0x80, 0x01, 0xd1, 0xff,
    0xef, 0xff, 0xf1, 0xff, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xd1, 0xff, 0xff, 0xff, 0xf1, 0xff, 0x00, 0x51, 0x00, 0x00, 0x00, 0x13,
    0x80, 0x01, 0x51, 0x00, 0x00, 0x00, 0x16, 0x00, 0x03, 0x51, 0x00, 0x00,
    0x00, 0x14, 0x00, 0x02, 0x51, 0x00, 0x00, 0x00, 0x14, 0x00, 0x02, 0x51,
    0x00, 0x00, 0x00, 0x16, 0x00, 0x03, 0x51, 0x00, 0x00, 0x00, 0x13, 0x80,
    0x01, 0xd1, 0xff, 0xff, 0xff, 0xf1, 0xff, 0x00, 0x11, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0xf1, 0xff, 0x00, 0x51, 0x00,
    0x28, 0x00, 0x13, 0x80, 0x01, 0x51, 0x00, 0x28, 0x00, 0x16, 0x00, 0x03,
    0x51, 0x00, 0x28, 0x00, 0x14, 0x00, 0x02, 0x51, 0x00, 0x28, 0x00, 0x14,
    0x00, 0x02, 0x51, 0x00, 0x28, 0x00, 0x16, 0x00, 0x03, 0x51, 0x00, 0x28,
    0x00, 0x13, 0x80, 0x01, 0xd1, 0xff, 0xef, 0xff, 0xf1, 0xff, 0x00, 0x11,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0xf1, 0xff,
    0x00, 0x51, 0x00, 0x28, 0x00, 0x13, 0x80, 0x01, 0x51, 0x00, 0x28, 0x00,
    0x16, 0x00, 0x03, 0x51, 0x00, 0x28, 0x00, 0x14, 0x00, 0x02, 0x51, 0x00,
    0x28, 0x00, 0x14, 0x00, 0x02, 0x51, 0x00, 0x28, 0x00, 0x16, 0x00, 0x03,
    0x51, 0x00, 0x28, 0x00, 0x13, 0x80, 0x01, 0xd1, 0xff, 0xef, 0xff, 0xf1,
    0xff, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xd1, 0xff, 0xef,
    0xff, 0x01, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x03, 0x00, 0x00, 0x51,
    0x00, 0x28, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x04, 0x00,
    0x00, 0x51, 0x00, 0x28, 0x00, 0x04, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00,
    0x06, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x03, 0x00, 0x00, 0xd1, 0xff,
    0xef, 0xff, 0x01, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xd1, 0xff, 0xef, 0xff, 0x01, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x03,
    0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x28,
    0x00, 0x04, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x04, 0x00, 0x00, 0x51,
    0x00, 0x28, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x03, 0x00,
    0x00, 0xd1, 0xff, 0xef, 0xff, 0x01, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0xd1, 0xff, 0xef, 0xff, 0x01, 0x00, 0x00, 0x51, 0x00,
    0x28, 0x00, 0x03, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x06, 0x00, 0x00,
    0x51, 0x00, 0x28, 0x00, 0x04, 0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x04,
    0x00, 0x00, 0x51, 0x00, 0x28, 0x00, 0x06, 0x00, 0x00, 0x51, 0x00, 0x28,
    0x00, 0x03, 0x00, 0x00, 0xdf, 0xff, 0xef, 0xff, 0x01, 0x00, 0x00,
};

constexpr StenoLayoutKeyData LAYOUT_DATA[] = {
    {1, 1, 87, 3},   // #
    {1, 7, 6, 27},   // S
    {10, 7, 6, 12},  // T
    {10, 22, 6, 12}, // K
    {19, 7, 6, 12},  // P
    {19, 22, 6, 12}, // W
    {28, 7, 6, 12},  // H
    {28, 22, 6, 12}, // R
    {28, 37, 6, 12}, // A
    {37, 37, 6, 12}, // O
    {37, 7, 6, 27},  // *
    {46, 37, 6, 12}, // E
    {55, 37, 6, 12}, // U
    {46, 7, 6, 12},  // F
    {46, 22, 6, 12}, // R
    {55, 7, 6, 12},  // P
    {55, 22, 6, 12}, // B
    {64, 7, 6, 12},  // L
    {64, 22, 6, 12}, // G
    {73, 7, 6, 12},  // T
    {73, 22, 6, 12}, // S
    {82, 7, 6, 12},  // D
    {82, 22, 6, 12}, // Z
};

void Canvas::DrawStenoLayout(StenoStroke stroke) {
  const bool previousDrawColor = drawColor;
  drawColor = true;

  static bool hasInitialized = false;
  static uint32_t cache[JAVELIN_CANVAS_WIDTH * JAVELIN_CANVAS_HEIGHT / 32];

  constexpr int X_OFFSET =
      JAVELIN_CANVAS_WIDTH / 2 - STENO_LAYOUT_IMAGE_WIDTH / 2;
  constexpr int Y_OFFSET =
      JAVELIN_CANVAS_HEIGHT / 2 - STENO_LAYOUT_IMAGE_HEIGHT / 2 + 7;

  if (!hasInitialized) {
    hasInitialized = true;
    Clear();

    DrawBitmapImage(X_OFFSET, Y_OFFSET, STENO_LAYOUT_IMAGE_WIDTH,
                    STENO_LAYOUT_IMAGE_HEIGHT, stenoLayoutImage);
    Mem::Copy(cache, buffer32, sizeof(buffer32));
  } else {
    dirty = true;
    Mem::Copy(buffer32, cache, sizeof(buffer32));
  }

  for (size_t i = 0; i < sizeof(LAYOUT_DATA) / sizeof(*LAYOUT_DATA); ++i) {
    if (stroke.GetKeyState() & (1 << i)) {
      const StenoLayoutKeyData &data = LAYOUT_DATA[i];
      const int x = X_OFFSET + data.x;
      const int y = Y_OFFSET + data.y;
      DrawRect(x, y, x + data.width, y + data.height);
    }
  }

  drawColor = previousDrawColor;
}

#else

void Canvas::DrawStenoLayout(StenoStroke stroke) {
  // Not supported.
}

#endif

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_WIDTH >= 160 &&                                             \
    JAVELIN_CANVAS_LAYOUT == JAVELIN_CANVAS_LAYOUT_ROW_MAJOR

// Advance, then 9 bytes of pixel data
constexpr uint8_t PAPER_TAPE_FONT_DATA[] = {
    6, 0x00, 0x0c, 0x0c, 0x1f, 0x0c, 0x1f, 0x0c, 0x0c, 0x00, // #
    7, 0x1e, 0x21, 0x01, 0x01, 0x1e, 0x20, 0x20, 0x21, 0x1e, // S
    8, 0x7f, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, // T
    7, 0x21, 0x11, 0x09, 0x05, 0x03, 0x05, 0x09, 0x11, 0x21, // K
    7, 0x1f, 0x21, 0x21, 0x21, 0x1f, 0x01, 0x01, 0x01, 0x01, // P
    8, 0x41, 0x41, 0x41, 0x41, 0x49, 0x49, 0x49, 0x49, 0x36, // W
    7, 0x21, 0x21, 0x21, 0x21, 0x3f, 0x21, 0x21, 0x21, 0x21, // H
    7, 0x1f, 0x21, 0x21, 0x21, 0x1f, 0x21, 0x21, 0x21, 0x21, // R
    7, 0x1e, 0x21, 0x21, 0x21, 0x3f, 0x21, 0x21, 0x21, 0x21, // A
    7, 0x1e, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x1e, // O
    5, 0x00, 0x00, 0x09, 0x06, 0x06, 0x09, 0x00, 0x00, 0x00, // *
    7, 0x3f, 0x01, 0x01, 0x01, 0x0f, 0x01, 0x01, 0x01, 0x3f, // E
    7, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x1e, // U
    7, 0x3f, 0x01, 0x01, 0x01, 0x0f, 0x01, 0x01, 0x01, 0x01, // F
    7, 0x1f, 0x21, 0x21, 0x21, 0x1f, 0x21, 0x21, 0x21, 0x21, // R
    7, 0x1f, 0x21, 0x21, 0x21, 0x1f, 0x01, 0x01, 0x01, 0x01, // P
    7, 0x1f, 0x21, 0x21, 0x21, 0x1f, 0x21, 0x21, 0x21, 0x1f, // B
    7, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x3f, // L
    7, 0x1e, 0x21, 0x01, 0x01, 0x39, 0x21, 0x21, 0x21, 0x1e, // G
    8, 0x7f, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, // T
    7, 0x1e, 0x21, 0x01, 0x01, 0x1e, 0x20, 0x20, 0x21, 0x1e, // S
    7, 0x1f, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x1f, // D
    7, 0x3f, 0x20, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01, 0x3f, // Z
};

void Canvas::DrawPaperTape(const StenoStroke *strokes, size_t length,
                           size_t instanceIndex) {
  const size_t PIXELS_PER_ROW = 10;

#if !defined(MAXIMUM_PAPER_TAPE_STROKES)
  constexpr size_t MAXIMUM_PAPER_TAPE_STROKES =
      JAVELIN_CANVAS_HEIGHT / PIXELS_PER_ROW;
#endif

  const size_t strokesToShow =
      length < MAXIMUM_PAPER_TAPE_STROKES ? length : MAXIMUM_PAPER_TAPE_STROKES;

  const size_t startingStroke = length - strokesToShow;
  int y = JAVELIN_CANVAS_HEIGHT - 10 * strokesToShow;
  Clear();

  for (size_t i = startingStroke; i < length; ++i, y += PIXELS_PER_ROW) {
    const uint32_t stroke = strokes[i].GetKeyState();
    uint8_t *p = &buffer8[y * (JAVELIN_CANVAS_WIDTH / 8)];
    uint32_t pixelOffset = 0;

    const uint8_t *f = PAPER_TAPE_FONT_DATA;
    constexpr size_t START_STROKE_INDEX = 0;
    constexpr size_t END_STROKE_INDEX = 23;

    for (size_t i = START_STROKE_INDEX; i < END_STROKE_INDEX; ++i) {
      const int width = *f++;
      if (stroke & (1 << i)) {
        uint8_t *pp = &p[pixelOffset >> 3];
        uint32_t shift = pixelOffset & 7;
        for (int yy = 0; yy < 9; ++yy) {
          uint32_t data = pp[0] | (pp[1] << 8);
          data |= *f++ << shift;
          pp[0] = data;
          pp[1] = data >> 8;
          pp += JAVELIN_CANVAS_WIDTH / 8;
        }
      } else {
        f += 9;
      }
      pixelOffset += width;
    }
  }
}

#else

constexpr uint8_t PAPER_TAPE_FONT_DATA[] = {
    5, 0x14, 0x3e, 0x14, 0x3e, 0x14, // #
    4, 0x24, 0x4a, 0x52, 0x24,       // S
    5, 0x02, 0x02, 0x7e, 0x02, 0x02, // T
    4, 0x7e, 0x18, 0x24, 0x42,       // K
    4, 0x7e, 0x12, 0x12, 0x0c,       // P
    5, 0x3e, 0x40, 0x30, 0x40, 0x3e, // W
    4, 0x7e, 0x10, 0x10, 0x7e,       // H
    4, 0x7e, 0x12, 0x12, 0x6c,       // R
    4, 0x7c, 0x12, 0x12, 0x7c,       // A
    4, 0x3c, 0x42, 0x42, 0x3c,       // O
    5, 0x24, 0x18, 0x7e, 0x18, 0x24, // *
    4, 0x7e, 0x52, 0x52, 0x42,       // E
    4, 0x3e, 0x40, 0x40, 0x3e,       // U
    4, 0x7e, 0x12, 0x12, 0x02,       // F
    4, 0x7e, 0x12, 0x12, 0x6c,       // R
    4, 0x7e, 0x12, 0x12, 0x0c,       // P
    4, 0x7e, 0x52, 0x52, 0x2c,       // B
    4, 0x7e, 0x40, 0x40, 0x40,       // L
    4, 0x3c, 0x42, 0x52, 0x34,       // G
    5, 0x02, 0x02, 0x7e, 0x02, 0x02, // T
    4, 0x24, 0x4a, 0x52, 0x24,       // S
    4, 0x7e, 0x42, 0x42, 0x3c,       // D
    4, 0x62, 0x52, 0x4a, 0x46,       // Z
};

void Canvas::DrawPaperTape(const StenoStroke *strokes, size_t length,
                           size_t instanceIndex) {
  Clear();

#if JAVELIN_CANVAS_WIDTH >= 64
  constexpr size_t MAXIMUM_PAPER_TAPE_STROKES = JAVELIN_CANVAS_HEIGHT / 8;
  const size_t startingStroke = length > MAXIMUM_PAPER_TAPE_STROKES
                                    ? length - MAXIMUM_PAPER_TAPE_STROKES
                                    : 0;
  size_t lineOffset = length < MAXIMUM_PAPER_TAPE_STROKES
                          ? MAXIMUM_PAPER_TAPE_STROKES - length
                          : 0;

  if (lineOffset >= 2) {
    DrawLine(0, 0, JAVELIN_CANVAS_WIDTH, 0);
    DrawLine(JAVELIN_CANVAS_WIDTH - 1, 0, JAVELIN_CANVAS_WIDTH - 1, 15);
    DrawLine(0, 15, JAVELIN_CANVAS_WIDTH, 15);
    DrawLine(0, 0, 0, 15);
    DrawText(JAVELIN_CANVAS_WIDTH / 2, 12, &Font::DEFAULT,
             TextAlignment::MIDDLE, "Paper Tape");
  }

  for (size_t i = startingStroke; i < length; ++i) {
    const uint32_t stroke = strokes[i].GetKeyState();
    uint8_t *p = &buffer8[lineOffset++];
    const uint8_t *f = PAPER_TAPE_FONT_DATA;

#if JAVELIN_CANVAS_WIDTH >= 122
    constexpr size_t START_STROKE_INDEX = 0;
    constexpr size_t END_STROKE_INDEX = 23;
    p += ((JAVELIN_CANVAS_WIDTH - 122) / 2) * JAVELIN_CANVAS_HEIGHT / 8;
#else
    size_t START_STROKE_INDEX = 0;
    size_t END_STROKE_INDEX = 11;
    if (instanceIndex == 1) {
      START_STROKE_INDEX = 11;
      END_STROKE_INDEX = 23;
      f += 59; // Offset of 'O'
      p += ((JAVELIN_CANVAS_WIDTH - 60) / 2) * JAVELIN_CANVAS_HEIGHT / 8;
    } else {
      p += ((JAVELIN_CANVAS_WIDTH - 58) / 2) * JAVELIN_CANVAS_HEIGHT / 8;
    }

#endif

    for (size_t i = START_STROKE_INDEX; i < END_STROKE_INDEX; ++i) {
      const int width = *f++;
      if (stroke & (1 << i)) {
        for (int x = 0; x < width; ++x) {
          *p = *f++;
          p += JAVELIN_CANVAS_HEIGHT / 8;
        }
      } else {
        p += width * (JAVELIN_CANVAS_HEIGHT / 8);
        f += width;
      }
      p += JAVELIN_CANVAS_HEIGHT / 8;
    }
  }
#endif
}
#endif

//---------------------------------------------------------------------------

static const uint8_t *FindNonZeroByte(const uint8_t *p) {
#if JAVELIN_CPU_CORTEX_M4 || JAVELIN_CPU_CORTEX_M33
  const uint32_t *v = (const uint32_t *)p;
  uint32_t value;
  while ((value = *v++) == 0) {
  }

  // This trick reduces one instruction in the loop above
  asm volatile("" : "+r"(v));

  return (const uint8_t *)(v - 1) +
         (__builtin_clz(__builtin_bswap32(value)) >> 3);
#else
  while (*p == '\0') {
    ++p;
  }
  return p;
#endif
}

size_t Canvas::GetMaximumCompressedSize() {
  return (sizeof(buffer8) + 2 * sizeof(buffer8) / 255 + 2) + 1;
}

// The maximum this grows the data by is 2 bytes every 255 + 2
size_t Canvas::Compress(uint8_t *destination) const {
  // Fast simple compression tailored to the kinds of images displayed.
  // Format is:
  //  <length of zero bytes> <length of data bytes> <data>

  const uint8_t *source = buffer8;
  size_t length = sizeof(buffer8);

  const uint8_t *end = source + length;
  uint8_t *p = destination;

  while (source < end) {
    const uint8_t *zeroByteStart = source;

    // _sentinel removes the need for source < end check.
    // This allows the faster implementation below.
    // while (source < end && *source == 0) {
    //   ++source;
    // }
    source = FindNonZeroByte(source);

    size_t zeroByteCount = source - zeroByteStart;
    while (zeroByteCount > 255) {
      *p++ = 255;
      *p++ = 0;
      zeroByteCount -= 255;
    }

    *p++ = zeroByteCount;

    uint8_t *counterByte = p++;
    const uint8_t *const sourceStart = source;
    const uint8_t *const blockEnd = source + 255 < end ? source + 255 : end;
    while (source < blockEnd) {
      if (source[0] == 0) {
        // Check whether it's smaller just to include to 0 byte into the
        // data block.
        if (source + 1 >= blockEnd || source[1] == 0) {
          break;
        }
      }
      *p++ = *source++;
    }
    *counterByte = source - sourceStart;
  }
  return p - destination;
}

void Canvas::Decompress(const uint8_t *source, size_t length) {
  uint8_t *destination = buffer8;
  const uint8_t *end = source + length;
  while (source < end) {
    size_t zeroBytesCount = *source++;
    while (zeroBytesCount) {
      *destination++ = 0;
      --zeroBytesCount;
    }

    size_t dataBytesCount = *source++;
    while (dataBytesCount) {
      *destination++ = *source++;
      --dataBytesCount;
    }
  }
}

#endif

//---------------------------------------------------------------------------
