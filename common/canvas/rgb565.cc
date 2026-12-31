//---------------------------------------------------------------------------

#include "rgb565.h"

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_RGB565

//---------------------------------------------------------------------------

#include "javelin/font/monochrome/font.h"
#include "javelin/str.h"
#include "javelin/utf8_pointer.h"

//---------------------------------------------------------------------------

void Canvas::SetDrawColor(int r, int g, int b) {
  const Color rgb = {.r = uint8_t(r), .g = uint8_t(g), .b = uint8_t(b)};
  drawColor = rgb;
  drawColor565 = rgb.To565();
}

void Canvas::SetDrawColor(int color) {
  SetDrawColor((uint8_t)(color >> 16), (uint8_t)(color >> 8), (uint8_t)color);
}

//---------------------------------------------------------------------------

void Canvas::SetPixel(uint32_t x, uint32_t y) {
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const size_t pixelIndex = y * JAVELIN_CANVAS_WIDTH + x;
  buffer16[pixelIndex] = drawColor565;
}

void Canvas::Clear() {
  dirty = true;
  Mem::Clear(buffer32);
}

void Canvas::DrawLine(int x0, int y0, int x1, int y1) {
  dirty = true;

  // Use balanced Bresenham's line algorithm:
  // https://en.wikipedia.org/wiki/Bresenham's_line_algorithm
  const int dx = abs(x1 - x0);
  const int sx = x0 < x1 ? 1 : -1;
  const int dy = -abs(y1 - y0);
  const int sy = y0 < y1 ? 1 : -1;
  int error = dx + dy;

  if ((uint32_t)x0 < JAVELIN_CANVAS_WIDTH &&
      (uint32_t)x1 < JAVELIN_CANVAS_WIDTH &&
      (uint32_t)y0 < JAVELIN_CANVAS_HEIGHT &&
      (uint32_t)y1 < JAVELIN_CANVAS_HEIGHT) {
    const uint16_t color = drawColor565;
    const int pyStep = sy * JAVELIN_CANVAS_WIDTH;
    uint16_t *p = &buffer16[y0 * JAVELIN_CANVAS_WIDTH + x0];
    const uint16_t *const end = &buffer16[y1 * JAVELIN_CANVAS_WIDTH + x1];

    while (true) {
      *p = color;
      if (p == end) {
        return;
      }

      const int e2 = 2 * error;
      if (e2 >= dy) {
        error += dy;
        p += sx;
      }
      if (e2 <= dx) {
        error += dx;
        p += pyStep;
      }
    }
  }

  while (true) {
    SetPixel(x0, y0);
    if (x0 == x1 && y0 == y1) {
      return;
    }

    const int e2 = 2 * error;
    if (e2 >= dy) {
      error += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      error += dx;
      y0 += sy;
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
  const int width = right - left;

  if (top < 0) {
    top = 0;
  }
  if (bottom >= JAVELIN_CANVAS_HEIGHT) {
    bottom = JAVELIN_CANVAS_HEIGHT;
  }

  dirty = true;

  uint16_t *p = &buffer16[top * JAVELIN_CANVAS_WIDTH + left];
  for (int y = top; y < bottom; y++) {
    for (int x = 0; x < width; ++x) {
      p[x] = drawColor565;
    }
    p += JAVELIN_CANVAS_WIDTH;
  }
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

  uint16_t *p = &buffer16[x];

  const int endX = x + width;
  if (endX > JAVELIN_CANVAS_WIDTH) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }

  while (width > 0) {
    for (int yy = 0, topY = y; yy < bytesPerColumn; ++yy, topY += 8) {
      int v = *data++;
#pragma GCC unroll 8
      for (int i = 0; i < 8; ++i) {
        if (v & (1 << i)) {
          const uint32_t pixelY = topY + i;
          if (pixelY < JAVELIN_CANVAS_HEIGHT) {
            p[pixelY * JAVELIN_CANVAS_WIDTH] = drawColor565;
          }
        }
      }
    }

    p++;
    --width;
  }
}

void Canvas::DrawLuminanceImage(int x, int y, int width, int height,
                                const uint8_t *data) {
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

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, data += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      *p++ = drawColor.Scale(*data++).To565();
    }
  }
}

void Canvas::DrawRgb332Image(int x, int y, int width, int height,
                             const uint8_t *data) {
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

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, data += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      const uint32_t v = *data++;
      const uint32_t r = (v >> 5) & 7;
      const uint32_t g = (v >> 2) & 7;
      const uint32_t b = v & 3;
      *p++ = (r << 13) | (g << 8) | (b << 3);
    }
  }
}

void Canvas::DrawRgb565Image(int x, int y, int width, int height,
                             const uint8_t *data) {
  // It's all off the screen.
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const int imageWidth = width;
  const uint16_t *rgbData = (const uint16_t *)data;
  if (y < 0) {
    height += y;
    if (height <= 0) {
      return;
    }
    rgbData -= y * width;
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
    rgbData -= x;
    x = 0;
  }
  if (width > JAVELIN_CANVAS_WIDTH - x) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }

  const int dataAdvance = imageWidth - width;
  dirty = true;

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  if (bufferAdvance == 0 && dataAdvance == 0) {
    memcpy(p, rgbData, width * height * sizeof(uint16_t));
    return;
  }

  for (; height > 0; --height, rgbData += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      *p++ = *rgbData++;
    }
  }
}

void Canvas::DrawRgb888Image(int x, int y, int width, int height,
                             const uint8_t *data) {
  // It's all off the screen.
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const int imageWidth = width;
  const Color *rgbData = (const Color *)data;
  if (y < 0) {
    height += y;
    if (height <= 0) {
      return;
    }
    rgbData -= y * width;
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
    rgbData -= x;
    x = 0;
  }

  if (width > JAVELIN_CANVAS_WIDTH - x) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }
  const int dataAdvance = imageWidth - width;

  dirty = true;

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, rgbData += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      *p++ = rgbData->To565();
      ++rgbData;
    }
  }
}

void Canvas::DrawAlpha8Image(int x, int y, int width, int height,
                             const uint8_t *data) {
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

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, data += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      const uint32_t a = *data++;
      if (a != 0) {
        if (a == 255) {
          *p = drawColor565;
        } else {
          const Color c = Color::From565(*p);
          *p = c.Blend(drawColor, a).To565();
        }
      }
      ++p;
    }
  }
}

void Canvas::DrawArgb1555Image(int x, int y, int width, int height,
                               const uint8_t *data) {
  // It's all off the screen.
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const int imageWidth = width;
  const uint16_t *rgbData = (const uint16_t *)data;
  if (y < 0) {
    height += y;
    if (height <= 0) {
      return;
    }
    rgbData -= y * width;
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
    rgbData -= x;
    x = 0;
  }
  if (width > JAVELIN_CANVAS_WIDTH - x) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }
  const int dataAdvance = imageWidth - width;

  dirty = true;

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, rgbData += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      const uint16_t v = *rgbData++;
      if (v & 0x8000) {
        // Convert argb1555 to rgb565
        *p = ((v << 1) & 0xffc0) | (v & 0x1f);
      }
      ++p;
    }
  }
}

void Canvas::DrawRgba8888Image(int x, int y, int width, int height,
                               const uint8_t *data) {
  // It's all off the screen.
  if (x >= JAVELIN_CANVAS_WIDTH || y >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const int imageWidth = width;
  const ColorRgba *rgbaData = (const ColorRgba *)data;
  if (y < 0) {
    height += y;
    if (height <= 0) {
      return;
    }
    rgbaData -= y * width;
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
    rgbaData -= x;
    x = 0;
  }

  if (width > JAVELIN_CANVAS_WIDTH - x) {
    width = JAVELIN_CANVAS_WIDTH - x;
  }
  const int dataAdvance = imageWidth - width;

  dirty = true;

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, rgbaData += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      const Color c = Color::From565(*p);
      *p++ = c.Blend(*rgbaData, rgbaData->a).To565();
      ++rgbaData;
    }
  }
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

  uint16_t *p = &buffer16[y * JAVELIN_CANVAS_WIDTH + x];
  const int bufferAdvance = JAVELIN_CANVAS_WIDTH - width;

  for (; height > 0; --height, data += dataAdvance, p += bufferAdvance) {
    for (int xx = 0; xx < width; ++xx) {
      const int32_t v = *data++;
      if (min <= v && v < max) {
        *p = drawColor565;
      }
      ++p;
    }
  }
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
  DrawText(JAVELIN_CANVAS_WIDTH / 2,
           JAVELIN_CANVAS_HEIGHT / 2 - font->height / 2 +
               3 * font->baseline / 4,
           font, TextAlignment::MIDDLE, buffer);

  font = &Font::DEFAULT;
  DrawText(JAVELIN_CANVAS_WIDTH / 2,
           JAVELIN_CANVAS_HEIGHT * 3 / 4 + font->baseline / 2, font,
           TextAlignment::MIDDLE, "wpm");
}

void Canvas::DrawStrokes(int strokes) {
  Clear();

  char buffer[16];
  Str::Sprintf(buffer, "%d", strokes);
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
  DrawText(JAVELIN_CANVAS_WIDTH / 2,
           JAVELIN_CANVAS_HEIGHT / 2 - font->height / 2 +
               3 * font->baseline / 4,
           font, TextAlignment::MIDDLE, buffer);

  font = &Font::DEFAULT;
  DrawText(JAVELIN_CANVAS_WIDTH / 2,
           JAVELIN_CANVAS_HEIGHT * 3 / 4 + font->baseline / 2, font,
           TextAlignment::MIDDLE, "strokes");
}

//---------------------------------------------------------------------------

#endif

//---------------------------------------------------------------------------
