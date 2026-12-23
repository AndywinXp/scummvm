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

#ifndef GK3_RESOURCES_MEMORY_STREAM_H
#define GK3_RESOURCES_MEMORY_STREAM_H

#include "common/scummsys.h"

#include "gk3/resources/bit_stream.h"

namespace Gk3 {

class MemoryStream : public BitStream {
public:
	MemoryStream();
	~MemoryStream() override;

	void close() override;
	uint32 tell() override;
	int seek(uint32 position) override;
	uint32 read(void *buffer, uint32 size) override;
	uint32 write(const void *buffer, uint32 size) override;

	virtual int openFromStream(BitStream *stream, int32 size);
	virtual int openFromFile(int fileHandle, int32 size);
	virtual int openMemory(void *data, int32 size, int ownsData, int mode);

	int writeBits(uint32 value, uint32 count);

private:
	byte *_data;
	uint32 _size;
	uint32 _position;
	int _ownsData;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_MEMORY_STREAM_H
