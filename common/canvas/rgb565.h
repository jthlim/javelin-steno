//---------------------------------------------------------------------------

#pragma once
#include "canvas.h"
#include JAVELIN_BOARD_CONFIG

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_RGB565

//---------------------------------------------------------------------------

#include "javelin/color.h"
#include "javelin/font/text_alignment.h"
#include "javelin/stroke.h"

//---------------------------------------------------------------------------

struct Font;
enum class FontId : uint32_t;

//---------------------------------------------------------------------------

class Canvas {
public:
  bool dirty;
  Color drawColor = Color{0xff, 0xff, 0xff};
  uint16_t drawColor565 = 0xffff;

  uint8_t _filler[2];

  union {
    uint8_t buffer8[2 * JAVELIN_CANVAS_WIDTH * JAVELIN_CANVAS_HEIGHT];
    uint16_t buffer16[JAVELIN_CANVAS_WIDTH * JAVELIN_CANVAS_HEIGHT];
    uint32_t buffer32[JAVELIN_CANVAS_WIDTH * JAVELIN_CANVAS_HEIGHT / 2];
  };

  void SetDrawColor(int color);
  void SetDrawColor(int r, int g, int b);

  void Clear();
  void DrawLine(int x0, int y0, int x1, int y1);
  void DrawRect(int left, int top, int right, int bottom);
  void DrawCircle(int centerX, int centerY, int radius, int lineThickness);
  void DrawRoundedRect(int left, int top, int right, int bottom,
                       int cornerRadius, int lineThickness);
  void DrawBitmapImage(int x, int y, int width, int height,
                       const uint8_t *data);
  void DrawLuminanceImage(int x, int y, int width, int height,
                          const uint8_t *data);
  void DrawRgb332Image(int x, int y, int width, int height,
                       const uint8_t *data);
  void DrawRgb565Image(int x, int y, int width, int height,
                       const uint8_t *data);
  void DrawRgb888Image(int x, int y, int width, int height,
                       const uint8_t *data);
  void DrawAlpha8Image(int x, int y, int width, int height,
                       const uint8_t *data);
  void DrawArgb1555Image(int x, int y, int width, int height,
                         const uint8_t *data);
  void DrawRgba8888Image(int x, int y, int width, int height,
                         const uint8_t *data);
  void DrawLuminanceRange(int x, int y, int width, int height,
                          const uint8_t *data, int min, int max);
  void DrawText(int x, int y, const Font *font, TextAlignment alignment,
                const char *text);
  void SetPixel(uint32_t x, uint32_t y);

  void RunConwayStep();

  void DrawPaperTape(const StenoStroke *strokes, size_t length);
  void DrawStenoLayout(StenoStroke stroke);
  void DrawWpm(int wpm);
  void DrawStrokes(int strokes);
};

//---------------------------------------------------------------------------

#endif

//---------------------------------------------------------------------------