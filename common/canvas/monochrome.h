//---------------------------------------------------------------------------

#pragma once
#include "canvas.h"
#include JAVELIN_BOARD_CONFIG

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_MONOCHROME

//---------------------------------------------------------------------------

#include "javelin/font/text_alignment.h"
#include "javelin/stroke.h"

//---------------------------------------------------------------------------

struct Font;
enum class FontId : uint32_t;

//---------------------------------------------------------------------------

class Canvas {
public:
  bool dirty;
  bool drawColor = true;

  struct {
    union {
      uint8_t buffer8[JAVELIN_CANVAS_WIDTH * JAVELIN_CANVAS_HEIGHT / 8];
      uint32_t buffer32[JAVELIN_CANVAS_WIDTH * JAVELIN_CANVAS_HEIGHT / 32];
    };
    // Used by compress routine to avoid < end checks.
    uint8_t _sentinel = 0xff;
  };

  void SetDrawColor(int color) { drawColor = color != 0; }

  // None of these will take effect until Update() is called.
  void Clear();
  void DrawLine(int x0, int y0, int x1, int y1);
  void DrawRect(int left, int top, int right, int bottom);
  void DrawCircle(int centerX, int centerY, int radius, int lineThickness);
  void DrawRoundedRect(int left, int top, int right, int bottom,
                       int cornerRadius, int lineThickness);
  void DrawBitmapImage(int x, int y, int width, int height,
                       const uint8_t *data);
  void DrawLuminanceRange(int x, int y, int width, int height,
                          const uint8_t *data, int min, int max);
  void DrawText(int x, int y, const Font *font, TextAlignment alignment,
                const char *text);
  void SetPixel(uint32_t x, uint32_t y);

  void DrawPaperTape(const StenoStroke *strokes, size_t length,
                     size_t instanceIndex);
  void DrawStenoLayout(StenoStroke stroke);
  void DrawWpm(int wpm);
  void DrawStrokes(int strokes);

  static size_t GetMaximumCompressedSize();
  size_t Compress(uint8_t *destination) const;
  void Decompress(const uint8_t *source, size_t length);
};

//---------------------------------------------------------------------------

#endif

//---------------------------------------------------------------------------