//---------------------------------------------------------------------------

#include "monochrome.h"
#include "rgb111.h"
#include "rgb565.h"

//---------------------------------------------------------------------------

#if JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_MONOCHROME ||                   \
    JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_RGB111 ||                       \
    JAVELIN_CANVAS_TYPE == JAVELIN_CANVAS_TYPE_RGB565

//---------------------------------------------------------------------------

void Canvas::DrawCircle(int centerX, int centerY, int radius,
                        int lineThickness) {
  if (radius <= 0 || lineThickness <= 0) {
    return;
  }
  if (centerX + radius < 0 || centerY + radius < 0 ||
      centerX - radius >= JAVELIN_CANVAS_WIDTH ||
      centerY - radius >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const bool isFilled = lineThickness >= radius;
  const int outerLimit = radius * radius + radius;
  const int innerRadius = isFilled ? 0 : radius - lineThickness;
  const int innerLimit = innerRadius * innerRadius + innerRadius;

  int xOut = radius;
  int xIn = innerRadius;

  for (int dy = 0; dy <= radius; ++dy) {
    const int dy2 = dy * dy;
    while (xOut * xOut + dy2 > outerLimit) {
      --xOut;
    }

    const bool hasInner = !isFilled && dy <= innerRadius;
    if (hasInner) {
      while (xIn * xIn + dy2 > innerLimit) {
        --xIn;
      }
    }

    const int yTop = centerY - dy;
    const int yBottom = centerY + dy;

    if (hasInner) {
      DrawRect(centerX - xOut, yTop, centerX - xIn, yTop + 1);
      DrawRect(centerX + xIn + 1, yTop, centerX + xOut + 1, yTop + 1);
      if (dy > 0) {
        DrawRect(centerX - xOut, yBottom, centerX - xIn, yBottom + 1);
        DrawRect(centerX + xIn + 1, yBottom, centerX + xOut + 1, yBottom + 1);
      }
    } else {
      DrawRect(centerX - xOut, yTop, centerX + xOut + 1, yTop + 1);
      if (dy > 0) {
        DrawRect(centerX - xOut, yBottom, centerX + xOut + 1, yBottom + 1);
      }
    }
  }
}

void Canvas::DrawRoundedRect(int left, int top, int right, int bottom,
                             int cornerRadius, int lineThickness) {
  const int width = right - left;
  const int height = bottom - top;
  if (width <= 0 || height <= 0 || lineThickness <= 0) {
    return;
  }
  if (right <= 0 || bottom <= 0 || left >= JAVELIN_CANVAS_WIDTH ||
      top >= JAVELIN_CANVAS_HEIGHT) {
    return;
  }

  const int minDimension = width < height ? width : height;
  const int maxCornerRadius = minDimension / 2;
  if (cornerRadius < 0) {
    cornerRadius = 0;
  } else if (cornerRadius > maxCornerRadius) {
    cornerRadius = maxCornerRadius;
  }

  const bool isFilled = lineThickness * 2 >= minDimension;

  if (cornerRadius == 0) {
    if (isFilled) {
      DrawRect(left, top, right, bottom);
    } else {
      DrawRect(left, top, right, top + lineThickness);
      DrawRect(left, bottom - lineThickness, right, bottom);
      DrawRect(left, top + lineThickness, left + lineThickness,
               bottom - lineThickness);
      DrawRect(right - lineThickness, top + lineThickness, right,
               bottom - lineThickness);
    }
    return;
  }

  const int outerLimit = cornerRadius * cornerRadius;
  const int innerRadius = isFilled || lineThickness >= cornerRadius
                              ? 0
                              : cornerRadius - lineThickness;
  const int innerLimit = innerRadius * innerRadius;

  int xOut = cornerRadius - 1;
  int xIn = innerRadius - 1;

  for (int dy = 0; dy < cornerRadius; ++dy) {
    const int dyTerm = dy * (dy + 1);
    while (xOut * (xOut + 1) + dyTerm >= outerLimit) {
      --xOut;
    }

    const int outerInset = cornerRadius - 1 - xOut;
    const int outerLeft = left + outerInset;
    const int outerRight = right - outerInset;

    const int yTop = top + (cornerRadius - 1 - dy);
    const int yBottom = bottom - cornerRadius + dy;

    if (dy < innerRadius) {
      while (xIn * (xIn + 1) + dyTerm >= innerLimit) {
        --xIn;
      }
      const int innerInset = cornerRadius - 1 - xIn;
      const int innerLeft = left + innerInset;
      const int innerRight = right - innerInset;

      DrawRect(outerLeft, yTop, innerLeft, yTop + 1);
      DrawRect(innerRight, yTop, outerRight, yTop + 1);
      DrawRect(outerLeft, yBottom, innerLeft, yBottom + 1);
      DrawRect(innerRight, yBottom, outerRight, yBottom + 1);
    } else {
      DrawRect(outerLeft, yTop, outerRight, yTop + 1);
      DrawRect(outerLeft, yBottom, outerRight, yBottom + 1);
    }
  }

  if (isFilled) {
    if (top + cornerRadius < bottom - cornerRadius) {
      DrawRect(left, top + cornerRadius, right, bottom - cornerRadius);
    }
  } else {
    const int borderTop =
        lineThickness > cornerRadius ? lineThickness : cornerRadius;
    const int middleTop = top + borderTop;
    const int middleBottom = bottom - borderTop;
    if (lineThickness > cornerRadius) {
      DrawRect(left, top + cornerRadius, right, middleTop);
      DrawRect(left, middleBottom, right, bottom - cornerRadius);
    }
    if (middleTop < middleBottom) {
      DrawRect(left, middleTop, left + lineThickness, middleBottom);
      DrawRect(right - lineThickness, middleTop, right, middleBottom);
    }
  }
}

//---------------------------------------------------------------------------

#endif

//---------------------------------------------------------------------------
