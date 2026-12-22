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

#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/mul_reader.h"
#include "gk3/graphics/mul_reader_v1.h"
#include "gk3/graphics/mul_reader_v2.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

GTexture::GTexture(const char *name) : GResource(name) {
	init();
}

GTexture::GTexture(const char *name, int format, int quality) : GResource(name) {
	init();
	_format = format;
	_quality = quality;
}

GTexture::GTexture(void *unused, const char *name) : GResource(unused, name) {
	init();
}

void GTexture::init() {
	_surfaces = nullptr;
	_surfaceCount = 0;
	_quality = 2;
	_flags = (g_engine->isSoftwareRenderer() ? 1 : 0) | 4;
	_format = 1;
	_dirtyMipMask = 0;
	_mipLevelCount = 1;
	_mipBuffer = nullptr;
	_mipBits[0] = nullptr;
	_mipBits[1] = nullptr;
	_mipBits[2] = nullptr;
	_mipBits[3] = nullptr;
}

GTexture::~GTexture() {
	unlockAll();
	unload();
}

const char *GTexture::getTypeName() {
	return "texture";
}

void GTexture::create(const Point *size, bool canMip) {
	unload();
	GResource::load();
	lock();
	allocSurfaces(1);

	_surfaces[0] = new GSurface(false);

	int surfaceFlags = 1;

	if (canMip) {
		surfaceFlags = 3;
		_flags |= 2;
	}

	_surfaces[0]->create(size->x, size->y, _format, surfaceFlags, 2);
	_surfaceCount = 1;

	if ((_flags & 1) != 0)
		allocMipBuffers();

	unlock();
	_flags &= ~4;
	_dirtyMipMask = 0xFFFFFFFE;
}

int GTexture::load() {
	if (_loaded)
		return 0;

	FileMgr *fileMgr = g_engine->getFileMgr();

	GResource::load();
	syncDeviceFlag();

	Common::String bitmapName = Common::String(_name) + ".bmp";
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, bitmapName.c_str(), 1);

	if (!file) {
		Common::String multiName = Common::String(_name) + ".mul";

		file = *fileMgr->open(&handleStorage, multiName.c_str(), 1);

		if (file) {
			loadMul(file, multiName.c_str());
		} else {
			g_engine->reportMissingResource(getTypeName(), bitmapName.c_str());
			bitmapName = "default.bmp";
			file = *fileMgr->open(&handleStorage, bitmapName.c_str(), 1);

			if (!file)
				error("Error opening %s", bitmapName.c_str());

			loadBitmap(file, bitmapName.c_str());
		}
	} else {
		loadBitmap(file, bitmapName.c_str());
	}

	_dirtyMipMask = 0xFFFFFFFE;

	if (file)
		fileMgr->close(file);

	return 0;
}

int GTexture::unload() {
	if (_mipBuffer) {
		int32 count = computeMipLevels();

		GSurface::removeUsedMemory(count);
		delete[] _mipBuffer;
		_mipBuffer = nullptr;
	}

	for (int i = 0; i < _surfaceCount; i++) {
		if (_surfaces && _surfaces[i]) {
			delete _surfaces[i];
			_surfaces[i] = nullptr;
		}
	}

	delete[] _surfaces;
	_surfaces = nullptr;
	_surfaceCount = 0;
	_mipBits[0] = nullptr;
	_mipBits[1] = nullptr;
	_mipBits[2] = nullptr;
	_mipBits[3] = nullptr;
	return GResource::unload();
}

bool GTexture::isLocked() {
	return GResource::isLocked() && (_flags & 8) == 0;
}

void GTexture::serializeFields(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;
	const int defaultQuality = 1;
	const bool defaultFalse = false;

	Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_Format", &_format);
	persist->persistQuality("m_Quality", &_quality, &defaultQuality);

	if (!persist->isSaving()) {
		syncDeviceFlag();

		if (g_engine->isHardwareRenderer()) {
			if ((_flags & 0x10) != 0)
				_format = 1;
		} else if ((_flags & 0x10) != 0) {
			_format = 0;
		}
	}

	if ((_flags & 4) == 0) {
		Point size(0, 0);
		bool canMip = false;

		if (persist->isSaving()) {
			GSurface *surface = getSurface(0);

			size.x = surface->getWidth();
			size.y = surface->getHeight();
			canMip = (_flags & 2) != 0;
		}

		Persist::persistPointWithDefault(persist, "size", &size.x);
		Persist::persistBool(persist, "canMip", &canMip, &defaultFalse);

		if (!persist->isSaving()) {
			unlockAll();
			create(&size, canMip);
		}
	}

	GResource::serializeFields(persist);

	bool transparent = (getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0;

	Persist::persistBool(persist, "transparent", &transparent, &defaultFalse);

	if (!persist->isSaving())
		getSurface(0)->setTransparent(transparent);
}

Point *GTexture::getMipSize(Point *size, int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	GSurface *surface = getSurface(0);

	size->x = surface->getWidth() >> level;
	size->y = surface->getHeight() >> level;
	return size;
}

int32 GTexture::getMipPitch(int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	if (level)
		return getSurface(0)->getWidth() >> (level - 1);

	return getSurface(0)->getPitch();
}

void GTexture::copyFrom(GTexture *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface(0);

	getSurface(0)->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
	markDirty();
}

void GTexture::copyFromSprite(GSprite *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface();

	getSurface(0)->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
	markDirty();
}

void GTexture::markDirty() {
	if (_loaded) {
		_dirtyMipMask = 0xFFFFFFFE;
		_lastUseFrame = g_engine->getFrameCounter();
	}
}

void *GTexture::lockMipBits(int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	if (level) {
		if ((_dirtyMipMask & (1 << level)) != 0)
			buildMipLevel(level);

		return _mipBits[level];
	}

	return getSurface(0)->lock(0xFFFF);
}

void GTexture::unlockMipBits(int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	if (!level)
		getSurface(0)->unlock();
}

GSurface *GTexture::getSurface(int index) {
	touch();

	if (!_surfaces || index < 0 || index >= _surfaceCount) {
		warning("GTexture::getSurface(): surface %d is outside the %d surfaces of '%s'", index, _surfaceCount, _name);
		return nullptr;
	}

	return _surfaces[index];
}

void GTexture::allocSurfaces(int count) {
	_surfaceCount = count;
	_surfaces = new GSurface *[count];
	memset(_surfaces, 0, count * sizeof(GSurface *));
}

void GTexture::loadBitmap(int file, const char *name) {
	lock();
	allocSurfaces(1);

	_surfaces[0] = new GSurface(false);
	_surfaces[0]->loadBitmapFromHandle(file, name, _format, 7, _quality);

	if ((_flags & 1) != 0)
		allocMipBuffers();

	unlock();
}

void GTexture::loadMul(int handle, const char *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, handle, 0, -1);
	const byte *data = (const byte *)fileMgr->getViewPointer(view, nullptr);
	uint32 size = fileMgr->getViewSize(view);

	if (size >= 8 && READ_LE_UINT32(data) == 0x4D554C54) {
		MulReaderV1 reader(data, size);

		loadMulImages(&reader, name);
	} else if (size >= 0x10 && READ_LE_UINT32(data) == 0x4D554C32) {
		MulReaderV2 reader(data, size);

		loadMulImages(&reader, name);
	} else {
		error("%s is not a recognized multi image (MUL) file type", name);
	}

	if (view)
		fileMgr->closeView(view);
}

void GTexture::loadMulImages(MulReader *reader, const char *name) {
	int32 count = reader->getImageCount();

	if (count < 1)
		error("%s is not a valid multi image (MUL) file", name);

	lock();
	allocSurfaces(count);

	for (int i = 0; i < _surfaceCount; i++) {
		_surfaces[i] = new GSurface(false);
		reader->readImage(_surfaces[i], name, _format, 5);
	}

	unlock();
}

void GTexture::syncDeviceFlag() {
	if (g_engine->isHardwareRenderer())
		_flags &= ~1;
	else
		_flags |= 1;
}

void GTexture::allocMipBuffers() {
	int32 count = computeMipLevels();

	_mipBuffer = new uint16[count];
	GSurface::addUsedMemory(count);

	GSurface *surface = getSurface(0);
	int32 size = surface->getWidth() * surface->getHeight();
	uint16 *cursor = _mipBuffer;

	for (int level = 1; level < _mipLevelCount; level++) {
		_mipBits[level] = cursor;
		size >>= 2;
		cursor += size;
	}
}

int32 GTexture::computeMipLevels() {
	int32 total = 0;
	GSurface *surface = getSurface(0);
	int32 width = surface->getWidth();
	int32 height = surface->getHeight();
	int32 pixels = width * height;

	_mipLevelCount = 1;

	do {
		if (width <= 1)
			break;

		if (height <= 1)
			break;

		pixels >>= 2;
		total += pixels;
		width >>= 1;
		height >>= 1;
		_mipLevelCount++;
	} while (_mipLevelCount < 4);

	return total;
}

void GTexture::buildMipLevel(int level) {
	if (((1 << level) & _dirtyMipMask) == 0)
		return;

	for (int current = 1; current <= level; current++) {
		if (((1 << current) & _dirtyMipMask) == 0)
			continue;

		uint16 *source;

		if (current == 1)
			source = (uint16 *)getSurface(0)->lock(0xFFFF);
		else
			source = _mipBits[current - 1];

		Point sourceSize;
		Point destinationSize;

		getMipSize(&sourceSize, current - 1);

		int32 sourcePitch = getMipPitch(current - 1);
		uint16 *destination = _mipBits[current];

		getMipSize(&destinationSize, current);

		int32 destinationPitch = getMipPitch(current);

		if ((getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0) {
			uint16 *destinationRow = destination;
			const uint16 *sourceRow = source;

			for (int32 y = 0; y < destinationSize.y; y++) {
				const uint16 *in = sourceRow;
				uint16 *out = destinationRow;

				for (int32 x = 0; x < destinationSize.x; x++) {
					*out = *in;
					out++;
					in += 2;
				}

				destinationRow = (uint16 *)((byte *)destinationRow + destinationPitch);
				sourceRow = (const uint16 *)((const byte *)sourceRow + 2 * sourcePitch);
			}
		} else {
			int format = _format;

			if (format)
				format = 3;

			Gk3Engine::halveImage16(destination, &destinationSize, destinationPitch, source, &sourceSize, sourcePitch, format);
		}

		if (current == 1)
			getSurface(0)->unlock();
	}

	_dirtyMipMask &= 0xFFFFFFFFu << (level + 1);
}

} // End of namespace Gk3
