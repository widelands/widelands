/*
 * Copyright (C) 2010-2026 by the Widelands Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <https://www.gnu.org/licenses/>.
 *
 */

#ifndef WL_GRAPHIC_SURFACE_H
#define WL_GRAPHIC_SURFACE_H

#include "base/macros.h"
#include "base/rect.h"
#include "graphic/blend_mode.h"
#include "graphic/blit_mode.h"
#include "graphic/blit_quad.h"
#include "graphic/color.h"
#include "graphic/gl/draw_line_program.h"
#include "graphic/image.h"

// Interface to a basic surfaces that can be used as destination for blitting
// and drawing. It also allows low level pixel access.
class Surface {
public:
	Surface() = default;
	virtual ~Surface() = default;

	/// Dimensions.
	[[nodiscard]] virtual int width() const = 0;
	[[nodiscard]] virtual int height() const = 0;

	/// This draws a part of 'texture'.
	void
	blit(const Rectf& dst, const Image&, const Rectf& src_rect, float opacity, BlendMode blend_mode);

	/// This draws a playercolor blended image.
	void blit_blended(const Rectf& dst,
	                  const Image& image,
	                  const Image& texture_mask,
	                  const Rectf& src_rect,
	                  const RGBColor& blend);

	/// Draws the part 'src_rect' of a picture that is composed of 'quads'. Later quads are drawn
	/// over earlier ones. They are drawn as one object and without seams, no matter how 'dst' scales
	/// the picture.
	/// 'image' contains the pixels. 'mask' is the player color mask or, for the paletted modes, the
	/// palette. It can be nullptr for BlitMode::kDirect.
	void blit_quads(const Rectf& dst,
	                const Rectf& src_rect,
	                const std::vector<BlitQuad>& quads,
	                const Image& image,
	                const Image* mask,
	                const RGBAColor& blend,
	                BlitMode blit_mode,
	                BlendMode blend_mode);

	/// This draws a grayed out version.
	void
	blit_monochrome(const Rectf& dst, const Image&, const Rectf& src_rect, const RGBAColor& blend);

	/// Draws a filled rect to the destination.
	void fill_rect(const Rectf& rc, const RGBAColor&, BlendMode blend_mode = BlendMode::Copy);

	// Draw a 'width' pixel wide line to the destination. 'points' are taken by
	// value on purpose.
	void draw_line_strip(const std::vector<Vector2f>& points, const RGBColor& color, float width);

	/// makes a rectangle on the destination brighter (or darker).
	void brighten_rect(const Rectf&, int factor);

private:
	/// The actual implementation of the methods below.
	virtual void
	do_blit(const Rectf& dst_rect, const BlitData& texture, float opacity, BlendMode blend_mode) = 0;

	virtual void do_blit_blended(const Rectf& dst_rect,
	                             const BlitData& texture,
	                             const BlitData& mask,
	                             const RGBColor& blend) = 0;

	virtual void do_blit_quads(std::vector<GlQuad> quads,
	                           const BlitData& texture,
	                           const BlitData& mask,
	                           const RGBAColor& blend,
	                           BlitMode blit_mode,
	                           BlendMode blend_mode) = 0;

	virtual void
	do_blit_monochrome(const Rectf& dst_rect, const BlitData& texture, const RGBAColor& blend) = 0;

	// Takes argument by value for micro optimization: the argument might then
	// be moved by the compiler instead of copied.
	virtual void do_draw_line_strip(std::vector<DrawLineProgram::PerVertexData> vertices) = 0;

	virtual void
	do_fill_rect(const Rectf& dst_rect, const RGBAColor& color, BlendMode blend_mode) = 0;

	DISALLOW_COPY_AND_ASSIGN(Surface);
};

/// Draws a rect (frame only) to the surface. The width of the surrounding line
/// is 1 pixel, i.e. the transparent inner box of the drawn rectangle starts at
/// (x+1, y+1) and has dimension (w - 2, h - 2).
void draw_rect(const Rectf& rc, const RGBColor&, Surface* surface);

#endif  // end of include guard: WL_GRAPHIC_SURFACE_H
