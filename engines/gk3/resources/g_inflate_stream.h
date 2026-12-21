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

#ifndef GK3_RESOURCES_G_INFLATE_STREAM_H
#define GK3_RESOURCES_G_INFLATE_STREAM_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stream.h"

#include "gk3/resources/g_stream.h"

namespace Gk3 {

class GInflateStream : public GStream {
public:
	explicit GInflateStream(GStream *source);
	~GInflateStream() override;

	int32 read(void *buffer, int32 size, int32 count) override;
	int32 readLine(char *buffer, int32 maxCount) override;
	int seek(int32 offset, int whence) override;
	int32 getSize() override;
	int32 getPosition() override;

	bool beginDecompression();
	bool endDecompression();

private:
	GStream *_source;
	bool _decompressing;
	Common::Array<byte> _compressed;
	Common::SeekableReadStream *_inflater;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_G_INFLATE_STREAM_H
