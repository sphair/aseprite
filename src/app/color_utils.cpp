// Aseprite
// Copyright (C) 2020-2023  Igara Studio S.A.
// Copyright (C) 2001-2017  David Capello
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include "app/color.h"
#include "app/color_utils.h"
#include "app/modules/palettes.h"
#include "app/pref/preferences.h"
#include "doc/color_scales.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/sprite.h"
#include "gfx/hsv.h"
#include "gfx/rgb.h"

#include <algorithm>

namespace app {

gfx::Color color_utils::blackandwhite(gfx::Color color)
{
  if ((gfx::getr(color) * 30 + gfx::getg(color) * 59 + gfx::getb(color) * 11) / 100 < 128)
    return gfx::rgba(0, 0, 0);
  else
    return gfx::rgba(255, 255, 255);
}

gfx::Color color_utils::blackandwhite_neg(gfx::Color color)
{
  if ((gfx::getr(color) * 30 + gfx::getg(color) * 59 + gfx::getb(color) * 11) / 100 < 128)
    return gfx::rgba(255, 255, 255);
  else
    return gfx::rgba(0, 0, 0);
}

app::Color color_utils::color_from_ui(const gfx::Color color)
{
  return app::Color::fromRgb(gfx::getr(color), gfx::getg(color), gfx::getb(color), gfx::geta(color));
}

gfx::Color color_utils::color_for_ui(const app::Color& color)
{
  gfx::Color c = gfx::ColorNone;

  switch (color.getType()) {
    case app::Color::MaskType: c = gfx::ColorNone; break;

    case app::Color::RgbType:
    case app::Color::HsvType:
    case app::Color::HslType:
      c = gfx::rgba(color.getRed(), color.getGreen(), color.getBlue(), color.getAlpha());
      break;

    case app::Color::GrayType:
      c = gfx::rgba(color.getGray(), color.getGray(), color.getGray(), color.getAlpha());
      break;

    case app::Color::IndexType: {
      int i = color.getIndex();
      ASSERT(i >= 0 && i < (int)get_current_palette()->size());

      uint32_t _c = get_current_palette()->getEntry(i);
      c = gfx::rgba(rgba_getr(_c), rgba_getg(_c), rgba_getb(_c), color.getAlpha());
      break;
    }
  }

  return c;
}

doc::color_t color_utils::color_for_image(const app::Color& color, PixelFormat format)
{
  if (color.getType() == app::Color::MaskType)
    return 0;

  doc::color_t c = -1;

  switch (format) {
    case IMAGE_RGB:
      c = doc::rgba(color.getRed(), color.getGreen(), color.getBlue(), color.getAlpha());
      break;
    case IMAGE_GRAYSCALE: c = doc::graya(color.getGray(), color.getAlpha()); break;
    case IMAGE_INDEXED:   c = color.getIndex(); break;
    case IMAGE_TILEMAP:   c = color.getTile(); break;
  }

  return c;
}

doc::color_t color_utils::color_for_image_without_alpha(const app::Color& color, PixelFormat format)
{
  if (color.getType() == app::Color::MaskType)
    return 0;

  doc::color_t c = -1;

  switch (format) {
    case IMAGE_RGB:       c = doc::rgba(color.getRed(), color.getGreen(), color.getBlue(), 255); break;
    case IMAGE_GRAYSCALE: c = doc::graya(color.getGray(), 255); break;
    case IMAGE_INDEXED:   c = color.getIndex(); break;
    case IMAGE_TILEMAP:   c = color.getTile(); break;
  }

  return c;
}

doc::color_t color_utils::color_for_layer(const app::Color& color, Layer* layer)
{
  return color_for_target(color, ColorTarget(layer));
}

doc::color_t color_utils::color_for_target_mask(const app::Color& color,
                                                const ColorTarget& colorTarget)
{
  int c = -1;

  if (color.getType() == app::Color::MaskType) {
    c = colorTarget.maskColor();
  }
  else {
    switch (colorTarget.pixelFormat()) {
      case IMAGE_RGB:
        c = doc::rgba(color.getRed(), color.getGreen(), color.getBlue(), color.getAlpha());
        break;
      case IMAGE_GRAYSCALE: c = doc::graya(color.getGray(), color.getAlpha()); break;
      case IMAGE_INDEXED:
        if (color.getType() == app::Color::IndexType) {
          c = color.getIndex();
        }
        else {
          int r = color.getRed();
          int g = color.getGreen();
          int b = color.getBlue();
          int a = color.getAlpha();
          int mask = (colorTarget.isTransparent() ? colorTarget.maskColor() : // Don't return the
                                                                              // mask color
                                                                              -1);

          c = get_current_palette()->findExactMatch(r, g, b, a, mask);
          if (c < 0)
            c = get_current_palette()->findBestfit(r, g, b, a, mask);
        }
        break;
      case IMAGE_TILEMAP: c = color.getTile(); break;
    }
  }

  return (doc::color_t)c;
}

// TODO remove this function using a special RGB background layer (24bpp or 32bpp ignoring alpha)
doc::color_t color_utils::color_for_target(const app::Color& color, const ColorTarget& colorTarget)
{
  doc::color_t c = color_utils::color_for_target_mask(color, colorTarget);

  if (colorTarget.isBackground()) {
    switch (colorTarget.pixelFormat()) {
      case IMAGE_RGB:       c |= doc::rgba_a_mask; break;
      case IMAGE_GRAYSCALE: c |= doc::graya_a_mask; break;
    }
  }

  return c;
}

bool color_utils::is_ocs_mode()
{
  return Preferences::instance().colorBar.amigaOcsColors();
}

// Snaps an 8-bit channel value to the nearest Amiga OCS 4-bit value
// expanded back to 8 bits (i.e. a multiple of 17: 0, 17, 34, ..., 255).
int color_utils::snap_8bit_to_ocs(int v)
{
  v = std::clamp(v, 0, 255);
  const int n = (v * 15 + 127) / 255; // Round 8-bit -> 4-bit
  return doc::scale_4bits_to_8bits(n); // Expand 4-bit -> 8-bit
}

app::Color color_utils::quantize_color_to_ocs(const app::Color& color)
{
  return app::Color::fromRgb(snap_8bit_to_ocs(color.getRed()),
                             snap_8bit_to_ocs(color.getGreen()),
                             snap_8bit_to_ocs(color.getBlue()),
                             color.getAlpha());
}

gfx::Color color_utils::snap_gfx_to_ocs(gfx::Color color)
{
  return gfx::rgba(snap_8bit_to_ocs(gfx::getr(color)),
                   snap_8bit_to_ocs(gfx::getg(color)),
                   snap_8bit_to_ocs(gfx::getb(color)),
                   gfx::geta(color));
}

} // namespace app
