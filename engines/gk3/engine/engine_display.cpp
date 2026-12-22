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

#include "gk3/gk3.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/soft_raster_state.h"
#include "gk3/host/g_mouse.h"

namespace Gk3 {

void Gk3Engine::fillRects(uint32 color, const Rect *rects, int32 count) {
	GSprite *backBuffer = getSpriteObject(_primarySprite);
	if (!backBuffer)
		return;

	GSurface *surface = backBuffer->getSurface();

	if (!rects) {
		surface->fillRect(color, nullptr, nullptr);
		return;
	}

	for (int32 i = 0; i < count; i++) {
		Rect clipped;

		if (clipped.intersect(&_clipRect, &rects[i]))
			surface->fillRect(color, &clipped, nullptr);
	}
}

void Gk3Engine::flip() {
	if (_suspended > 0 || !_initialized)
		return;

	Rect clientRect = _clipRect;

	clientRect.offset(&_windowOrigin);
	if (!clientRect.isNonEmpty())
		return;

	GMouse::instance().onBeforeFlip();
	presentBackBuffer(&clientRect);
	GMouse::instance().onAfterFlip();
}

void Gk3Engine::createDisplaySprites() {
	GSprite *screenSprite = new GSprite("(ScreenSprite)");

	screenSprite->attachSurface(_backBufferPixels, _startupWidth, _startupHeight, _displayPitch);

	int32 index = _spriteTable->add(screenSprite);

	_primarySprite = makeResourceHandle(screenSprite, index);

	GSprite *depthSprite = new GSprite("(ZBufferSprite)");

	depthSprite->attachSurface(_zBufferPixels, _startupWidth, _startupHeight, _displayPitch);
	index = _spriteTable->add(depthSprite);
	_zBufferSprite = makeResourceHandle(depthSprite, index);
}

void Gk3Engine::releaseDisplaySprites() {
	if (_primarySprite) {
		getSpriteObject(_primarySprite)->unlock();
		_primarySprite = 0;
	}

	if (_zBufferSprite) {
		getSpriteObject(_zBufferSprite)->unlock();
		_zBufferSprite = 0;
	}
}

bool Gk3Engine::drawPaintIndicator(bool second, int red, int green, int blue) {
	Rect rect(1, 17, 4, 46);

	if (second)
		rect = Rect(_windowOrigin.x + 1, _windowOrigin.y + 17, _windowOrigin.x + 4, _windowOrigin.y + 46);

	uint32 color;

	if (_paintIndicatorPhase)
		color = (uint8)red | ((uint32)(uint8)green << 8) | ((uint32)(uint8)blue << 16);
	else
		color = (uint8)(red / 2) | ((uint32)(uint8)(green / 2) << 8) | ((uint32)(uint8)(blue / 2) << 16);

	fillSpriteRectFactor(second ? _secondarySprite : _primarySprite, color, &rect, 1.0f);

	bool previousPhase = _paintIndicatorPhase != 0;

	_paintIndicatorPhase = _paintIndicatorPhase == 0;
	return previousPhase;
}

void Gk3Engine::lockSoftwareBuffers() {
	if (!_softwareRenderer)
		return;

	if (_softwareBufferLockDepth++ == 0) {
		GSprite *backBuffer = getSpriteObject(_primarySprite);
		GSprite *depthBuffer = getSpriteObject(_zBufferSprite);
		if (!backBuffer || !depthBuffer)
			return;

		_softBackBufferBits = (uint16 *)backBuffer->lockBits();
		_softDepthBufferBits = (uint16 *)depthBuffer->lockBits();
		getRasterState()->softBackBufferBits = _softBackBufferBits;
		getRasterState()->softDepthBufferBits = _softDepthBufferBits;
	}
}

void Gk3Engine::unlockSoftwareBuffers() {
	if (!_softwareRenderer)
		return;

	if (!--_softwareBufferLockDepth) {
		GSprite *backBuffer = getSpriteObject(_primarySprite);
		GSprite *depthBuffer = getSpriteObject(_zBufferSprite);
		if (!backBuffer || !depthBuffer)
			return;

		backBuffer->unlockBits();
		depthBuffer->unlockBits();
	}
}

} // End of namespace Gk3
