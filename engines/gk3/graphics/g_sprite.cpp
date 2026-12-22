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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GSprite::GSprite(const char *name) : GResource(name) {
	initMembers();
}

GSprite::GSprite(const char *name, int format) : GResource(name) {
	initMembers();
	_format = format;
}

GSprite::GSprite(int dynamicCtor, const char *name) : GResource((void *)nullptr, name) {
	initMembers();
}

void GSprite::initMembers() {
	_flags = 5;
	_surface = nullptr;
	_format = 0;
}

GSprite::~GSprite() {
	unlockAll();
	unload();
}

const char *GSprite::getTypeName() {
	return "sprite";
}

void GSprite::create(int32 width, int32 height) {
	unload();
	GResource::load();

	_surface = new GSurface(false);
	_surface->create(width, height, _format, 0, 2);
	_surface->setColorKey(0xF800F8);
	_flags &= ~4;
}

void GSprite::attachSurface(byte *pixels, int32 width, int32 height, int32 pitch) {
	unlockAll();
	unload();
	GResource::load();
	lock();

	_surface = new GSurface(false);
	_surface->attach(pixels, width, height, pitch);
	_flags = (_flags & ~6) | 2;
}

void GSprite::setTransparent(uint8 transparent) {
	touch();
	_surface->setTransparent(transparent);
}

void GSprite::setPixelHitTest(bool enabled) {
	touch();

	if (enabled)
		_flags |= 1;
	else
		_flags &= ~1;
}

void GSprite::setPersistPixels(bool enabled) {
	if (enabled)
		_flags |= 8;
	else
		_flags &= ~8;
}

void GSprite::setVisible(bool visible) {
	if (visible)
		_flags &= ~0x10;
	else
		_flags |= 0x10;
}

int GSprite::load() {
	if (!_loaded) {
		GResource::load();

		_surface = new GSurface(false);
		_surface->loadBitmap(_name, _format, 0, 2);
		_surface->setColorKey(0xF800F8);
	}

	return 0;
}

bool GSprite::loadIfExists() {
	if (_loaded)
		return true;

	_surface = new GSurface(false);

	if (_surface->loadBitmapIfExists(_name, _format, 0, 2)) {
		GResource::load();
		_surface->setColorKey(0xF800F8);
		return true;
	}

	unload();
	return false;
}

int GSprite::unload() {
	delete _surface;
	_surface = nullptr;
	return GResource::unload();
}

bool GSprite::isLocked() {
	if (GResource::isLocked()) {
		if ((_flags & 2) == 0 && (_flags & 0x10) == 0)
			return true;
	}

	return false;
}

void GSprite::serializeFields(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;
	const bool defaultFalse = false;
	Point createdSize(0, 0);

	Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_Format", &_format);

	if ((_flags & 4) == 0) {
		if (persist->isSaving()) {
			touch();
			createdSize.x = _surface->getWidth();
			createdSize.y = _surface->getHeight();
		}

		Persist::persistPointWithDefault(persist, "createdSize", &createdSize.x);

		if (!persist->isSaving()) {
			unlockAll();
			create(createdSize.x, createdSize.y);
		}

		if ((_flags & 8) != 0) {
			void *bits = lockBits();

			touch();
			persist->persistBinary("m_Surface", bits, createdSize.y * _surface->getPitch());
			unlockBits();
		}
	}

	GResource::serializeFields(persist);

	if ((_flags & 0x20) != 0) {
		Point liveResolution;

		g_engine->getScreenRect()->getSize(&liveResolution);

		Point savedResolution = liveResolution;

		touch();

		Point currentSize(_surface->getWidth(), _surface->getHeight());

		Persist::persistPointWithDefault(persist, "currentRes", &savedResolution.x);
		Persist::persistPointWithDefault(persist, "currentSize", &currentSize.x);

		if (!persist->isSaving() && savedResolution.x == liveResolution.x && savedResolution.y == liveResolution.y)
			resize(&currentSize, false);
	}

	bool transparent = isTransparent() != 0;

	Persist::persistBool(persist, "transparent", &transparent, &defaultFalse);

	uint32 color = getSurface()->getColorKey();

	Persist::persistHexValue(persist, "colorKey", &color, &defaultZeroUnsigned);

	if (!persist->isSaving()) {
		setTransparent(transparent);
		getSurface()->setColorKey(color);
	}
}

int GSprite::isTransparent() {
	touch();
	return _surface->getFlags() & GSurface::kFlagTransparent;
}

bool GSprite::hitTest(const Point *point) {
	touch();

	if (point->x < 0 || point->y < 0)
		return false;

	if (point->x >= _surface->getWidth())
		return false;

	if (point->y >= _surface->getHeight())
		return false;

	if ((_flags & 1) != 0)
		return _surface->isTransparentAt(point->x, point->y) == 0;

	return true;
}

uint32 GSprite::getPixel(int32 x, int32 y) {
	touch();
	return _surface->getPixel(x, y);
}

void GSprite::blit(GSprite *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface();

	_surface->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
}

void GSprite::blitTexture(GTexture *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface(0);

	_surface->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
}

void GSprite::stretchBlit(GSprite *source, const Rect *destinationRect, const Rect *sourceRect) {
	Point origin(0, 0);
	Rect defaultDestination;
	Rect defaultSource;

	if (!destinationRect) {
		touch();

		Point size(_surface->getWidth(), _surface->getHeight());

		defaultDestination = Rect(&origin, &size);
		destinationRect = &defaultDestination;
	}

	if (!sourceRect) {
		source->touch();

		Point size(source->_surface->getWidth(), source->_surface->getHeight());

		defaultSource = Rect(&origin, &size);
		sourceRect = &defaultSource;
	}

	_surface->stretchBlit(source->getSurface(), destinationRect, sourceRect);
}

void GSprite::fillRect(uint32 color, const Rect *rect, const BlitFx *fx) {
	touch();
	_surface->fillRect(color, rect, fx);
}

void GSprite::resize(const Point *size, bool force) {
	touch();
	_flags |= 0x20;

	if (force || size->x != _surface->getWidth() || size->y != _surface->getHeight()) {
		GSurface *newSurface = new GSurface(false);

		newSurface->create(size->x, size->y, _format, 0, 2);

		Rect destinationRect(0, 0, newSurface->getWidth(), newSurface->getHeight());
		Rect sourceRect(0, 0, _surface->getWidth(), _surface->getHeight());

		newSurface->copyPixels(&destinationRect, _surface, &sourceRect, false);
		delete _surface;
		_surface = newSurface;
		_surface->setColorKey(0xF800F8);
	}
}

void *GSprite::lockBits() {
	lock();
	return _surface->lock(0xFFFF);
}

void *GSprite::getLockedBits() {
	touch();
	return _surface->getLockedBits();
}

bool GSprite::hasLockedBits() {
	return _loaded && _surface->getLockedBits() != nullptr;
}

void GSprite::unlockBits() {
	_surface->unlock();
	unlock();
}

GSurface *GSprite::getSurface() {
	touch();
	return _surface;
}

} // End of namespace Gk3
