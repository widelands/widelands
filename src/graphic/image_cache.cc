/*
 * Copyright (C) 2006-2026 by the Widelands Development Team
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

#include "graphic/image_cache.h"

#include <cassert>
#include <memory>

#include "base/multithreading.h"
#include "graphic/image.h"
#include "graphic/image_io.h"
#include "graphic/style_manager.h"
#include "graphic/texture.h"
#include "io/filesystem/layered_filesystem.h"

ImageCache* g_image_cache;

bool ImageCache::has(const std::string& hash) const {
	std::lock_guard<std::mutex> lock(mutex_);
	return images_.count(hash) != 0u;
}

const Image* ImageCache::insert(const std::string& hash, std::unique_ptr<const Image> image) {
	assert(!has(hash));
	const Image* return_value = image.get();
	std::lock_guard<std::mutex> lock(mutex_);
	images_.insert(std::make_pair(hash, std::move(image)));
	return return_value;
}

void ImageCache::fill_with_texture_atlases(
   std::vector<std::unique_ptr<Texture>> texture_atlases,
   std::map<std::string, std::unique_ptr<Texture>> textures_in_atlas) {
	// TODO(Nordfriese): There may still be pointers to existing images and
	// textures, so we need to keep them around but no longer return any new
	// pointers to them. It would be better to fetch all existing pointers afresh.
	// This will require some non-trivial refactoring to all UI widgets that store
	// `Image` pointers or references – either pass ownership of the respective
	// textures to them, or let them store only the string key and call `get()`
	// every time they need to draw or query the texture.

	std::lock_guard<std::mutex> lock(mutex_);
	for (auto& t : texture_atlases_) {
		outdated_texture_atlases_.push_back(std::move(t));
	}
	texture_atlases_ = std::move(texture_atlases);

	for (auto& pair : images_) {
		outdated_images_.push_back(std::move(pair.second));
	}
	images_.clear();
	for (auto& pair : textures_in_atlas) {
		images_.insert(std::move(pair));
	}
	mipmap_cache_.clear();
}

uint8_t ImageCache::get_mipmap_bitset(const std::string& hash) {
	{
		std::lock_guard<std::mutex> lock(mutex_);
		const auto mipmap_it = mipmap_cache_.find(hash);
		if (mipmap_it != mipmap_cache_.end()) {
			return mipmap_it->second;
		}
	}

	size_t extpos = hash.rfind('.');
	assert(extpos != std::string::npos);
	std::string before_extpos = hash.substr(0, extpos);
	std::string after_extpos = hash.substr(extpos);

	uint8_t bitset = 0;
	for (uint8_t i = 0; i < kScalesCount; ++i) {
		std::string filename = before_extpos;
		filename += kScales[i].second;
		filename += after_extpos;
		if (g_fs->file_exists(filename)) {
			bitset |= 1 << i;
		}
	}

	std::lock_guard<std::mutex> lock(mutex_);
	return mipmap_cache_.emplace(hash, bitset).first->second;
}

const Image* ImageCache::find_or_load(const std::string& hash,
                                      const std::function<std::unique_ptr<const Image>()>& load) {
	{
		std::lock_guard<std::mutex> lock(mutex_);
		const auto it = images_.find(hash);
		if (it != images_.end()) {
			return it->second.get();
		}
	}

	const Image* result = nullptr;
	NoteThreadSafeFunction::instantiate(
	   [this, &hash, &load, &result]() {
		   std::unique_ptr<const Image> image = load();
		   std::lock_guard<std::mutex> lock(mutex_);
		   // Keeps the existing image if there is one by now, it may already be in use.
		   result = images_.emplace(hash, std::move(image)).first->second.get();
	   },
	   true);
	return result;
}

const Image* ImageCache::get_playercolor_mask(const std::string& hash) {
	return find_or_load(hash, [&hash]() { return load_playercolor_mask(hash); });
}

/** Lazy access to images_ via hash.
 *
 * In case hash is not not found it will we fetched via load_image().
 */
const Image* ImageCache::get(std::string hash, const bool theme_lookup, const uint8_t scale_index) {
	if (theme_lookup && scale_index == kNoScale) {
		hash = resolve_template_image_filename(hash);
	}

	if (scale_index == kNoScale) {
		return find_or_load(hash, [&hash]() { return load_image(hash); });
	}

	assert(scale_index < kScalesCount);
	const uint8_t mipmap_bitset = get_mipmap_bitset(hash);

	if (mipmap_bitset == 0 && scale_index == kDefaultScaleIndex) {
		// Image without mipmaps
		return get(hash, theme_lookup, kNoScale);
	}

	if ((mipmap_bitset & (1 << scale_index)) == 0) {
		// No mipmap at this scale
		return nullptr;
	}

	return get(hash.insert(hash.rfind('.'), kScales[scale_index].second), theme_lookup, kNoScale);
}
