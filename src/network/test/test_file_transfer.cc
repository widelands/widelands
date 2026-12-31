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

#include <algorithm>
#include <cstring>
#include <string>

#include "base/test.h"
#include "io/filesystem/disk_filesystem.h"
#include "io/streamread.h"
#include "network/network.h"

namespace {

/// The payload of a NETCMD_FILE_PART packet
struct PartPacket : public StreamRead {
	PartPacket(uint32_t part, uint32_t announced_size, const std::string& content) {
		SendPacket packet;
		packet.unsigned_32(part);
		packet.unsigned_32(announced_size);
		packet.data(content.data(), content.size());
		// The first two bytes contain the length of the packet
		buffer_.assign(packet.get_data() + 2, packet.get_data() + packet.get_size());
	}

	size_t data(void* const read_data, size_t const bufsize) override {
		const size_t size = std::min(bufsize, buffer_.size() - index_);
		memcpy(read_data, buffer_.data() + index_, size);
		index_ += size;
		return size;
	}

	[[nodiscard]] bool end_of_file() const override {
		return index_ >= buffer_.size();
	}

private:
	std::string buffer_;
	size_t index_{0U};
};

bool receive(NetTransferFile& file, uint32_t part, const std::string& content) {
	PartPacket packet(part, content.size(), content);
	return file.receive_part(packet);
}

bool is_valid(const std::string& path) {
	return NetTransferFile::is_valid_filename(RealFSImpl(".").fix_cross_file(path));
}

const std::string kFullPart(NETFILEPARTSIZE, 'x');

}  // namespace

TESTSUITE_START(FileTransfer)

TESTCASE(complete_transfer) {
	NetTransferFile file;
	file.bytes = 2 * NETFILEPARTSIZE + 3;
	check_equal(receive(file, 0, kFullPart), false);
	check_equal(receive(file, 1, kFullPart), false);
	check_equal(receive(file, 2, "abc"), true);
	check_equal(file.parts.size(), 3U);
	check_equal(std::string(file.parts[2].part, 3), "abc");
	// Nothing is missing any more
	check_equal(receive(file, 3, "abc"), false);
	check_equal(file.parts.size(), 3U);
}

TESTCASE(last_part_is_full) {
	NetTransferFile file;
	file.bytes = 2 * NETFILEPARTSIZE;
	check_equal(receive(file, 0, kFullPart), false);
	check_equal(receive(file, 1, kFullPart), true);
}

TESTCASE(oversized_part) {
	NetTransferFile file;
	file.bytes = 10 * NETFILEPARTSIZE;
	for (const uint32_t size : {NETFILEPARTSIZE + 1U, 60000U}) {
		PartPacket packet(0, size, std::string(size, 'x'));
		check_error(DisconnectException, "INVALID_FILE_TRANSFER",
		            [&]() { static_cast<void>(file.receive_part(packet)); });
	}
	PartPacket packet(0, 0xffffffffU, "x");
	check_error(DisconnectException, "INVALID_FILE_TRANSFER",
	            [&]() { static_cast<void>(file.receive_part(packet)); });
	check_equal(file.parts.empty(), true);
}

TESTCASE(truncated_part) {
	NetTransferFile file;
	file.bytes = NETFILEPARTSIZE;
	PartPacket packet(0, NETFILEPARTSIZE, "x");
	check_error(StreamRead::DataError, "Stream ended unexpectedly",
	            [&]() { static_cast<void>(file.receive_part(packet)); });
	check_equal(file.parts.empty(), true);
}

TESTCASE(missing_and_repeated_parts) {
	NetTransferFile file;
	file.bytes = 3 * NETFILEPARTSIZE;
	// The last part alone does not complete the file
	check_equal(receive(file, 2, kFullPart), false);
	check_equal(file.parts.size(), 0U);
	check_equal(receive(file, 0, kFullPart), false);
	check_equal(receive(file, 2, kFullPart), false);
	check_equal(receive(file, 0xffffffffU, kFullPart), false);
	check_equal(file.parts.size(), 1U);
	check_equal(receive(file, 1, kFullPart), false);
	check_equal(receive(file, 1, kFullPart), false);
	check_equal(file.parts.size(), 2U);
	check_equal(receive(file, 2, kFullPart), true);
}

TESTCASE(parts_of_previous_file) {
	NetTransferFile file;
	file.bytes = NETFILEPARTSIZE + 3;
	// The map was changed before the first part of a larger file was sent
	check_equal(receive(file, 0, kFullPart), false);
	check_equal(receive(file, 1, kFullPart), false);
	check_equal(receive(file, 2, "old"), false);
	check_equal(receive(file, 0, std::string(NETFILEPARTSIZE, 'y')), false);
	check_equal(receive(file, 1, "new"), true);
	check_equal(file.parts.size(), 2U);
	check_equal(file.parts[0].part[0] == 'y', true);
	check_equal(std::string(file.parts[1].part, 3), "new");
}

TESTCASE(announced_size) {
	NetTransferFile file;
	// No part belongs to an empty file
	check_equal(receive(file, 0, ""), false);
	check_equal(receive(file, 0, "x"), false);
	check_equal(file.parts.empty(), true);
	// The largest size that can be announced
	file.bytes = 0xffffffffU;
	check_equal(receive(file, 0, kFullPart), false);
	check_equal(receive(file, file.bytes / NETFILEPARTSIZE, kFullPart), false);
	check_equal(file.parts.size(), 1U);
}

TESTCASE(valid_filenames) {
	check_equal(is_valid("maps/Crater.wmf"), true);
	check_equal(is_valid("maps\\My_Maps\\Crater.wmf"), true);
	check_equal(is_valid("maps/My_Maps/Größe (2)..final.wmf"), true);
	check_equal(is_valid("maps/OLD.SWD"), true);
	check_equal(is_valid("maps/old.wld"), true);
	check_equal(is_valid("addons/maps.wad/Crater.wmf"), true);
	check_equal(is_valid("save/wl_autosave_00.wgf"), true);
	check_equal(is_valid("temp/2026-12-26T12.00.00.wmf"), true);
}

TESTCASE(invalid_filenames) {
	check_equal(is_valid(""), false);
	check_equal(is_valid("/"), false);
	check_equal(is_valid("maps"), false);
	check_equal(is_valid("Crater.wmf"), false);
	check_equal(is_valid("config"), false);
	check_equal(is_valid("save/campaigns.conf"), false);
	check_equal(is_valid("addons/evil.wad/shortcuts.lua"), false);
	check_equal(is_valid("scripting/Crater.wmf"), false);
	check_equal(is_valid("/maps/Crater.wmf"), false);
	check_equal(is_valid("C:\\maps\\Crater.wmf"), false);
	check_equal(is_valid("~/maps/Crater.wmf"), false);
	check_equal(is_valid("../maps/Crater.wmf"), false);
	check_equal(is_valid("maps/../config"), false);
}

TESTSUITE_END()
