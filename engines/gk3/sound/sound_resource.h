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

#ifndef GK3_SOUND_SOUND_RESOURCE_H
#define GK3_SOUND_SOUND_RESOURCE_H

#include "common/list.h"
#include "common/scummsys.h"

namespace Gk3 {

class SoundResource {
public:
	explicit SoundResource(const char *name);
	virtual ~SoundResource();

	void resetData();
	virtual void freeData();
	bool isOwnedData();
	bool load(const char *name);
	void setData(byte *data, int32 size);

	static void initCache();
	static SoundResource *findCached(const char *name);
	static void addToCache(SoundResource *resource);
	static void release(SoundResource *resource);
	static void shutdownCache();
	static void purgeUnused();
	static void dumpCache();

	const byte *getData() const { return _data; }
	int32 getDataSize() const { return _dataSize; }
	const char *getName() const { return _name; }
	int getLockCount() const { return _lockCount; }

protected:
	byte *_data;
	int32 _dataSize;
	int _fileHandle;
	int _fileMapping;
	char _name[32];
	int _lockCount;

private:
	typedef Common::List<SoundResource *> CacheList;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_RESOURCE_H
