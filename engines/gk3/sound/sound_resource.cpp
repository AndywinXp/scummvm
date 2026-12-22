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

#include "common/debug.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sound/sound_resource.h"

namespace Gk3 {

SoundResource::SoundResource(const char *name) : _fileHandle(0), _fileMapping(0) {
	uint8 nameLength;

	resetData();
	GResource::copyResourceName(_name, &nameLength, name);
	_lockCount = 0;
}

SoundResource::~SoundResource() {
	freeData();
}

void SoundResource::resetData() {
	_data = nullptr;
	_dataSize = 0;
}

void SoundResource::freeData() {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (isOwnedData()) {
		delete[] _data;
	} else {
		if (_fileMapping) {
			fileMgr->closeView(_fileMapping);
			_fileMapping = 0;
		}

		if (_fileHandle) {
			fileMgr->close(_fileHandle);
			_fileHandle = 0;
		}
	}

	resetData();
}

bool SoundResource::isOwnedData() {
	return !_fileMapping || g_engine->getFileMgr()->getViewPointer(_fileMapping, nullptr) == nullptr;
}

bool SoundResource::load(const char *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int storage = 0;

	_fileHandle = *fileMgr->open(&storage, name, 1);
	if (!_fileHandle) {
		g_engine->reportMissingResource("soundData", name);
		_fileHandle = *fileMgr->open(&storage, "default.wav", 1);
	}

	if (_fileHandle) {
		_fileMapping = *fileMgr->createView(&storage, _fileHandle, 0, -1);

		if (_fileMapping) {
			_data = (byte *)fileMgr->getViewPointer(_fileMapping, nullptr);
			_dataSize = fileMgr->getViewSize(_fileMapping);
		}
	}

	return _data != nullptr;
}

void SoundResource::setData(byte *data, int32 size) {
	if (_lockCount <= 1) {
		SoundResource::freeData();
		_data = data;
		_dataSize = size;
	}
}

void SoundResource::initCache() {
	g_engine->setSoundResourceCache(new CacheList());
}

SoundResource *SoundResource::findCached(const char *name) {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache) {
		warning("SoundResource::findCached(): the cache does not exist");
		return nullptr;
	}

	for (CacheList::iterator it = cache->begin(); it != cache->end(); ++it) {
		SoundResource *resource = *it;
		if (!scumm_stricmp(name, resource->_name)) {
			resource->_lockCount++;
			return resource;
		}
	}

	return nullptr;
}

void SoundResource::addToCache(SoundResource *resource) {
	resource->_lockCount++;

	CacheList *cache = g_engine->getSoundResourceCache();
	if (cache)
		cache->push_back(resource);
	else
		warning("SoundResource::addToCache(): the cache does not exist");
}

void SoundResource::release(SoundResource *resource) {
	resource->_lockCount--;
	if (resource->_lockCount <= 0 && !resource->isOwnedData()) {
		CacheList *cache = g_engine->getSoundResourceCache();
		if (cache) {
			for (CacheList::iterator it = cache->begin(); it != cache->end();) {
				if (*it == resource)
					it = cache->erase(it);
				else
					++it;
			}
		}

		delete resource;
	}
}

void SoundResource::shutdownCache() {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache)
		return;

	for (CacheList::iterator it = cache->begin(); it != cache->end(); ++it)
		delete *it;

	cache->clear();
	delete cache;
	g_engine->setSoundResourceCache(nullptr);
}

void SoundResource::purgeUnused() {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache) {
		warning("SoundResource::purgeUnused(): the cache does not exist");
		return;
	}

	CacheList::iterator it = cache->begin();

	while (it != cache->end()) {
		SoundResource *resource = *it;
		if (resource->_lockCount > 0) {
			++it;
			continue;
		}

		delete resource;

		for (CacheList::iterator candidate = cache->begin(); candidate != cache->end();) {
			if (*candidate == resource)
				candidate = cache->erase(candidate);
			else
				++candidate;
		}

		it = cache->begin();
	}
}

void SoundResource::dumpCache() {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache)
		return;

	for (CacheList::iterator it = cache->begin(); it != cache->end(); ++it)
		debug("SoundResource Size(%7d) LockCount(%2d) Name(%s)", (*it)->_dataSize, (*it)->_lockCount, (*it)->_name);
}

} // End of namespace Gk3
