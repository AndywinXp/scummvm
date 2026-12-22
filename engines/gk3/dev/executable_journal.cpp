/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/stream.h"

#include "gk3/gk3.h"
#include "gk3/dev/executable_journal.h"

namespace Gk3 {

ExecutableJournal::ExecutableJournal() {
	memset(name, 0, sizeof(name));
	executableBuild = 0;
	executableMode = 0;
	memset(timestamp, 0, sizeof(timestamp));
	warningsEncountered = 0;
	finalSuccess = false;
}

void ExecutableJournal::write(Common::WriteStream *stream) const {
	stream->writeString("-- Executable Journal --\n\n[Last Save Game Journal]\n\n");
	dump(stream);
	stream->writeString("\n[Last Load Game Journal]\n\n");

	// The journals live in an array of two: last save, last load
	(this + 1)->dump(stream);
	stream->writeByte('\n');
	stream->flush();
}

void ExecutableJournal::dump(Common::WriteStream *stream) const {
	if (!name[0]) {
		stream->writeString("<No recorded journal data>\n");
		return;
	}

	stream->writeString(Common::String::format("Name:                 %s\n", name));
	stream->writeString(Common::String::format("Executable Build:     %u\n", (uint32)executableBuild));
	stream->writeString(Common::String::format("Executable Mode:      %s\n", Gk3Engine::executableModeToString(executableMode)));
	stream->writeString("Timestamp:            " + formatTimestamp(timestamp) + "\n");
	stream->writeString(Common::String::format("Warnings Encountered: %d\n", warningsEncountered));
	stream->writeString(Common::String::format("Final Success:        %d\n", finalSuccess ? 1 : 0));
	stream->flush();
}

Common::String ExecutableJournal::formatTimestamp(const uint16 *timestamp) {
	return Common::String::format("%02d/%02d/%04d %02d:%02d:%02d", timestamp[1], timestamp[3], timestamp[0], timestamp[4], timestamp[5], timestamp[6]);
}

} // End of namespace Gk3
