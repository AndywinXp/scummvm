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
#include "gk3/graphics/font.h"
#include "gk3/graphics/g_screen_box.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/hide_cursor.h"

namespace Gk3 {

GScreenBox::GScreenBox() : _font(nullptr), _textPos(0, 0), _backgroundSprite(0), _overlaySprite(0), _boxRect(0, 0, 0, 0), _overlayRect(0, 0, 0, 0), _hideCursor(nullptr) {
}

GScreenBox::~GScreenBox() {
	if (_backgroundSprite)
		g_engine->releaseSpriteRef(_backgroundSprite);

	if (_overlaySprite)
		g_engine->releaseSpriteRef(_overlaySprite);

	delete _hideCursor;
	_savedPrimary.release();
	_savedSecondary.release();
	_composedSprite.release();
}

void GScreenBox::setFont(Font *font) {
	_font = font;
}

void GScreenBox::setBackground(int sprite) {
	if (_backgroundSprite != sprite) {
		if (_backgroundSprite)
			g_engine->releaseSpriteRef(_backgroundSprite);

		_backgroundSprite = sprite;

		if (sprite) {
			g_engine->addSpriteRef(sprite);

			const Point *size = g_engine->getSpriteSize(_backgroundSprite);
			int32 width = size->x;
			int32 left = g_engine->getScreenCenter()->x - size->x / 2;
			int32 top = g_engine->getScreenCenter()->y - size->y / 2;
			int32 height = size->y;

			_boxRect = Rect(left, top, left + width, top + height);
		}
	}
}

void GScreenBox::setOverlay(int sprite, const Point *position) {
	if (_overlaySprite != sprite) {
		if (_overlaySprite)
			g_engine->releaseSpriteRef(_overlaySprite);

		_overlaySprite = sprite;

		if (sprite) {
			g_engine->addSpriteRef(sprite);

			const Point *size = g_engine->getSpriteSize(_overlaySprite);

			_overlayRect = Rect(position->x, position->y, size->x + position->x, size->y + position->y);
		}
	}
}

void GScreenBox::show() {
	HideCursor *newHideCursor = new HideCursor(true);

	delete _hideCursor;
	_hideCursor = newHideCursor;

	int32 height = _boxRect.bottom - _boxRect.top;
	int32 width = _boxRect.right - _boxRect.left;
	if (width <= 0 || height <= 0) {
		warning("GScreenBox::show(): the box has no size");
		return;
	}

	Point origin(0, 0);

	_composedSprite.release();
	_composedSprite.create("Gk3ScreenGrabber", width, height, 0);
	_composedSprite.blitFrom(_backgroundSprite, &origin, nullptr);
	g_engine->getSpriteObject(_composedSprite.getHandle())->setVisible(false);

	_savedSecondary.release();
	_savedSecondary.create("Gk3ScreenGrabber", width, height, 0);

	Rect screenRect = g_engine->clientToScreenRect(&_boxRect);

	_savedSecondary.blitFrom(g_engine->getSecondarySprite(), &origin, &screenRect);
	g_engine->getSpriteObject(_savedSecondary.getHandle())->setVisible(false);

	_savedPrimary.release();
	_savedPrimary.create("Gk3ScreenGrabber", width, height, 0);
	_savedPrimary.blitFrom(g_engine->getPrimarySprite(), &origin, &_boxRect);
	g_engine->getSpriteObject(_savedPrimary.getHandle())->setVisible(false);

	if (_overlaySprite) {
		Point overlayPosition(_overlayRect.left, _overlayRect.top);

		_composedSprite.blitFrom(_overlaySprite, &overlayPosition, nullptr);
	}

	if (_text.size())
		_font->drawText(_composedSprite.getHandle(), &_textPos, 2, 27, _text.c_str(), (int32)_text.size(), nullptr, nullptr);

	Rect shifted;

	_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

	Point secondaryPosition(shifted.left, shifted.top);
	Point primaryPosition(_boxRect.left, _boxRect.top);

	g_engine->blitSprite(g_engine->getSecondarySprite(), _composedSprite.getHandle(), &secondaryPosition, nullptr, nullptr);
	g_engine->blitSprite(g_engine->getPrimarySprite(), _composedSprite.getHandle(), &primaryPosition, nullptr, nullptr);
}

void GScreenBox::hide() {
	if (_savedSecondary.getHandle() && _savedPrimary.getHandle()) {
		Rect shifted;

		_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

		Point secondaryPosition(shifted.left, shifted.top);
		Point primaryPosition(_boxRect.left, _boxRect.top);

		g_engine->blitSprite(g_engine->getSecondarySprite(), _savedSecondary.getHandle(), &secondaryPosition, nullptr, nullptr);
		g_engine->blitSprite(g_engine->getPrimarySprite(), _savedPrimary.getHandle(), &primaryPosition, nullptr, nullptr);
	} else {
		warning("GScreenBox::hide(): the box is not shown");
	}

	g_engine->setRedrawFrames(3);
	g_engine->flushInputMessages();
	_composedSprite.release();
	_savedSecondary.release();
	_savedPrimary.release();
	delete _hideCursor;
	_hideCursor = nullptr;
}

void GScreenBox::setScreenState(bool state) {
	if (state) {
		if (_composedSprite.getHandle()) {
			Rect screenRect = g_engine->clientToScreenRect(&_boxRect);
			Point secondaryPosition(screenRect.left, screenRect.top);
			Point primaryPosition(_boxRect.left, _boxRect.top);

			g_engine->blitSprite(g_engine->getSecondarySprite(), _composedSprite.getHandle(), &secondaryPosition, nullptr, nullptr);
			g_engine->blitSprite(g_engine->getPrimarySprite(), _composedSprite.getHandle(), &primaryPosition, nullptr, nullptr);
		}
	} else if (_savedSecondary.getHandle()) {
		Rect shifted;

		_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

		Point secondaryPosition(shifted.left, shifted.top);
		Point primaryPosition(_boxRect.left, _boxRect.top);

		g_engine->blitSprite(g_engine->getSecondarySprite(), _savedSecondary.getHandle(), &secondaryPosition, nullptr, nullptr);
		g_engine->blitSprite(g_engine->getPrimarySprite(), _savedPrimary.getHandle(), &primaryPosition, nullptr, nullptr);
	}
}

} // End of namespace Gk3
