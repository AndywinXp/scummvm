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

#include "video/quicktime/modern/vr_controller.h"

#include "common/keyboard.h"
#include "common/util.h"

#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/vr_support.h"

namespace QuickTimeModern {

namespace {

// The width of the bar of a movie that has no picture
const int kEmptyBarWidth = 160;

// The modifier keys that the player asks the host about
const int kModifierKeys = Common::KBD_SHIFT | Common::KBD_CTRL | Common::KBD_ALT | Common::KBD_META;

} // End of anonymous namespace

VrController::VrController(VrSupport &support) : _support(support), _visible(false), _keysSwitchedOn(false) {
}

void VrController::setVisible(bool visible) {
	_visible = visible;

	if (visible && !_keysSwitchedOn) {
		_keysSwitchedOn = true;
		_support.player()->setKeysEnabled(true);
	}
}

Common::Rect VrController::barRect() const {
	if (!_visible)
		return Common::Rect();

	// The bar of the player is the strip under its view; the picture of the movie has it under its
	// box
	const Common::Rect strip = _support.player()->barRect();
	if (strip.isEmpty())
		return Common::Rect();

	const Common::Rect box = _support.movie().box();
	return Common::Rect(0, box.height(), MIN<int>(strip.width(), MAX<int>(box.width(), 1)), box.height() + strip.height());
}

int VrController::extraHeight() const {
	return _support.player()->barRect().height();
}

int VrController::widthWithoutPicture() const {
	return kEmptyBarWidth;
}

bool VrController::needsDraw() const {
	return _visible && _support.player()->barNeedsDraw();
}

void VrController::drawBar(Graphics::ManagedSurface &surface) {
	const Common::Rect area = barRect();
	if (!area.isEmpty())
		_support.player()->drawBar(surface, area);
}

bool VrController::handleEvent(const Common::Event &event) {
	Common::Event mapped = event;

	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
	case Common::EVENT_LBUTTONDOWN:
	case Common::EVENT_LBUTTONUP:
		mapped.mouse = _support.toView(event.mouse);
		break;
	case Common::EVENT_KEYDOWN:
	case Common::EVENT_KEYUP:
		_support.setModifiers(event.kbd.flags & kModifierKeys);
		break;
	default:
		break;
	}

	return _support.player()->handleEvent(mapped);
}

void VrController::idle() {
	if (_support.movie().settling())
		return;

	_support.player()->idle();
}

} // End of namespace QuickTimeModern
