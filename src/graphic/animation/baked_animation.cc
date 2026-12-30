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

#include "graphic/animation/baked_animation.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <memory>

#include "base/multithreading.h"
#include "graphic/image_io.h"
#include "io/fileread.h"
#include "io/filesystem/layered_filesystem.h"
#include "logic/game_data_error.h"
#include "scripting/lua.h"
#include "wlapplication_options.h"

namespace {

constexpr int kPaletteSize = 256;

}  // namespace

/*
==============================================================================

BakedAtlas IMPLEMENTATION

==============================================================================
*/

namespace {
// The parts of the quads that are not covered by a later one.
std::vector<BlitQuad> without_overlaps(const std::vector<BlitQuad>& quads) {
	std::vector<BlitQuad> result;
	for (const BlitQuad& top : quads) {
		std::vector<BlitQuad> visible;
		for (const BlitQuad& quad : result) {
			const Recti& r = quad.rect;
			const int left = std::max(r.x, top.rect.x);
			const int right = std::min(r.x + r.w, top.rect.x + top.rect.w);
			const int upper = std::max(r.y, top.rect.y);
			const int lower = std::min(r.y + r.h, top.rect.y + top.rect.h);
			if (left >= right || upper >= lower) {
				visible.push_back(quad);
				continue;
			}
			const auto keep = [&visible, &quad, &r](int x0, int y0, int x1, int y1) {
				if (x0 < x1 && y0 < y1) {
					visible.push_back(
					   BlitQuad{Recti(x0, y0, x1 - x0, y1 - y0),
					            Vector2i(quad.source.x + x0 - r.x, quad.source.y + y0 - r.y)});
				}
			};
			keep(r.x, r.y, r.x + r.w, upper);
			keep(r.x, upper, left, lower);
			keep(right, upper, r.x + r.w, lower);
			keep(r.x, lower, r.x + r.w, r.y + r.h);
		}
		visible.push_back(top);
		result = std::move(visible);
	}
	return result;
}
}  // namespace

BakedAtlas::BakedAtlas(const std::string& path)
   : path_(path), use_palette_(get_config_bool("baked_palettes", true)) {
}

// static
std::shared_ptr<BakedAtlas> BakedAtlas::get(const std::string& path) {
	static std::map<std::string, std::weak_ptr<BakedAtlas>> atlases;
	std::weak_ptr<BakedAtlas>& entry = atlases[path];
	std::shared_ptr<BakedAtlas> result = entry.lock();
	if (result == nullptr) {
		result = std::make_shared<BakedAtlas>(path);
		entry = result;
	}
	return result;
}

void BakedAtlas::ensure_loaded() {
	if (loaded_) {
		return;
	}
	Contents contents = read_contents();
	NoteThreadSafeFunction::instantiate(
	   [this, &contents]() {
		   // Another thread may have been faster.
		   if (!loaded_) {
			   contents_ = std::move(contents);
			   load_textures();
			   loaded_ = true;
		   }
	   },
	   true);
}

BakedAtlas::Contents BakedAtlas::read_contents() const {
	const std::string filename = path_ + ".lua";
	FileRead fr;
	fr.open(*g_fs, filename);

	// This file is only data, so a Lua state without our API is enough.
	std::unique_ptr<lua_State, void (*)(lua_State*)> lua(luaL_newstate(), &lua_close);
	if (luaL_loadbuffer(lua.get(), fr.data(0), fr.get_size(), filename.c_str()) != 0 ||
	    lua_pcall(lua.get(), 0, 1, 0) != 0) {
		throw Widelands::GameDataError(
		   "Error in baked atlas %s: %s", filename.c_str(), lua_tostring(lua.get(), -1));
	}
	if (!lua_istable(lua.get(), -1)) {
		throw Widelands::GameDataError("Baked atlas %s did not return a table", filename.c_str());
	}

	Contents result;
	const LuaTable table(lua.get());
	result.strengths.assign(kPaletteSize, 0);
	if (table.has_key("playercolor")) {
		const std::vector<int> strengths = table.get_table("playercolor")->array_entries<int>();
		if (strengths.size() > result.strengths.size()) {
			throw Widelands::GameDataError(
			   "Baked atlas %s has too many player color entries", filename.c_str());
		}
		std::copy(strengths.begin(), strengths.end(), result.strengths.begin());
		result.has_playercolor = true;
	}

	const std::unique_ptr<LuaTable> animations = table.get_table("animations");
	for (const std::string& name : animations->keys<std::string>()) {
		const std::unique_ptr<LuaTable> animation = animations->get_table(name);
		Layout layout;
		layout.width = animation->get_int("width");
		layout.height = animation->get_int("height");
		for (const std::unique_ptr<LuaTable>& frame :
		     animation->get_table("frames")->array_entries<std::unique_ptr<LuaTable>>()) {
			const std::vector<int> numbers = frame->array_entries<int>();
			if (numbers.size() % 6 != 0) {
				throw Widelands::GameDataError("Baked atlas %s has an incomplete rectangle in '%s'",
				                               filename.c_str(), name.c_str());
			}
			std::vector<BlitQuad> quads;
			quads.reserve(numbers.size() / 6);
			for (size_t i = 0; i < numbers.size(); i += 6) {
				quads.push_back(
				   BlitQuad{Recti(numbers[i + 4], numbers[i + 5], numbers[i + 2], numbers[i + 3]),
				            Vector2i(numbers[i], numbers[i + 1])});
			}
			layout.frames.push_back(std::move(quads));
		}
		result.layouts[name] = std::move(layout);
	}
	return result;
}

void BakedAtlas::load_textures() {
	PalettedImage image = load_paletted_image(path_ + ".png");

	std::unique_ptr<Texture> texture;
	if (use_palette_) {
		// The second row contains the player color strengths.
		image.palette.resize(static_cast<size_t>(2) * 4 * kPaletteSize);
		for (size_t i = 0; i < kPaletteSize; ++i) {
			image.palette[4 * (kPaletteSize + i)] = contents_.strengths[i];
		}
		palette_or_mask_.reset(
		   new Texture(kPaletteSize, 2, Texture::Format::kPalette, std::move(image.palette)));
		texture.reset(
		   new Texture(image.width, image.height, Texture::Format::kIndex, std::move(image.indices)));
	} else {
		std::vector<uint8_t> pixels(4 * image.indices.size());
		for (size_t i = 0; i < image.indices.size(); ++i) {
			std::copy_n(&image.palette[static_cast<size_t>(4) * image.indices[i]], 4, &pixels[4 * i]);
		}
		texture.reset(
		   new Texture(image.width, image.height, Texture::Format::kColor, std::move(pixels)));
		if (contents_.has_playercolor) {
			for (uint8_t& index : image.indices) {
				index = contents_.strengths[index];
			}
			palette_or_mask_.reset(new Texture(
			   image.width, image.height, Texture::Format::kLuminance, std::move(image.indices)));
		}
	}
	texture_ = std::move(texture);
}

const BakedAtlas::Layout& BakedAtlas::layout(const std::string& animation) const {
	const auto it = contents_.layouts.find(animation);
	if (it == contents_.layouts.end()) {
		throw Widelands::GameDataError(
		   "Baked atlas %s contains no animation '%s'", path_.c_str(), animation.c_str());
	}
	return it->second;
}

void BakedAtlas::blit(const std::vector<BlitQuad>& frame,
                      const Rectf& source_rect,
                      const Rectf& destination_rect,
                      const RGBColor* clr,
                      Surface* target,
                      const float opacity,
                      const BlendMode blend_mode) const {
	assert(texture_ != nullptr);
	const bool blended = contents_.has_playercolor && clr != nullptr;
	// Like the other animations: no opacity in combination with player color.
	const RGBAColor blend = blended ? RGBAColor(*clr) : RGBAColor(0, 0, 0, 255 * opacity);
	const BlitMode blit_mode = use_palette_ ?
	                              (blended ? BlitMode::kPalettedBlended : BlitMode::kPaletted) :
	                              (blended ? BlitMode::kBlendedWithMask : BlitMode::kDirect);
	const auto draw = [&](const std::vector<BlitQuad>& quads) {
		target->blit_quads(destination_rect, source_rect, quads, *texture_,
		                   use_palette_ || blended ? palette_or_mask_.get() : nullptr, blend,
		                   blit_mode, blend_mode);
	};
	if (blended || opacity >= 1.f) {
		draw(frame);
	} else {
		// What a quad covers would shine through.
		draw(without_overlaps(frame));
	}
}

std::unique_ptr<const Texture> BakedAtlas::frame_texture(const Layout& layout,
                                                         const size_t frame,
                                                         const bool playercolor_mask) const {
	const PalettedImage image = load_paletted_image(path_ + ".png");
	std::vector<uint8_t> pixels(static_cast<size_t>(4) * layout.width * layout.height, 0);
	for (const BlitQuad& quad : layout.frames.at(frame)) {
		for (int y = std::max(0, -quad.rect.y);
		     y < std::min(quad.rect.h, layout.height - quad.rect.y); ++y) {
			for (int x = std::max(0, -quad.rect.x);
			     x < std::min(quad.rect.w, layout.width - quad.rect.x); ++x) {
				const uint8_t index = image.indices.at(
				   static_cast<size_t>(quad.source.y + y) * image.width + quad.source.x + x);
				uint8_t* pixel = &pixels.at(
				   4 * (static_cast<size_t>(quad.rect.y + y) * layout.width + quad.rect.x + x));
				if (playercolor_mask) {
					std::fill_n(pixel, 3, 255);
					pixel[3] = contents_.strengths[index];
				} else {
					std::copy_n(&image.palette[static_cast<size_t>(4) * index], 4, pixel);
				}
			}
		}
	}
	return std::unique_ptr<const Texture>(
	   new Texture(layout.width, layout.height, Texture::Format::kColor, std::move(pixels)));
}

/*
==============================================================================

BakedAnimation::BakedMipMapEntry IMPLEMENTATION

==============================================================================
*/

BakedAnimation::BakedMipMapEntry::BakedMipMapEntry(const std::string& path,
                                                   const std::string& animation_name,
                                                   const size_t frames)
   : atlas(BakedAtlas::get(path)), name(animation_name), nr_frames(frames) {
}

void BakedAnimation::BakedMipMapEntry::ensure_graphics_are_loaded() const {
	if (layout == nullptr) {
		const_cast<BakedMipMapEntry*>(this)->load_graphics();
	}
}

void BakedAnimation::BakedMipMapEntry::load_graphics() {
	atlas->ensure_loaded();
	const BakedAtlas::Layout& loaded = atlas->layout(name);
	if (loaded.frames.size() != nr_frames) {
		throw Widelands::GameDataError("Animation '%s' has %" PRIuS
		                               " frames, but its baked atlas has %" PRIuS,
		                               name.c_str(), nr_frames, loaded.frames.size());
	}
	has_playercolor_masks = atlas->has_playercolor();
	layout = &loaded;
}

void BakedAnimation::BakedMipMapEntry::blit(uint32_t idx,
                                            const Rectf& source_rect,
                                            const Rectf& destination_rect,
                                            const RGBColor* clr,
                                            Surface* target,
                                            const float opacity) const {
	assert(layout != nullptr);
	assert(target);
	atlas->blit(layout->frames.at(idx), source_rect, destination_rect, clr, target, opacity,
	            BlendMode::UseAlpha);
}

std::vector<std::unique_ptr<const Texture>>
BakedAnimation::BakedMipMapEntry::frame_textures(const bool return_playercolor_masks) const {
	ensure_graphics_are_loaded();
	std::vector<std::unique_ptr<const Texture>> result;
	if (!return_playercolor_masks || has_playercolor_masks) {
		for (size_t i = 0; i < nr_frames; ++i) {
			result.push_back(atlas->frame_texture(*layout, i, return_playercolor_masks));
		}
	}
	return result;
}

int BakedAnimation::BakedMipMapEntry::width() const {
	return layout->width;
}
int BakedAnimation::BakedMipMapEntry::height() const {
	return layout->height;
}

/*
==============================================================================

BakedAnimation IMPLEMENTATION

==============================================================================
*/

BakedAnimation::BakedAnimation(const LuaTable& table,
                               const std::string& basename,
                               const std::string& animation_directory)
   : Animation(table), name_(basename) {
	try {
		nr_frames_ = get_positive_int(table, "frames");
		if (representative_frame() < 0 || representative_frame() >= nr_frames_) {
			throw Widelands::GameDataError(
			   "Animation has %d as its representative frame, but the frame indices "
			   "available are 0 - %d",
			   representative_frame(), nr_frames_ - 1);
		}
		add_available_scales(
		   table.has_key("atlas") ? table.get_string("atlas") : basename,
		   animation_directory.empty() ? table.get_string("directory") : animation_directory);
	} catch (const LuaError& e) {
		throw Widelands::GameDataError("Error in animation table: %s", e.what());
	}
}

const Image* BakedAnimation::representative_image(const RGBColor* clr) const {
	const BakedMipMapEntry& mipmap = dynamic_cast<const BakedMipMapEntry&>(mipmap_entry(1.0f));
	const Rectf rect(Vector2f::zero(), mipmap.width(), mipmap.height());
	Texture* result = new Texture(mipmap.width(), mipmap.height());
	result->fill_rect(rect, RGBAColor(0, 0, 0, 0));
	mipmap.atlas->blit(mipmap.layout->frames.at(representative_frame()), rect, rect, clr, result,
	                   1.f, BlendMode::Copy);
	return result;
}

void BakedAnimation::add_scale_if_files_present(const std::string& basename,
                                                const std::string& directory,
                                                float scale_as_float,
                                                const std::string& scale_as_string) {
	const std::string path = directory + FileSystem::file_separator() + basename + scale_as_string;
	if (g_fs->file_exists(path + ".lua")) {
		mipmaps_.insert(std::make_pair(
		   scale_as_float,
		   std::unique_ptr<MipMapEntry>(new BakedMipMapEntry(path, name_, nr_frames_))));
	}
}
