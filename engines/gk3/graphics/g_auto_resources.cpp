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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/bmp8_reader.h"
#include "gk3/graphics/g_auto_bitmap8.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_auto_texture.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/image_reader_proxy.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

GBitmap8::GBitmap8(const char *name) : GResource(name) {
	initMembers();
}

GBitmap8::GBitmap8(void *owner, const char *name) : GResource(owner, name) {
	initMembers();
}

void GBitmap8::initMembers() {
	_pixels = nullptr;
	_width = 0;
	_height = 0;
	_pitch = 0;
	_palette = nullptr;
	_paletteCount = 0;
}

GBitmap8::~GBitmap8() {
	unlockAll();
	unload();
}

const char *GBitmap8::getTypeName() {
	return "bitmap8";
}

byte *GBitmap8::create(int32 width, int32 height) {
	unload();
	GResource::load();
	return allocatePixels(width, height);
}

int32 GBitmap8::getWidth() {
	touch();
	return _width;
}

int32 GBitmap8::getHeight() {
	touch();
	return _height;
}

int32 GBitmap8::getPitch() {
	touch();
	return _pitch;
}

uint32 *GBitmap8::getPalette(int32 *count) {
	touch();

	if (count)
		*count = _paletteCount;

	return _palette;
}

byte *GBitmap8::lockPixels() {
	lock();
	return _pixels;
}

byte *GBitmap8::getPixels() {
	touch();
	return _pixels;
}

bool GBitmap8::isLocked() {
	if (_loaded)
		return _lockCount > 0;

	return false;
}

int GBitmap8::unlockPixels() {
	return unlock();
}

byte GBitmap8::getPixel(int32 x, int32 y) {
	touch();

	if (x < 0 || y < 0 || x >= _width || y >= _height)
		return 0;

	byte result = lockPixels()[y * _pitch + x];

	unlockPixels();
	return result;
}

int GBitmap8::load() {
	if (!_loaded) {
		FileMgr *fileMgr = g_engine->getFileMgr();

		GResource::load();

		Common::String fileName = Common::String(_name) + ".bmp";
		int handleStorage = 0;
		int file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

		if (!file)
			error("Error opening %s", fileName.c_str());

		readImage(file, fileName.c_str());

		if (file)
			fileMgr->close(file);
	}

	return 0;
}

bool GBitmap8::tryLoad() {
	if (_loaded)
		return true;

	FileMgr *fileMgr = g_engine->getFileMgr();
	Common::String fileName = Common::String(_name) + ".bmp";
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

	if (!file)
		return false;

	GResource::load();
	readImage(file, fileName.c_str());
	fileMgr->close(file);
	return true;
}

int GBitmap8::unload() {
	Gk3Engine::freeCounted(_pixels);
	_pixels = nullptr;
	_width = 0;
	_height = 0;
	_pitch = 0;
	Gk3Engine::freeCounted(_palette);
	_palette = nullptr;
	_paletteCount = 0;
	return GResource::unload();
}

byte *GBitmap8::allocatePixels(int32 width, int32 height) {
	_width = width;
	_height = height;
	_pitch = (width + 3) & ~3;
	_pixels = (byte *)Gk3Engine::allocateCounted(height * _pitch);
	return _pixels;
}

void GBitmap8::readImage(int fileHandle, const char *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, fileHandle, 0, -1);
	uint32 size = fileMgr->getViewSize(view);
	const byte *data = (const byte *)fileMgr->getViewPointer(view, nullptr);

	if (!data)
		error("Error opening %s", name);

	if (Bmp8Reader::matches(data, size)) {
		Bmp8Reader reader(data, size, name);

		_paletteCount = reader.getPaletteCount();
		_palette = (uint32 *)Gk3Engine::allocateCounted(_paletteCount * sizeof(uint32));
		reader.getPalette(_palette);

		int32 height = reader.getHeight();
		int32 width = reader.getWidth();

		allocatePixels(width, height);

		byte *out = lockPixels();

		for (int32 y = 0; y < height; y++) {
			const byte *row = reader.readRowRaw(nullptr);

			memcpy(out, row, width);
			out += getPitch();
		}

		unlockPixels();

		if (view)
			fileMgr->closeView(view);
	} else {
		fillRandomBitmap(fileHandle, name);

		if (view)
			fileMgr->closeView(view);
	}
}

void GBitmap8::fillRandomBitmap(int fileHandle, const char *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, fileHandle, 0, -1);
	uint32 size = fileMgr->getViewSize(view);
	const byte *data = (const byte *)fileMgr->getViewPointer(view, nullptr);

	if (!data)
		error("Error opening %s", name);

	{
		ImageReaderProxy reader(data, size, name);

		_paletteCount = 256;
		_palette = (uint32 *)Gk3Engine::allocateCounted(_paletteCount * sizeof(uint32));

		for (int32 i = 0; i < _paletteCount; i++) {
			uint32 high = (uint16)g_engine->getRandomValue();
			uint32 low = (uint16)g_engine->getRandomValue();

			_palette[i] = (high << 16) | low;
		}

		allocatePixels(reader.getWidth(), reader.getHeight());

		uint32 *words = (uint32 *)_pixels;
		int32 wordCount = _height * _pitch / 4;

		for (int32 i = 0; i < wordCount; i++) {
			uint32 high = (uint16)g_engine->getRandomValue();
			uint32 low = (uint16)g_engine->getRandomValue();

			words[i] = (high << 16) | low;
		}

		warning("GBitmap8::fillRandomBitmap(): Error: %s is not a valid 8-bit BMP file. Using random bitmap instead...", name);
	}

	if (view)
		fileMgr->closeView(view);
}

void GAutoBitmap8::create(int32 width, int32 height) {
	Point currentSize(0, 0);

	if (_bitmapHandle)
		currentSize = g_engine->getBitmap8Size(_bitmapHandle);

	if (!_bitmapHandle || currentSize.x != width || currentSize.y != height) {
		release();

		int &counter = g_engine->getAutoBitmap8Counter();
		Common::String name = Common::String::format("TempBitmap8:%d", counter);

		counter++;
		_bitmapHandle = g_engine->createBitmap8(name.c_str(), width, height);
	}
}

void GAutoBitmap8::release() {
	if (_bitmapHandle) {
		g_engine->unlockBitmap8Pixels(_bitmapHandle);

		GBitmap8 *bitmap = g_engine->getBitmap8Object(_bitmapHandle);

		g_engine->getBitmap8Table()->destroy(bitmap);
		_bitmapHandle = 0;
	}
}

GAutoSprite::GAutoSprite() : _spriteHandle(0) {
}

ClassInfo *GAutoSprite::initClassInfo() {
	return new ClassInfo("GAutoSprite", 1, 4, 50, nullptr, nullptr, reinterpret_cast<PersistStaticsFunction>(&GAutoSprite::serializeStatics), 0, nullptr);
}

int GAutoSprite::assign(int handle) {
	release();
	_spriteHandle = handle;
	return handle;
}

void GAutoSprite::create(const char *name, const Point *size, int flags) {
	create(name, size->x, size->y, flags);
}

void GAutoSprite::create(const char *name, int32 width, int32 height, int flags) {
	int32 currentWidth = 0;
	int32 currentHeight = 0;

	if (_spriteHandle) {
		GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

		sprite->touch();
		currentWidth = sprite->getSurface()->getWidth();
		currentHeight = sprite->getSurface()->getHeight();
	}

	if (!_spriteHandle || currentWidth != width || currentHeight != height) {
		release();

		if (width > 0 && height > 0) {
			int &counter = g_engine->getAutoSpriteCounter();
			Common::String uniqueName = Common::String::format("#%d#%s", counter, name);

			counter++;
			_spriteHandle = g_engine->createSprite(uniqueName.c_str(), width, height, flags);
		}
	}
}

void GAutoSprite::release() {
	if (_spriteHandle) {
		g_engine->releaseSpriteRef(_spriteHandle);

		GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

		g_engine->getSpriteTable()->destroy(sprite);
		_spriteHandle = 0;
	}
}

void GAutoSprite::blitFrom(int sourceHandle, const Point *position, const Rect *sourceRect) {
	g_engine->blitSprite(_spriteHandle, sourceHandle, position, sourceRect, nullptr);
}

const Point *GAutoSprite::getSize() {
	GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

	sprite->touch();
	return sprite->getSurface()->getSize();
}

bool GAutoSprite::persist(Persist *archive, const char *name) {
	const int defaultSpriteHandle = 0;
	return archive->persistSpriteHandle(name, &_spriteHandle, &defaultSpriteHandle);
}

void GAutoSprite::serializeStatics(Persist *archive) {
	const int32 defaultZeroInt = 0;
	int &counter = g_engine->getAutoSpriteCounter();
	int32 value = counter;

	Persist::persistValue(archive, "counter", &value, &defaultZeroInt);

	if (!archive->isSaving()) {
		if (counter < value)
			counter = value;
	}
}

int GAutoTexture::assign(int handle) {
	release();
	_textureHandle = handle;
	return handle;
}

void GAutoTexture::create(int32 width, int32 height) {
	Point oldSize(0, 0);

	if (_textureHandle)
		oldSize = g_engine->getTextureSize(_textureHandle);

	Point size(width, height);

	GSurface::adjustTextureSize(&size);

	if (!_textureHandle)
		oldSize = size;

	if (!_textureHandle || oldSize.x != size.x || oldSize.y != size.y) {
		release();

		if (oldSize.x > 0 && oldSize.y > 0) {
			int &counter = g_engine->getAutoTextureCounter();
			Common::String name = Common::String::format("#%d#", counter);

			counter++;
			_textureHandle = g_engine->createTexture(name.c_str(), size.x, size.y, 1);
		}
	}
}

void GAutoTexture::release() {
	if (_textureHandle) {
		g_engine->unlockTexture(_textureHandle);

		GTexture *texture = g_engine->getTexture(_textureHandle);

		g_engine->getTextureTable()->destroy(texture);
		_textureHandle = 0;
	}
}

} // End of namespace Gk3
