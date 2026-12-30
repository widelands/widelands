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

#ifndef WL_GRAPHIC_ANIMATION_BAKED_ANIMATION_H
#define WL_GRAPHIC_ANIMATION_BAKED_ANIMATION_H

#include <atomic>
#include <map>
#include <memory>
#include <vector>

#include "graphic/animation/animation.h"
#include "graphic/blit_quad.h"
#include "graphic/color.h"
#include "graphic/image.h"
#include "graphic/surface.h"
#include "graphic/texture.h"
#include "scripting/lua_table.h"

/**
 * One image with the pieces of all frames of one or more animations in one scale. Written by
 * graphics/tools/bake/bake_animations.py of the repository widelands-media. Animations that use the
 * same atlas share it.
 */
class BakedAtlas {
public:
	/// The size and the rectangles of each frame of one animation.
	struct Layout {
		int width{0};
		int height{0};
		std::vector<std::vector<BlitQuad>> frames;
	};

	/// 'path' is the common path of the .png and .lua file without the extension.
	explicit BakedAtlas(const std::string& path);

	/// Returns the atlas for this path. It lives as long as an animation uses it.
	static std::shared_ptr<BakedAtlas> get(const std::string& path);

	/// The logic thread and the drawing thread may both need the same atlas first.
	void ensure_loaded();

	/// Throws if the atlas does not contain this animation.
	[[nodiscard]] const Layout& layout(const std::string& animation) const;

	/// Whether some of the pixels show the player color.
	[[nodiscard]] bool has_playercolor() const {
		return contents_.has_playercolor;
	}

	/// Draws the part 'source_rect' of a frame.
	void blit(const std::vector<BlitQuad>& frame,
	          const Rectf& source_rect,
	          const Rectf& destination_rect,
	          const RGBColor* clr,
	          Surface* target,
	          float opacity,
	          BlendMode blend_mode) const;

	/// The pixels of a frame, or how strong they show the player color.
	[[nodiscard]] std::unique_ptr<const Texture>
	frame_texture(const Layout& layout, size_t frame, bool playercolor_mask) const;

private:
	/// What the .lua file says.
	struct Contents {
		std::map<std::string, Layout> layouts;
		/// How strong each palette entry shows the player color.
		std::vector<uint8_t> strengths;
		bool has_playercolor{false};
	};

	[[nodiscard]] Contents read_contents() const;
	void load_textures();

	const std::string path_;
	/// Set last, everything below does not change afterwards.
	std::atomic<bool> loaded_{false};
	Contents contents_;
	/// Whether the texture contains indices into the palette or colors.
	const bool use_palette_;

	std::unique_ptr<Texture> texture_;
	/// The palette or the player color mask. The latter is nullptr if there is no player color.
	std::unique_ptr<Texture> palette_or_mask_;
};

/**
 * Implements the Animation interface for an animation that was cut into pieces, so that nothing is
 * stored twice.
 */
class BakedAnimation : public Animation {
public:
	~BakedAnimation() override = default;
	explicit BakedAnimation(const LuaTable& table,
	                        const std::string& basename,
	                        const std::string& animation_directory);

	const Image* representative_image(const RGBColor* clr) const override;

private:
	void add_scale_if_files_present(const std::string& basename,
	                                const std::string& directory,
	                                float scale_as_float,
	                                const std::string& scale_as_string) override;

	struct BakedMipMapEntry : Animation::MipMapEntry {
		explicit BakedMipMapEntry(const std::string& path,
		                          const std::string& animation_name,
		                          size_t frames);

		void ensure_graphics_are_loaded() const override;
		void load_graphics() override;

		void blit(uint32_t idx,
		          const Rectf& source_rect,
		          const Rectf& destination_rect,
		          const RGBColor* clr,
		          Surface* target,
		          float opacity) const override;

		[[nodiscard]] int width() const override;
		[[nodiscard]] int height() const override;

		[[nodiscard]] std::vector<std::unique_ptr<const Texture>>
		frame_textures(bool return_playercolor_masks) const override;

		const std::shared_ptr<BakedAtlas> atlas;
		const std::string name;
		const size_t nr_frames;
		/// Set when the graphics are loaded
		const BakedAtlas::Layout* layout{nullptr};
	};

	/// The name of the animation in the atlas
	const std::string name_;
};

#endif  // end of include guard: WL_GRAPHIC_ANIMATION_BAKED_ANIMATION_H
