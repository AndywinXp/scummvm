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

#ifndef GK3_SHEEP_S_OBJECT_HEADER_H
#define GK3_SHEEP_S_OBJECT_HEADER_H

#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

namespace Gk3 {

class SLoadContext;

class SObjectHeader {
public:
	struct CompileTime {
		uint16 year;
		uint16 month;
		uint16 dayOfWeek;
		uint16 day;
		uint16 hour;
		uint16 minute;
		uint16 second;
		uint16 milliseconds;
	};

	SObjectHeader();
	SObjectHeader(const byte *data, int32 size);

	bool checkVersion(SLoadContext *context) const;
	void write(Common::WriteStream *stream) const;
	int32 getSize() const;
	void dump(Common::String *out) const;
	const Common::String &getText() const { return _text; }

	static uint32 getSupportedVersion();

private:
	static const uint16 kSupportedVersionMajor = 0;
	static const uint16 kSupportedVersionMinor = 5;

	uint32 _version;
	uint32 _checksum;
	CompileTime _compiled;
	Common::String _text;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_OBJECT_HEADER_H
