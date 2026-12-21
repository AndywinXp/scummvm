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

#ifndef GK3_PERSIST_G_PERSIST_HEADER_H
#define GK3_PERSIST_G_PERSIST_HEADER_H

#include "common/scummsys.h"

namespace Gk3 {

class GMemoryStream;
class Persist;

class GPersistHeader {
public:
	GPersistHeader(uint32 productId, uint32 productVersion, uint32 build, const char *copyright);
	virtual ~GPersistHeader();

	virtual bool persist(Persist *archive, int mode);

	bool readFromStream(uint32 productId, GMemoryStream *memoryStream);

	static int32 getSaveFileMinimumSize();
	static bool writeSaveHeader(Persist *archive, GPersistHeader *header);
	static bool rewriteSaveHeader(Persist *archive, GPersistHeader *header, uint32 fileSize, uint32 checksum);

	uint32 getExecutableBuild() const { return _executableBuild; }
	int getExecutableMode() const { return _executableMode; }
	int32 getScreenWidth() const { return _screenWidth; }
	int32 getScreenHeight() const { return _screenHeight; }
	const uint16 *getTimestamp() const { return _timestamp; }

protected:
	uint32 _productId;
	uint32 _saveId;
	uint32 _saveVersion;
	uint32 _headerSize;
	uint32 _productVersion;
	uint32 _executableBuild;
	int _executableMode;
	int32 _screenWidth;
	int32 _screenHeight;
	uint32 _sessionSerialId;
	uint32 _fileSize;
	uint32 _checksum;
	uint16 _timestamp[8];
	char _machineName[32];
	char _userName[32];
	char _copyrightText[100];
};

} // End of namespace Gk3

#endif // GK3_PERSIST_G_PERSIST_HEADER_H
