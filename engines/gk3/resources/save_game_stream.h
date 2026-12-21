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

#ifndef GK3_RESOURCES_SAVE_GAME_STREAM_H
#define GK3_RESOURCES_SAVE_GAME_STREAM_H

#include "common/memstream.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

class SaveGameStream : public GOutputStream {
public:
	SaveGameStream();
	~SaveGameStream() override;

	int32 write(const void *buffer, int32 size, int32 count) override;
	int seek(int32 offset, int whence) override;
	int32 getPosition() override;

	bool commit(const Common::String &fileName);

private:
	Common::MemoryWriteStreamDynamic _buffer;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_SAVE_GAME_STREAM_H
