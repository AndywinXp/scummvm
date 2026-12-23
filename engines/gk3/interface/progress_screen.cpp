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
#include "gk3/interface/progress_screen.h"

namespace Gk3 {

ProgressScreen::ProgressScreen() : _lastFillWidth(-1), _sliderSprite(0), _sliderSourceRect(0, 0, 100, 10), _sliderDestRect(0, 0, 0, 0), _stretchSlider(true) {
}

ProgressScreen::~ProgressScreen() {
	if (_sliderSprite)
		g_engine->releaseSpriteRef(_sliderSprite);
}

void ProgressScreen::setProgress(float progress) {
	if (!_sliderSprite)
		return;

	if (!_composedSprite.getHandle()) {
		warning("ProgressScreen::setProgress(): the screen is not shown");
		return;
	}

	double scaled = (double)(_sliderDestRect.right - _sliderDestRect.left) * progress + 0.5;
	if (!(scaled > -9.2e18 && scaled < 9.2e18)) {
		warning("ProgressScreen::setProgress(): progress %f out of range", progress);
		return;
	}

	Rect destRect = _sliderDestRect;

	destRect.right = (int32)(destRect.left + (int64)scaled);

	int32 fillWidth = destRect.right - destRect.left;
	if (_lastFillWidth != fillWidth) {
		_lastFillWidth = fillWidth;

		GSprite *slider = g_engine->getSpriteObject(_sliderSprite);
		GSprite *composed = g_engine->getSpriteObject(_composedSprite.getHandle());

		if (_stretchSlider) {
			composed->stretchBlit(slider, &destRect, &_sliderSourceRect);
		} else {
			Point destPosition(destRect.left, destRect.top);

			_sliderSourceRect.right = destRect.right + _sliderSourceRect.left - destRect.left;
			composed->blit(slider, &destPosition, &_sliderSourceRect, nullptr);
		}

		Rect shifted;

		_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

		Point secondaryPosition(shifted.left, shifted.top);
		Point primaryPosition(_boxRect.left, _boxRect.top);

		g_engine->blitSprite(g_engine->getSecondarySprite(), _composedSprite.getHandle(), &secondaryPosition, nullptr, nullptr);
		g_engine->blitSprite(g_engine->getPrimarySprite(), _composedSprite.getHandle(), &primaryPosition, nullptr, nullptr);
	}
}

void ProgressScreen::setSlider(int handle, const Rect *rect) {
	if (_sliderSprite)
		g_engine->releaseSpriteRef(_sliderSprite);

	_lastFillWidth = -1;
	_sliderSprite = handle;
	g_engine->addSpriteRef(handle);
	_sliderDestRect = *rect;

	const Point *size = g_engine->getSpriteSize(_sliderSprite);
	int32 spriteWidth = size->x;
	int32 destWidth = _sliderDestRect.right - _sliderDestRect.left;
	int32 spriteHeight = size->y;
	int32 destHeight = _sliderDestRect.bottom - _sliderDestRect.top;

	if (spriteWidth < destWidth || spriteHeight < destHeight) {
		_stretchSlider = true;
		_sliderSourceRect = Rect(0, 0, spriteWidth, spriteHeight);
	} else {
		int32 left = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(spriteWidth - destWidth + 1));
		int32 top = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(spriteHeight - destHeight + 1));

		_stretchSlider = false;
		_sliderSourceRect = Rect(left, top, left + destWidth, top + destHeight);
	}
}

} // End of namespace Gk3
