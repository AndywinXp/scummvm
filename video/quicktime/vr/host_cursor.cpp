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

#include "video/quicktime/vr/host_cursor.h"

#include "graphics/cursorman.h"

namespace QuickTimeVr {

HostCursor::HostCursor() : _managed(true), _shown(false), _buttonHeld(false), _image(nullptr) {
}

HostCursor::~HostCursor() {
	restore();
}

void HostCursor::setManaged(bool managed) {
	if (!managed)
		restore();

	_managed = managed;
}

void HostCursor::show(const Graphics::Cursor *image) {
	if (!_managed)
		return;

	if (!image) {
		restore();
		return;
	}

	if (image == _image)
		return;

	// The palette goes on its own stack with the cursor, so that replacing the cursor later
	// replaces ours and never the one of the host
	if (!_shown) {
		CursorMan.pushCursor(image->getSurface(), image->getWidth(), image->getHeight(), image->getHotspotX(), image->getHotspotY(),
		                     image->getKeyColor(), nullptr, image->getMask());
		CursorMan.pushCursorPalette(image->getPalette(), image->getPaletteStartIndex(), image->getPaletteCount());
		_shown = true;
	}

	CursorMan.replaceCursor(image);
	_image = image;
}

void HostCursor::restore() {
	if (_shown) {
		CursorMan.popCursorPalette();
		CursorMan.popCursor();
	}

	_shown = false;
	_image = nullptr;
}

void HostCursor::trackPointer(Player &player, const Common::Event &event, bool inside) {
	if (event.type == Common::EVENT_LBUTTONDOWN)
		_buttonHeld = true;
	else if (event.type == Common::EVENT_LBUTTONUP)
		_buttonHeld = false;
	else if (event.type == Common::EVENT_MOUSEMOVE && !inside && !_buttonHeld)
		player.pointerLeft();
}

} // End of namespace QuickTimeVr
