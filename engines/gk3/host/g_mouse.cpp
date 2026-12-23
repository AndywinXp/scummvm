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

#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/host/g_mouse.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

GMouse &GMouse::instance() {
	if (!GMousePainter::getPainter())
		GMousePainter::createDefaultPainter();

	if (!g_engine->getMouse()) {
		ClassInfo *painterClass = ClassInfo::findByName("GMousePainter");
		if (painterClass)
			painterClass->registerHeapInstance(GMousePainter::getPainter(), kInstanceKindCore);
		else
			warning("GMouse::instance(): class GMousePainter is not registered");

		g_engine->setMouse(new GMouse());
	}

	return *g_engine->getMouse();
}

void GMouse::init(const Point *size, int period) {
	_started = true;

	_underSurface = g_engine->createSprite("(MouseUnder)", size->x, size->y, 0);
	g_engine->getSpriteObject(_underSurface)->setVisible(false);

	_workSurface = g_engine->createSprite("(MouseWork)", 2 * size->x, 2 * size->y, 0);
	g_engine->getSpriteObject(_workSurface)->setVisible(false);

	_period = period;
}

void GMouse::shutdown() {
	if (!_started)
		return;

	_started = false;

	if (g_engine->isUiComposite() && g_engine->getHwDevice())
		g_engine->getHwDevice()->hideCursor();

	if (_underSurface)
		g_engine->releaseSpriteRef(_underSurface);

	if (_workSurface)
		g_engine->releaseSpriteRef(_workSurface);

	_underSurface = 0;
	_workSurface = 0;
	releaseOverlay();
	_overlayWidth = 0;
	_overlayHeight = 0;
}

bool GMouse::ensureOverlay(int32 width, int32 height) {
	if (_overlaySurface && width <= _overlayWidth && height <= _overlayHeight)
		return true;

	releaseOverlay();

	_overlayWidth = MAX<int32>(width, _overlayWidth);
	_overlayHeight = MAX<int32>(height, _overlayHeight);
	_overlaySurface = g_engine->createSprite("(MouseOverlay)", _overlayWidth, _overlayHeight, 0);
	_overlayAlpha.resize((uint32)(_overlayWidth * _overlayHeight));

	GSprite *sprite = g_engine->getSpriteObject(_overlaySurface);

	if (!sprite) {
		warning("GMouse::ensureOverlay(): the cursor overlay could not be created");
		return false;
	}

	sprite->getSurface()->setAlphaPlane(&_overlayAlpha[0], _overlayWidth);
	return true;
}

void GMouse::releaseOverlay() {
	if (_overlaySurface) {
		g_engine->releaseSpriteRef(_overlaySurface);
		g_engine->getSpriteTable()->destroy(g_engine->getSpriteObject(_overlaySurface));
	}

	_overlaySurface = 0;
}

void GMouse::updateOverlay() {
	HwDevice *device = g_engine->getHwDevice();

	if (getShowCount() <= 0) {
		device->hideCursor();
		return;
	}

	GMousePainter::getPainter()->paintHook4();

	Point position;

	g_engine->getMousePosition(&position);

	Rect rect = getPaintRect(&position);
	int32 width = rect.right - rect.left;
	int32 height = rect.bottom - rect.top;

	if (width <= 0 || height <= 0 || !ensureOverlay(width, height)) {
		device->hideCursor();
		return;
	}

	int32 pitch = 0;
	byte *bits = (byte *)g_engine->lockSpritePixels(_overlaySurface, &pitch);

	if (!bits) {
		device->hideCursor();
		return;
	}

	for (int32 y = 0; y < _overlayHeight; y++)
		memset(bits + y * pitch, 0, 2 * _overlayWidth);

	memset(&_overlayAlpha[0], 0, _overlayAlpha.size());
	g_engine->unlockSpritePixels(_overlaySurface);

	Point hotSpot(GMousePainter::getPainter()->getHotSpot()->x, GMousePainter::getPainter()->getHotSpot()->y);

	drawCursor(_overlaySurface, &hotSpot);

	bits = (byte *)g_engine->lockSpritePixels(_overlaySurface, &pitch);
	device->uploadCursor(bits, pitch, &_overlayAlpha[0], _overlayWidth, width, height);
	g_engine->unlockSpritePixels(_overlaySurface);

	float fractionX;
	float fractionY;

	g_engine->getMouseSubPixel(&fractionX, &fractionY);
	device->setCursorPosition((float)rect.left + fractionX, (float)rect.top + fractionY);
}

void GMouse::setShowCount(int count) {
	bool wasVisible = getShowCount() > 0;
	_showCount = count;

	bool isVisible = getShowCount() > 0;
	if (wasVisible != isVisible)
		GMousePainter::getPainter()->invalidateInterface(isVisible);
}

int GMouse::getShowCount() const {
	return _showCount;
}

void GMouse::showCursor(bool show) {
	setShowCount(getShowCount() + (show ? 1 : -1));
}

void GMouse::setCursorVisible(bool visible) {
	setShowCount(visible);
}

Rect GMouse::getPaintRect(const Point *position) const {
	if (getShowCount() <= 0)
		return Rect::zero;

	return GMousePainter::getPainter()->getRect(position);
}

void GMouse::drawCursor(int surface, const Point *position) {
	if (getShowCount() > 0)
		GMousePainter::getPainter()->draw(surface, position);
}

void GMouse::onBeforeFlip() {
	if (!_started)
		return;

	if (g_engine->isUiComposite()) {
		_savedRect = Rect::zero;
		_lastRect = Rect::zero;
		updateOverlay();
		return;
	}

	Point origin(0, 0);
	bool multipleBuffers = g_engine->getBufferCount() > 1;
	if (multipleBuffers) {
		_savedRect = _lastRect;

		Point size(_lastRect.right - _lastRect.left, _lastRect.bottom - _lastRect.top);
		Rect source(&origin, &size);
		g_engine->blitSprite(_workSurface, _underSurface, &origin, &source, nullptr);
	} else {
		_savedRect = Rect::zero;
	}

	int primarySprite = g_engine->getPrimarySprite();

	if (getShowCount() <= 0) {
		_lastRect = Rect::zero;
		return;
	}

	GMousePainter::getPainter()->paintHook4();

	Point position;

	g_engine->getMousePosition(&position);
	_lastRect = getPaintRect(&position);
	g_engine->blitSprite(_underSurface, primarySprite, &origin, &_lastRect, nullptr);
	drawCursor(primarySprite, &position);
}

void GMouse::onAfterFlip() {
	if (!_started)
		return;

	const Rect *rect = &_lastRect;
	int surface = _underSurface;

	if (g_engine->getBufferCount() > 1) {
		rect = &_savedRect;
		surface = _workSurface;
	}

	if (rect->left < rect->right && rect->top < rect->bottom) {
		int primarySprite = g_engine->getPrimarySprite();
		if (g_engine->getBufferCount() == 3)
			primarySprite = g_engine->getScreen2Sprite();

		Point origin(0, 0);
		Point size(rect->right - rect->left, rect->bottom - rect->top);
		Rect source(&origin, &size);
		Point destination(rect->left, rect->top);
		g_engine->blitSprite(primarySprite, surface, &destination, &source, nullptr);
	}

	_nextTick = _period + g_system->getMillis();
}

} // End of namespace Gk3
