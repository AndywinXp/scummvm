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

#ifndef GK3_PERSIST_PERSIST_HEADER_H
#define GK3_PERSIST_PERSIST_HEADER_H

#include "common/str.h"

#include "gk3/persist/g_persist_header.h"

namespace Gk3 {

class GSprite;

class PersistHeader : public GPersistHeader {
public:
	PersistHeader();
	~PersistHeader() override;

	bool persist(Persist *archive, int mode) override;

	void captureGameState();
	bool loadFromFile(const char *fileName);

	bool isCompressedData() const { return _compressedData; }
	uint32 getDataOffset() const { return _dataOffset; }
	void setDataOffset(uint32 dataOffset) { _dataOffset = dataOffset; }
	int32 getLocation() const { return _location; }
	int getTimeBlock() const { return _timeBlock; }
	void setTimeBlock(int timeBlock) { _timeBlock = timeBlock; }
	int32 getScore() const { return _score; }
	int32 getMaxScore() const { return _maxScore; }
	int32 getLastCd() const { return _lastCd; }
	const Common::String &getUserDescription() const { return _userDescription; }
	void setUserDescription(const Common::String &description) { _userDescription = description; }
	GSprite *getThumbnail() const { return _thumbnail; }

private:
	static const char kCopyrightText[];

	uint32 _gk3SaveVersion;
	bool _compressedData;
	uint32 _dataOffset;
	int _location;
	int _timeBlock;
	int32 _score;
	int32 _maxScore;
	int32 _lastCd;
	GSprite *_thumbnail;
	Common::String _userDescription;
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_HEADER_H
