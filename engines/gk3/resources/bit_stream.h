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

#ifndef GK3_RESOURCES_BIT_STREAM_H
#define GK3_RESOURCES_BIT_STREAM_H

#include "common/scummsys.h"

namespace Gk3 {

class BitStream {
public:
	BitStream() : _bitBuffer(0), _bitCount(0), _mode(0) {}
	virtual ~BitStream() {}

	virtual int setMode(int mode);
	virtual void close();
	virtual uint32 tell() = 0;
	virtual int seek(uint32 position) = 0;
	virtual uint32 read(void *buffer, uint32 size) = 0;
	virtual uint32 write(const void *buffer, uint32 size) = 0;

	void flushBits();

protected:
	uint32 _bitBuffer;
	int _bitCount;
	int _mode;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_BIT_STREAM_H
