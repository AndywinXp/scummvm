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

#ifndef GK3_RESOURCES_G_STREAM_H
#define GK3_RESOURCES_G_STREAM_H

#include "common/scummsys.h"

namespace Gk3 {

class GStream {
public:
	virtual ~GStream();

	virtual int read(void *buffer, int size, int count) = 0;
	virtual int readLine(char *buffer, int maxCount) = 0;
	virtual int seek(int offset, int whence) = 0;
	virtual int getSize() = 0;
	virtual int getPosition() = 0;
	virtual int rewind();
	virtual int getRemaining();
};

class GMemoryStream : public GStream {
public:
	GMemoryStream(const char *data, int size);
	~GMemoryStream() override;

	int read(void *buffer, int size, int count) override;
	int readLine(char *buffer, int maxCount) override;
	int seek(int offset, int whence) override;
	int getSize() override;
	int getPosition() override;
	int rewind() override;

private:
	const char *_data;
	int _size;
	int _position;
};

class GFileStream : public GStream {
public:
	explicit GFileStream(int fileHandle);

	int read(void *buffer, int size, int count) override;
	int readLine(char *buffer, int maxCount) override;
	int seek(int offset, int whence) override;
	int getSize() override;
	int getPosition() override;

private:
	int _fileHandle;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_G_STREAM_H
