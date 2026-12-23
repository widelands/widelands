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

// Draws an animation at several zoom levels into PNG files and measures how long drawing takes.
// For comparing animation formats without starting a game.

#include <chrono>
#include <cmath>
#include <ctime>
#include <memory>

#include "base/log.h"
#include "graphic/animation/animation.h"
#include "graphic/animation/animation_manager.h"
#include "graphic/gl/system_headers.h"
#include "graphic/graphic.h"
#include "graphic/image_io.h"
#include "graphic/rendertarget.h"
#include "graphic/texture.h"
#include "io/filesystem/filesystem.h"
#include "logic/editor_game_base.h"
#include "logic/map_objects/descriptions.h"
#include "logic/map_objects/map_object.h"
#include "logic/map_objects/tribes/building.h"
#include "logic/map_objects/tribes/ship/ship.h"
#include "website/website_common.h"
#include "wlapplication_options.h"

namespace {

// With exact scales, scales between them, and the smallest zoom of the game.
constexpr float kZooms[] = {0.25f, 0.5f, 0.77f, 1.f, 1.3f, 2.f, 2.7f, 3.99f, 4.f};
constexpr int kFrames = 6;
constexpr int kBlits = 2000;

const Widelands::MapObjectDescr* find_object(const Widelands::Descriptions& descriptions,
                                             const std::string& name) {
	if (descriptions.building_exists(descriptions.building_index(name))) {
		return descriptions.get_building_descr(descriptions.building_index(name));
	}
	if (descriptions.ship_exists(descriptions.ship_index(name))) {
		return descriptions.get_ship_descr(descriptions.ship_index(name));
	}
	throw wexception("Unknown building or ship '%s'", name.c_str());
}

void render(const Animation& animation,
            const uint32_t id,
            const std::string& name,
            FileSystem* out) {
	const RGBColor blue(2, 2, 198);
	const RGBAColor grass(92, 120, 48, 255);
	for (const float zoom : kZooms) {
		const int width = std::ceil(animation.width() * zoom) + 4;
		const int height = std::ceil(animation.height() * zoom) + 4;
		// The rows: neutral, player color, transparent, and the lower part of a building site.
		Texture texture(width * kFrames, height * 4);
		texture.fill_rect(Rectf(0, 0, texture.width(), texture.height()), grass);
		RenderTarget target(&texture);
		const auto draw = [&](const int column, const int row, const RGBColor* color,
		                      const float opacity, const int percent) {
			// Between the pixels, like an object on a map that scrolls smoothly.
			const Vector2f position(column * width + 1.37f + animation.hotspot().x * zoom,
			                        row * height + 1.61f + animation.hotspot().y * zoom);
			const uint32_t frame = column * animation.nr_frames() / kFrames;
			target.blit_animation(position, Widelands::Coords::null(), zoom, id,
			                      Time(frame * animation.frametime()), color, opacity, percent);
		};
		for (int column = 0; column < kFrames; ++column) {
			draw(column, 0, nullptr, 1.f, 100);
			draw(column, 1, &blue, 1.f, 100);
			draw(column, 2, nullptr, .4f, 100);
			draw(column, 3, &blue, 1.f, 43);
		}
		std::unique_ptr<::StreamWrite> sw(
		   out->open_stream_write(format("%s_%.2f.png", name, static_cast<double>(zoom))));
		save_to_png(&texture, sw.get(), ColorType::RGBA);

		glFinish();
		const auto start = std::chrono::steady_clock::now();
		const std::clock_t cpu_start = std::clock();
		for (int i = 0; i < kBlits; ++i) {
			draw(i % kFrames, i % 2, (i % 2) == 0 ? nullptr : &blue, 1.f, 100);
		}
		const double cpu = 1e6 * (std::clock() - cpu_start) / CLOCKS_PER_SEC / kBlits;
		glFinish();
		const double total =
		   std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start)
		      .count() /
		   kBlits;
		log_info("TIME %s zoom %.2f: %.2f us per blit, of that %.2f us CPU\n", name.c_str(),
		         static_cast<double>(zoom), total, cpu);
	}
}

}  // namespace

int main(int argc, char** argv) {
	if (argc < 4) {
		log_err("Usage: %s <existing-output-path> <map object> <animation> [no_palettes]\n", argv[0]);
		return 1;
	}
	try {
		initialize();
		if (argc > 4) {
			set_config_bool("baked_palettes", false);
		}
		std::unique_ptr<FileSystem> out(&FileSystem::create(argv[1]));
		Widelands::EditorGameBase egbase(nullptr);
		egbase.mutable_descriptions()->load_tribe("barbarians");
		const std::string object_name = argv[2];
		Notifications::publish(Widelands::NoteMapObjectDescription(
		   object_name, Widelands::NoteMapObjectDescription::LoadType::kObject));
		const uint32_t id =
		   find_object(egbase.descriptions(), object_name)->get_animation(argv[3], nullptr);
		render(g_animation_manager->get_animation(id), id, object_name + "_" + argv[3], out.get());
		egbase.cleanup_objects();
	} catch (const std::exception& e) {
		log_err("Exception: %s\n", e.what());
		cleanup();
		return 1;
	}
	cleanup();
	return 0;
}
