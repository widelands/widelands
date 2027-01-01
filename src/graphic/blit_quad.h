/*
 * Copyright (C) 2026 by the Widelands Development Team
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

#ifndef WL_GRAPHIC_BLIT_QUAD_H
#define WL_GRAPHIC_BLIT_QUAD_H

#include "base/rect.h"
#include "base/vector.h"

// A picture can be composed of several rectangles of one image.
struct BlitQuad {
	// The area of the picture that this covers, in pixels.
	Recti rect;
	// Where its top left corner is in the image, in pixels.
	Vector2i source;
};

// The same, ready for drawing.
struct GlQuad {
	// In OpenGL coordinates.
	Rectf destination_rect;
	// In the image, in pixels.
	Rectf source_rect;
};

#endif  // end of include guard: WL_GRAPHIC_BLIT_QUAD_H
