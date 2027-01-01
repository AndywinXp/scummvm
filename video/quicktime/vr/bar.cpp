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

#include "video/quicktime/vr/bar.h"

#include "common/keyboard.h"
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/vr/bar_art.h"

namespace QuickTimeVr {

namespace {

// The texts of the bar are two lists of strings of the resources: the names of the buttons, and the
// same with the keys that do the same
const uint16 kHelpTexts = 45537;
const uint16 kHelpTextsWithKeys = 45538;

// The messages for a movie that cannot be shown
const uint16 kStatusTexts = 45539;

// A second click on a button within this time and a few pixels of the first one is a double click
const uint32 kDoubleClickTicks = 32;
const int kDoubleClickDistance = 3;

// How far from the slider of the volume the pointer may be before the volume goes back to what it
// was
const int kVolumeReach = 15;

// The numbers of the slider of the volume: the size of its window, and the height of the thumb that
// the position of the thumb is worked out from and how far it moves. The 4.1.2 slider is made of
// the pictures of the colour display, which are narrower.
struct SliderNumbers {
	int width;
	int height;
	int thumbHeight;
	int span;
};

SliderNumbers sliderNumbers(QuickTime::Version version) {
	SliderNumbers numbers = {17, 73, 10, 57};

	if (version >= QuickTime::kVersion5_02) {
		numbers.width = 15;
		numbers.height = 71;
		numbers.thumbHeight = 14;
		numbers.span = 47;
	} else if (version >= QuickTime::kVersion4_12) {
		numbers.width = 14;
		numbers.thumbHeight = 12;
		numbers.span = 53;
	}

	return numbers;
}

void readStrings(Common::SeekableReadStream *stream, Common::Array<Common::String> &strings) {
	if (!stream)
		return;

	const uint count = stream->readUint16BE();

	for (uint i = 0; i < count && !stream->eos(); i++) {
		const uint length = stream->readByte();
		Common::String text;

		for (uint j = 0; j < length && !stream->eos(); j++)
			text += (char)stream->readByte();

		strings.push_back(text);
	}
}

}

int volumeAfterKey(int volume, bool up, int modifiers, int step) {
	int limit = 256;

	if (!up)
		step = -step;

	if ((modifiers & Common::KBD_ALT) != 0)
		step *= 64;

	if ((modifiers & Common::KBD_SHIFT) != 0)
		limit *= 3;

	volume += step;

	if (volume < 0)
		return 0;

	return MIN(volume, limit);
}

void loadStatusTexts(const QuickTime::ResourcePack &resources, QuickTime::Version version, Common::Array<Common::String> &texts) {
	Common::ScopedPtr<Common::SeekableReadStream> stream(resources.loadData(version, "STR#", kStatusTexts));

	readStrings(stream.get(), texts);
}

BarLook::BarLook() : width(0), volumeLevel(0), dimmed(false) {
	for (int i = 0; i < kBarPartCount; i++)
		state[i] = 0;
}

bool BarLook::operator==(const BarLook &other) const {
	if (width != other.width || volumeLevel != other.volumeLevel || dimmed != other.dimmed || text != other.text)
		return false;

	for (int i = 0; i < kBarPartCount; i++) {
		if (state[i] != other.state[i])
			return false;
	}

	return true;
}

Bar::Bar(QuickTime::Version version, BarHost &host, const QuickTime::ResourcePack &resources)
	: _version(version), _host(host), _art(new BarArt(version, resources)), _width(kBarDefaultWidth), _flags(1), _extendedFlags(0), _sizeBox(false),
	  _textDimmed(false), _overBar(false), _hovered(kBarNone), _longClickPending(false), _releasedInside(false), _lastClickWhen(0), _lastClickPart(kBarNone),
	  _pressModifiers(0), _volumeTracking(false), _volumeMax(256), _volumeAtDown(0), _volumeApplied(0), _volumeLocalY(0), _volumePressY(0),
	  _volumeSeenInside(false), _volumeFirst(false), _sizeBoxDragging(false), _sizeBoxModifiers(0), _drawnKnown(false) {
	for (int i = 0; i < kBarPartCount; i++)
		_buttonDown[i] = false;

	if (!_art->valid())
		_art.reset();
	else
		loadTexts(resources);
}

Bar::~Bar() {
}

bool Bar::valid() const {
	return _art.get() != nullptr;
}

void Bar::loadTexts(const QuickTime::ResourcePack &resources) {
	const QuickTime::Version release = _version;
	Common::ScopedPtr<Common::SeekableReadStream> help(resources.loadData(release, "STR#", kHelpTexts));
	Common::ScopedPtr<Common::SeekableReadStream> withKeys(resources.loadData(release, "STR#", kHelpTextsWithKeys));

	readStrings(help.get(), _help);
	readStrings(withKeys.get(), _helpWithKeys);
}

void Bar::setWidth(int width) {
	_width = MAX(width, 0);
}

void Bar::setFlags(uint32 flags) {
	if ((int32)flags < 0)
		_extendedFlags = flags;
	else
		_flags = flags;
}

void Bar::setSizeBox(bool shown) {
	_sizeBox = shown;
}

BarRects Bar::layout(int width) const {
	BarRects rects;
	int remaining = width - 1;

	const uint8 sideShift = _version >= QuickTime::kVersion5_02 ? 16 : 15;
	const uint8 helpMinimum = _version >= QuickTime::kVersion4_12 ? 15 : 16;
	const uint8 zoomMinimum = _version >= QuickTime::kVersion4_12 ? 32 : 34;
	const uint8 buttonPitch = _version == QuickTime::kVersion4_12 ? 15 : 16;
	const uint8 buttonMinimum = _version >= QuickTime::kVersion4_12 ? 16 : 17;
	const uint8 sideWidth = _version >= QuickTime::kVersion5_02 ? 17 : 16;

	// The buttons that the width allows are chosen from the right end first, as the original does;
	// the ones at the left are placed in order
	if (_sizeBox)
		remaining -= sideShift;

	const bool help = remaining >= helpMinimum && (_flags & kBarFlagHelp) != 0;

	if (help)
		remaining -= sideShift;

	const bool zoom = remaining >= zoomMinimum && (_flags & kBarFlagNoZoom) == 0;

	if (zoom)
		remaining -= 2 * buttonPitch;

	const bool translate = remaining >= buttonMinimum && (_flags & kBarFlagNoTranslate) == 0;

	if (translate)
		remaining -= buttonPitch;

	const bool wantsVolume = (_flags & kBarFlagNoVolume) == 0 && (_host.hasSound() || (_extendedFlags & kBarExtendedVolume) != 0);
	const bool volume = remaining >= buttonMinimum && wantsVolume;

	if (volume)
		remaining -= buttonPitch;

	const bool back = remaining >= buttonMinimum && (_flags & kBarFlagNoBack) == 0;

	if (back)
		remaining -= buttonPitch;

	const bool hotSpots = remaining >= buttonMinimum && (_flags & kBarFlagNoHotSpots) == 0;

	int left = 0;
	int right = width;

	if (_sizeBox) {
		rects.part[kBarSizeBox] = Common::Rect(right - sideWidth, 0, right, kBarHeight);
		right -= sideShift;
	}

	if (help) {
		rects.part[kBarHelp] = Common::Rect(right - sideWidth, 0, right, kBarHeight);
		right -= sideShift;
	}

	const bool shown[] = {volume, back, zoom, zoom, hotSpots, translate};

	for (int part = kBarVolume; part <= kBarTranslate; part++) {
		if (!shown[part])
			continue;

		rects.part[part] = Common::Rect(left, 0, left + buttonPitch + 1, kBarHeight);
		left += buttonPitch;
	}

	rects.part[kBarStatus] = Common::Rect(left, 0, right, kBarHeight);
	return rects;
}

bool Bar::contains(const Common::Point &point) const {
	return point.x >= 0 && point.x < _width && point.y >= 0 && point.y < kBarHeight;
}

int Bar::partAt(const Common::Point &point) const {
	const BarRects rects = layout(_width);

	// Where two buttons overlap by a pixel the first one has it
	for (int part = kBarVolume; part <= kBarStatus; part++) {
		if (rects.part[part].width() > 0 && rects.part[part].contains(point))
			return part;
	}

	return kBarNone;
}

bool Bar::partEnabled(int part) const {
	switch (part) {
	case kBarBack:
		return _host.canGoBack();
	case kBarZoomOut:
	case kBarZoomIn:
		return _host.canZoom();
	case kBarHotSpots:
		return _host.hotSpotsAvailable();
	case kBarTranslate:
		return _host.canTranslate();
	default:
		break;
	}

	return true;
}

// The row of the sheet of a button: not available, ready, or pressed; a button that is ready looks
// pressed while the mouse holds it
int Bar::stateOf(int part) const {
	int state = 2;

	switch (part) {
	case kBarHotSpots:
		state = !_host.hotSpotsAvailable() ? 1 : (_host.hotSpotsShown() ? 3 : 2);
		break;
	case kBarTranslate:
		state = !_host.canTranslate() ? 1 : (_host.translating() ? 3 : 2);
		break;
	default:
		state = partEnabled(part) ? 2 : 1;
		break;
	}

	if (state == 2 && _buttonDown[part])
		state = 3;

	return state;
}

Common::String Bar::helpText(int part) const {
	const Common::Array<Common::String> &texts = _host.keysEnabled() ? _helpWithKeys : _help;

	// The text of a part is the one with its number in the list of the first release, which counts
	// from 1
	return part >= 0 && (uint)part < texts.size() ? texts[part] : Common::String();
}

void Bar::setStatus(const Common::String &text, bool dimmed) {
	_text = text;
	_textDimmed = dimmed;
	_host.statusChanged(text);
}

void Bar::setStatusText(const Common::String &text, bool dimmed) {
	setStatus(text, dimmed);
}

BarLook Bar::lookFor(int width) const {
	BarLook look;
	const BarRects rects = layout(width);

	look.width = width;

	for (int part = kBarVolume; part < kBarStatus; part++) {
		if (rects.part[part].width() > 0)
			look.state[part] = (int8)stateOf(part);
	}

	const int volume = _host.volume();

	look.volumeLevel = volume <= 0 ? 3 : (volume <= 80 ? 2 : (volume <= 200 ? 1 : 0));
	look.text = _text;
	look.dimmed = !_text.empty() && _textDimmed;
	return look;
}

bool Bar::needsDraw() const {
	return !_drawnKnown || look() != _drawn;
}

void Bar::draw(Graphics::ManagedSurface &surface, const Common::Rect &area) {
	if (!_art)
		return;

	// The width that is drawn is the one of the place that the bar is given
	const BarLook current = lookFor(area.width());

	_art->draw(surface, area, layout(area.width()), current);
	_drawn = current;
	_drawnKnown = true;
}

void Bar::enter() {
	_overBar = true;
	_hovered = kBarNone;
	_host.showArrow();
}

void Bar::hover(const Common::Point &point) {
	if (!_overBar)
		enter();

	int part = partAt(point);

	if ((_flags & kBarFlagNoHelpText) != 0)
		part = kBarNone;

	if (part == _hovered)
		return;

	if (part == kBarNone)
		setStatus(Common::String(), false);
	else
		setStatus(helpText(part), !partEnabled(part));

	_hovered = part;
}

void Bar::leave() {
	if (!_overBar)
		return;

	if ((_flags & kBarFlagNoHelpText) == 0)
		setStatus(Common::String(), false);

	_overBar = false;
}

void Bar::beginPress(int part, HeldAction action, const Common::Point &point) {
	_held = Held();
	_held.part = part;
	_held.action = action;

	if (action == kHeldMute)
		_held.volume = _host.volume();

	trackPress(point);
}

// While a button is held, the action of pressing it is done when the pointer is over it and undone
// when it leaves; the button looks pressed meanwhile
void Bar::trackPress(const Common::Point &point) {
	if (_held.part == kBarNone)
		return;

	const BarRects rects = layout(_width);
	const bool inside = rects.part[_held.part].contains(point);

	if (inside != _held.pointerInside) {
		_held.drawnDown = !_held.drawnDown;
		_buttonDown[_held.part] = _held.drawnDown;
	}

	if (inside && !_held.pointerInside)
		pressDown();
	else if (!inside && _held.pointerInside)
		pressUp();

	_held.pointerInside = inside;
}

bool Bar::endPress(const Common::Point &point) {
	bool inside = false;

	if (_held.part != kBarNone) {
		const BarRects rects = layout(_width);

		inside = rects.part[_held.part].contains(point);
		_buttonDown[_held.part] = false;
		_held.part = kBarNone;
	}

	return inside;
}

void Bar::pressDown() {
	switch (_held.action) {
	case kHeldZoomOut:
		_host.holdZoom(kBarZoomingOut);
		break;
	case kHeldZoomIn:
		_host.holdZoom(kBarZoomingIn);
		break;
	case kHeldHotSpots:
		_host.showHotSpots(true, (_pressModifiers & Common::KBD_ALT) == 0);
		break;
	case kHeldMute:
		_host.setVolume(-_held.volume);
		break;
	default:
		break;
	}
}

void Bar::pressUp() {
	switch (_held.action) {
	case kHeldZoomOut:
	case kHeldZoomIn:
		_host.holdZoom(kBarZoomNone);
		break;
	case kHeldHotSpots:
		_host.showHotSpots(false, false);
		break;
	case kHeldMute:
		_host.setVolume(_held.volume);
		break;
	default:
		break;
	}
}

// What a click does when its time is over: a button that goes back does it when it is let go over
// itself, and zooming stops
void Bar::finishLongClick() {
	_longClickPending = false;

	switch (_lastClickPart) {
	case kBarBack:
		if (_releasedInside)
			_host.goBack();

		break;
	case kBarZoomOut:
	case kBarZoomIn:
		_host.holdZoom(kBarZoomNone);
		break;
	case kBarHotSpots:
		if (_version < QuickTime::kVersion5_02 && _host.hotSpotsAvailable())
			_host.showHotSpots(false, false);

		break;
	default:
		break;
	}
}

// The button that shows the hot spots shows them while it is held and a double click time longer,
// and a double click keeps them shown until the next click. In the newest release a click just
// switches them.
void Bar::pressHotSpots(bool sameClick, const Common::Point &point) {
	const bool always = (_pressModifiers & Common::KBD_ALT) == 0;

	if (_version >= QuickTime::kVersion5_02) {
		_host.showHotSpots(!_host.hotSpotsShown(), always);
		return;
	}

	if (sameClick) {
		_host.showHotSpots(true, always);
		_lastClickPart = kBarNone;
	} else if (_host.hotSpotsShown()) {
		_host.showHotSpots(false, false);
		_lastClickPart = kBarNone;
	} else {
		beginPress(kBarHotSpots, kHeldHotSpots, point);
		_longClickPending = true;
	}
}

// The volume slider is set up so that its thumb is under the pointer for the volume that the movie
// has, and the volume follows the pointer over it
void Bar::startVolume(const Common::Point &point) {
	if ((_pressModifiers & Common::KBD_ALT) != 0) {
		// With the option key the speaker is a switch that mutes: the volume goes to its opposite
		// while it is held
		beginPress(kBarVolume, kHeldMute, point);
		return;
	}

	const int volume = _host.volume();

	_volumeTracking = true;
	_buttonDown[kBarVolume] = true;
	_volumeMax = (_pressModifiers & Common::KBD_SHIFT) != 0 ? 768 : 256;
	_volumeAtDown = volume < 0 ? 0 : volume;

	if (_volumeAtDown > _volumeMax)
		_volumeAtDown = _volumeMax - 1;

	_volumeApplied = _volumeAtDown;
	_volumeSeenInside = false;
	_volumeFirst = true;
	_volumePressY = point.y;

	const SliderNumbers slider = sliderNumbers(_version);
	_volumeLocalY = slider.thumbHeight + slider.span - slider.span * _volumeAtDown / _volumeMax;

	if (!_popupBounds.isEmpty()) {
		const int room = _popupBounds.height();
		const int wanted = _volumePressY - _volumeLocalY;
		const int top = slider.height <= room ? CLIP<int>(wanted, _popupBounds.top, _popupBounds.bottom - slider.height) : _popupBounds.top;
		_volumeLocalY = _volumePressY - top;
	}

	trackVolume(point);
}

bool Bar::popup(BarPopup &popup) const {
	if (!_volumeTracking)
		return false;

	const SliderNumbers slider = sliderNumbers(_version);
	const int top = _volumePressY - _volumeLocalY;

	popup.window = Common::Rect(0, top, slider.width, top + slider.height);
	popup.placeLeft = layout(_width).part[kBarVolume].left - slider.width - 1;
	popup.thumbHeight = slider.thumbHeight;
	popup.span = slider.span;
	popup.volume = CLIP(_volumeApplied, 0, _volumeMax);
	popup.maxVolume = _volumeMax;
	return true;
}

void Bar::trackVolume(const Common::Point &point) {
	// The slider is at the left edge, as wide as its picture, and it reaches further to the right
	// once the pointer has been over it
	const SliderNumbers slider = sliderNumbers(_version);
	const int localY = _volumeLocalY + point.y - _volumePressY;
	const int right = slider.width + (_volumeSeenInside ? kVolumeReach : 0);
	int volume = _volumeAtDown;

	if (point.x >= -kVolumeReach && point.x < right && localY >= -kVolumeReach && localY < slider.height + kVolumeReach) {
		_volumeSeenInside = true;
		volume = CLIP(_volumeMax + _volumeMax * (slider.thumbHeight - localY) / slider.span, 0, _volumeMax);
	}

	// The first look at the pointer only notes where it is; the volume of the movie changes when it
	// differs from the last one that was seen
	if (volume != _volumeApplied || _volumeFirst) {
		if (!_volumeFirst)
			_host.setVolume(volume);

		_volumeApplied = volume;
		_volumeFirst = false;
	}
}

void Bar::startSizeBox(const Common::Point &point) {
	_sizeBoxDragging = true;
	_sizeBoxPress = point;
	_sizeBoxLast = point;
	_sizeBoxModifiers = _pressModifiers;
	_host.sizeBoxDragged(Common::Point(0, 0), _pressModifiers);
}

bool Bar::mouseDown(const Common::Point &point) {
	if (!contains(point))
		return false;

	const uint32 when = _host.ticks();
	const int part = partAt(point);
	const bool sameClick = _longClickPending && ABS(_lastClickPoint.x - point.x) <= kDoubleClickDistance &&
		ABS(_lastClickPoint.y - point.y) <= kDoubleClickDistance && _lastClickPart == part && when - _lastClickWhen <= kDoubleClickTicks;

	if (_longClickPending && !sameClick)
		finishLongClick();

	_longClickPending = false;
	_lastClickPoint = point;
	_lastClickWhen = when;
	_lastClickPart = part;
	_pressModifiers = _host.modifiers();

	switch (part) {
	case kBarVolume:
		startVolume(point);
		break;
	case kBarBack:
		if (_host.canGoBack())
			beginPress(kBarBack, kHeldBack, point);

		break;
	case kBarZoomOut:
		if (_host.canZoom())
			beginPress(kBarZoomOut, kHeldZoomOut, point);

		break;
	case kBarZoomIn:
		if (_host.canZoom())
			beginPress(kBarZoomIn, kHeldZoomIn, point);

		break;
	case kBarHotSpots:
		if (_host.hotSpotsAvailable())
			pressHotSpots(sameClick, point);

		break;
	case kBarTranslate:
		if (_host.canTranslate())
			_host.setTranslating(!_host.translating());

		break;
	case kBarHelp:
		_host.helpPressed();
		break;
	case kBarSizeBox:
		startSizeBox(point);
		break;
	default:
		break;
	}

	return true;
}

void Bar::stillDown(const Common::Point &point) {
	if (contains(point))
		_host.showArrow();

	if (_volumeTracking)
		trackVolume(point);
	else if (_sizeBoxDragging) {
		const int modifiers = _host.modifiers();

		if (point != _sizeBoxLast || modifiers != _sizeBoxModifiers) {
			_sizeBoxLast = point;
			_sizeBoxModifiers = modifiers;
			_host.sizeBoxDragged(Common::Point(point.x - _sizeBoxPress.x, point.y - _sizeBoxPress.y), modifiers);
		}
	} else {
		trackPress(point);
	}
}

void Bar::mouseUp(const Common::Point &point) {
	if (_volumeTracking) {
		_volumeTracking = false;
		_buttonDown[kBarVolume] = false;
	}

	_sizeBoxDragging = false;
	_releasedInside = endPress(point);

	// A click that waits for a second one is not over yet
	if (!_longClickPending || kDoubleClickTicks + _lastClickWhen <= _host.ticks())
		finishLongClick();
}

void Bar::idle() {
	if (_longClickPending && _held.part == kBarNone && kDoubleClickTicks + _lastClickWhen < _host.ticks())
		finishLongClick();
}

} // End of namespace QuickTimeVr
