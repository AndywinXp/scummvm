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
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/image_reader_proxy.h"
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

} // End of namespace Gk3
