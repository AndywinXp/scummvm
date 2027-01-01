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

#include "video/quicktime/modern/controller_bar.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/vr_support.h"
#include "video/quicktime/modern/wired_events.h"

namespace QuickTimeModern {

namespace {

// The width of the bar of a movie that has no picture
const int kEmptyBarWidth = 160;

// The modifier keys that the player asks the host about
const int kModifierKeys = Common::KBD_SHIFT | Common::KBD_CTRL | Common::KBD_ALT | Common::KBD_META;

} // End of anonymous namespace

VrController::VrController(VrSupport &support) : _support(support), _visible(false), _keysSwitchedOn(false), _popupInSurface(true), _popupDrawn(false) {
}

void VrController::setVisible(bool visible) {
	_visible = visible;
	if (visible)
		_support.attach();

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
	if (!_visible)
		return false;

	QuickTimeVr::BarPopup popup;
	const bool up = _support.player()->barPopup(popup);

	return _support.player()->barNeedsDraw() || up != _popupDrawn || (up && popup != _popupLook);
}

Common::Rect VrController::popupWindow(const QuickTimeVr::BarPopup &popup) const {
	// In the picture the window is where the bar keeps it; otherwise it is the window of the
	// original
	const Common::Rect bar = barRect();
	Common::Rect window = popup.window;
	if (!_popupInSurface)
		window.moveTo(popup.placeLeft, window.top);

	window.translate(bar.left, bar.top);
	return window;
}

Common::Rect VrController::popupArea(const QuickTimeVr::BarPopup &popup) const {
	const Common::Rect bar = barRect();
	Common::Rect area = popupWindow(popup);
	area.clip(Common::Rect(bar.left, 0, bar.right, bar.bottom));
	return area;
}

ControllerBar &VrController::popupArt() {
	if (!_popupArt) {
		const ModernRuntime &runtime = _support.movie().runtime();
		_popupArt.reset(new ControllerBar(runtime.version(), runtime.options().resources));
	}

	return *_popupArt;
}

void VrController::drawBar(Graphics::ManagedSurface &surface) {
	const Common::Rect area = barRect();
	if (area.isEmpty())
		return;

	_support.player()->drawBar(surface, area);

	QuickTimeVr::BarPopup popup;
	_popupDrawn = _support.player()->barPopup(popup);
	if (!_popupDrawn)
		return;

	_popupLook = popup;
	if (!_popupInSurface)
		return;

	_popupCovered = popupArea(popup);
	popupArt().drawPopup(surface, popupWindow(popup).origin(), Common::Rect(area.left, 0, area.right, area.bottom), popupMetrics(popup), popup.volume,
		popup.maxVolume);
}

ControllerPopup VrController::popupMetrics(const QuickTimeVr::BarPopup &popup) const {
	ControllerPopup slider;
	slider.width = popup.window.width();
	slider.height = popup.window.height();
	slider.thumbHeight = popup.thumbHeight;
	slider.span = popup.span;
	slider.markReach = 2;
	slider.gap = 1;
	return slider;
}

bool VrController::popupImage(QuickTime::PopupImage &image) {
	QuickTimeVr::BarPopup popup;
	if (!_visible || !_support.player()->barPopup(popup))
		return false;

	image.rect = popupWindow(popup);
	const int width = image.rect.width();
	const int height = image.rect.height();
	Graphics::ManagedSurface slider(width, height, Graphics::PixelFormat::createFormatRGBA32());
	popupArt().drawPopup(slider, Common::Point(0, 0), Common::Rect(width, height), popupMetrics(popup), popup.volume, popup.maxVolume);

	image.pixels.resize(width * height);
	for (int y = 0; y < height; y++)
		memcpy(&image.pixels[y * width], slider.getBasePtr(0, y), width * sizeof(uint32));

	return true;
}

void VrController::checkPopup() {
	QuickTimeVr::BarPopup popup;
	if (_popupDrawn && !_support.player()->barPopup(popup)) {
		if (_popupInSurface)
			redrawArea(_support.movie(), _popupCovered);

		_popupDrawn = false;
	}
}

bool VrController::handleEvent(const Common::Event &event) {
	Common::Event mapped = event;
	_support.attach();

	// The slider that is drawn into the picture is kept inside it
	const Common::Rect bar = barRect();
	_support.player()->setBarPopupBounds(_popupInSurface ? Common::Rect(-bar.left, -bar.top, bar.right - bar.left, bar.bottom - bar.top) : Common::Rect());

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

	const bool handled = _support.player()->handleEvent(mapped);
	_support.trackPointer(mapped, handled);
	checkPopup();
	return handled;
}

void VrController::idle() {
	wiredPointerIdle(_support.movie());

	if (_support.movie().settling() || !_support.attached())
		return;

	_support.applyHeldFrame();
	_support.player()->idle();
	_support.updateHeldView();
	checkPopup();
}

} // End of namespace QuickTimeModern
