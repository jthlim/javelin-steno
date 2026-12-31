//---------------------------------------------------------------------------

#include "rgb111.h"

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_RGB111

//---------------------------------------------------------------------------

#include "javelin/cast.h"
#include "javelin/font/monochrome/font.h"
#include "javelin/str.h"
#include "javelin/utf8_pointer.h"

//---------------------------------------------------------------------------

void Canvas::SetDrawColor(int r, int g, int b) {
  r = (r >> 7) & 1;
  g = (g >> 7) & 1;
  b = (b >> 7) & 1;
  SetDrawColor((r << 2) | (g << 1) | b);
}

void Canvas::SetDrawColor(int color) { drawColor = color * 0x1010101; }

//---------------------------------------------------------------------------

inline uint32_t CalculateByteIndex(uint32_t x, uint32_t y) {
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

  const size_t byteIndex = CalculateByteIndex(x, y);
  buffer8[byteIndex] = drawColor;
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
    const size_t endByteIndex = CalculateByteIndex(x1, y1);
    uint8_t *const buffer = buffer8;
    while (true) {
      const size_t byteIndex = CalculateByteIndex(x0, y0);
      buffer[byteIndex] = drawColor;

      if (byteIndex == endByteIndex) [[unlikely]] {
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
  if (right - left >= 4) {
    for (int y = top; y < bottom; ++y) {
      uint8_t *buffer = &buffer8[y * JAVELIN_CANVAS_WIDTH];
      for (int x = left; x + 4 < right; x += 4) {
        Cast<uint32_t>::Write(&buffer[x], drawColor);
      }
      Cast<uint32_t>::Write(&buffer[right - 4], drawColor);
    }
  } else {
    for (int y = top; y < bottom; ++y) {
      uint8_t *buffer = &buffer8[y * JAVELIN_CANVAS_WIDTH];
      for (int x = left; x < right; ++x) {
        buffer[x] = drawColor;
      }
    }
  }
#else
#error Unsupported rotation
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
    const int startH = y < 0 ? -y : 0;
    const int endH =
        y + height > JAVELIN_CANVAS_HEIGHT ? JAVELIN_CANVAS_HEIGHT - y : height;
    const int startY = y + startH;

    uint8_t *const py = &buffer8[startY * JAVELIN_CANVAS_WIDTH];
    for (; x < endX; ++x, data += bytesPerColumn) {
      uint8_t *p = py + x;
      for (int h = startH; h < endH; ++h, p += JAVELIN_CANVAS_WIDTH) {
        if (data[h >> 3] & (1 << (h & 7))) {
          *p = drawColor;
        }
      }
    }
    return;
  }

  uint8_t *const py = &buffer8[y * JAVELIN_CANVAS_WIDTH];
  for (; x < endX; ++x) {
    uint8_t *p = py + x;
    for (int h = 0; h < height; h += 8, p += 8 * JAVELIN_CANVAS_WIDTH) {
      uint32_t pixels = *data++;
      if (pixels == 0) {
        continue;
      }

      uint8_t *localP = p;
      for (; pixels; localP += JAVELIN_CANVAS_WIDTH, pixels >>= 1) {
        if (pixels & 1) {
          *localP = drawColor;
        }
      }
    }
  }

#else
#error Unsupported rotation
#endif
}

void Canvas::DrawLuminanceRange(int x, int y, int width, int height,
                                const uint8_t *data, int min, int max) {
  // TODO.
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

void Canvas::DrawPaperTape(const StenoStroke *strokes, size_t length,
                           size_t instanceIndex) {
  // TODO
}

void Canvas::DrawStenoLayout(StenoStroke stroke) {
  // TODO
}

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

//---------------------------------------------------------------------------

#endif

//---------------------------------------------------------------------------
