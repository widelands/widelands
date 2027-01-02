/*
 * Copyright (C) 2020-2026 by the Widelands Development Team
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
#ifndef WL_UI_WUI_INFO_PANEL_H
#define WL_UI_WUI_INFO_PANEL_H

#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "logic/message_id.h"
#include "ui/basic/dropdown.h"
#include "ui/basic/textarea.h"
#include "ui/basic/toolbar_setup.h"

class InfoPanel;
class InteractiveBase;
class InteractivePlayer;
class MainToolbar;

namespace Widelands {
struct Message;
struct MessageQueue;
}  // namespace Widelands

class MessagePreview : public UI::Textarea {
public:
	MessagePreview(InfoPanel*, const Widelands::Message*, Widelands::MessageId);
	MessagePreview(InfoPanel*, const std::string& text, const std::string& tooltip);
	~MessagePreview() override = default;

	void think() override;
	void draw(RenderTarget&) override;
	bool handle_mousepress(uint8_t, int32_t, int32_t) override;

	bool is_system_message() const {
		return message_ == nullptr;
	}

private:
	InfoPanel& owner_;
	uint32_t creation_time_;

	bool message_still_exists() const;

	const Widelands::Message* message_{nullptr};
	Widelands::MessageId id_;
};

class InfoPanel : public UI::Panel {
public:
	explicit InfoPanel(InteractiveBase&);
	~InfoPanel() override = default;

	// Update the text area without relayouting
	void set_time_string(const std::string&);
	void set_speed_string(const std::string&);
	void set_fps_string(bool show, bool cheating, double fps, double average);
	void set_coords_string(const std::string&);

	/// Shows a system message on the next tick. May be called from any thread.
	void log_message(const std::string& message, const std::string& tooltip = std::string());

	void think() override;
	void layout() override;

	void set_toolbar(MainToolbar&);

	void fast_forward_message_queue();

	void draw(RenderTarget&) override;
	bool handle_mousepress(uint8_t, int32_t, int32_t) override;
	bool handle_mouserelease(uint8_t, int32_t, int32_t) override;
	bool handle_mousemove(uint8_t, int32_t, int32_t, int32_t, int32_t) override;

	bool check_handles_mouse(int32_t x, int32_t y) override;

private:
	friend class MessagePreview;

	InteractiveBase& ibase_;
	InteractivePlayer* iplayer_{nullptr};
	UI::Panel snap_target_panel_;

	bool on_top_{false};

	UI::ToolbarDisplayMode display_mode_{UI::ToolbarDisplayMode::kPinned};
	void update_mode();
	void rebuild_dropdown();

	Vector2i last_mouse_pos_{-1, -1};
	bool is_mouse_over_panel(int32_t x, int32_t y) const;
	bool is_mouse_over_panel() const {
		return is_mouse_over_panel(last_mouse_pos_.x, last_mouse_pos_.y);
	}
	void set_textareas_visibility(bool);

	void update_time_speed_string();

	MainToolbar* toolbar_{nullptr};

	UI::Dropdown<UI::ToolbarDisplayMode> toggle_mode_;
	UI::Textarea text_time_speed_, text_fps_, text_coords_;

	std::list<MessagePreview*> messages_;
	size_t index_of(const MessagePreview*) const;
	void pop_message(MessagePreview*);
	void push_message(MessagePreview*);
	void show_pending_system_message();

	struct SystemMessage {
		std::string text;
		std::string tooltip;
	};
	/// Only the thread that draws the user interface may create or delete panels, but the logic
	/// thread logs messages too. Only the latest one matters, as we never show more than one of
	/// them.
	std::optional<SystemMessage> pending_system_message_;
	std::mutex pending_system_message_mutex_;

	const Widelands::MessageQueue* message_queue_{nullptr};
	std::unique_ptr<Widelands::MessageId> last_message_id_{nullptr};

	bool draw_real_time_;
	std::string time_string_;
	std::string speed_string_;
};

#endif  // end of include guard: WL_UI_WUI_INFO_PANEL_H
