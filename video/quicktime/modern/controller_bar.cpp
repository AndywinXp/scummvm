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

#include "video/quicktime/modern/controller_bar.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

enum SheetFrame {
	kFrameSpeakerLoud = 0,
	kFrameSpeakerMedium = 1,
	kFrameSpeakerLow = 2,
	kFrameSpeakerMuted = 3,
	kFrameSpeakerInactive = 4,
	kFrameSpeakerDead = 5,
	kFramePlay = 6,
	kFramePlayInactive = 7,
	kFramePause = 8,
	kFramePauseInactive = 9,
	kFrameStepBack = 10,
	kFrameStepBackInactive = 11,
	kFrameStepForward = 12,
	kFrameStepForwardInactive = 13,
	kFrameSizeBox = 14,
	kFrameTrackLeft = 15,
	kFrameTrackRight = 16,
	kFrameThumb = 17,
	kFrameThumbPressed = 18,
	kFrameThumbEditing = 19,
	kFrameThumbEditingPressed = 20,
	kFrameCustom = 23,
	kFrameCustomInactive = 24
};

const int kFrameSize = 16;
const uint32 kDefaultFace = 0xC0C0C0;
const uint32 kDefaultText = 0x000000;

// value * multiplier / divisor with a 64 bit product, the quotient rounded half up on the
// magnitudes
int32 mulDiv(int32 value, int32 multiplier, int32 divisor) {
	if (divisor == 0)
		return 0;

	const int64 product = (int64)value * multiplier;
	const uint64 magnitude = product < 0 ? (uint64)-product : (uint64)product;
	const uint64 divisorMagnitude = divisor < 0 ? (uint64)-(int64)divisor : (uint64)divisor;
	const int32 quotient = (int32)((magnitude + (divisorMagnitude >> 1)) / divisorMagnitude);
	return (product < 0) != (divisor < 0) ? -quotient : quotient;
}

// What is there plus the part of the way to the new value that the weight (1 to 254) gives, the
// step rounded down
int blend(int old, int value, int weight) {
	const int step = (value - old) * weight;
	return old + (step >= 0 ? step / 256 : -((-step + 255) / 256));
}

// How a part is drawn when the whole bar is: held down when the mouse button holds it
int lookOf(const ControllerBarState &state, int element) {
	return state.pressedElement == element ? ControllerRedrawList::kLookHeld : ControllerRedrawList::kLookNormal;
}

// A part narrower than the frame that is cut from it has no inside left
Common::Rect makeRect(int left, int top, int right, int bottom) {
	return Common::Rect(left, top, MAX(left, right), MAX(top, bottom));
}

} // End of anonymous namespace

ControllerLayout::ControllerLayout() : _narrowTrack(false) {
}

void ControllerLayout::place(const Common::Rect &bar, uint32 flags, bool showSound, bool sizeBox) {
	_bar = bar;
	_narrowTrack = false;

	for (int i = 0; i < kElementCount; i++)
		_elements[i] = Common::Rect();

	const int width = bar.width();
	const bool speaker = !(flags & kFlagSuppressSpeakerButton) && showSound;

	// A track needs room for the two caps of a button each; the size box takes one slot off the
	// buttons
	const bool track = (sizeBox ? 32 : 16) <= width - 32;
	int slots = (width - (track ? 32 : 0)) / kFrameSize;
	if (slots == 0)
		return;

	int right = bar.right;
	int left = bar.left;

	if (sizeBox) {
		slots--;
		int boxLeft = bar.right - kFrameSize;
		if (slots == 0 && !track)
			boxLeft = bar.left;

		_elements[kElementSizeBox] = makeRect(boxLeft, bar.top, bar.right, bar.bottom);
		right = bar.right - 15;
	}

	if (slots > 0) {
		bool keepSpeaker = speaker;
		int buttonWidth;

		if (track) {
			buttonWidth = kFrameSize;
		} else if (speaker) {
			if (slots < 2) {
				keepSpeaker = false;
				buttonWidth = right - bar.left + 1;
			} else {
				buttonWidth = (right - bar.left + 2) >> 1;
			}
		} else {
			buttonWidth = right - bar.left + 1;
		}

		if (flags & kFlagUseCustomButton) {
			slots--;
			_elements[kElementCustom] = makeRect(right - buttonWidth, bar.top, right, bar.bottom);
			right = _elements[kElementCustom].left + 1;
		}

		if (keepSpeaker) {
			slots--;
			_elements[kElementSpeaker] = makeRect(bar.left, bar.top, bar.left + buttonWidth, bar.bottom);
			left = _elements[kElementSpeaker].right - 1;
		}

		slots--;
		_elements[kElementPlay] = makeRect(left, bar.top, left + buttonWidth, bar.bottom);
		left = _elements[kElementPlay].right - 1;
	}

	if (slots >= 2 && !(flags & kFlagSuppressStepButtons)) {
		const int buttonWidth = (slots != 2 || track) ? kFrameSize : (right - left + 2) >> 1;

		_elements[kElementStepForward] = makeRect(right - buttonWidth, bar.top, right, bar.bottom);
		const int nextLeft = right - buttonWidth + 1;
		_elements[kElementStepBack] = makeRect(nextLeft - buttonWidth, bar.top, nextLeft, bar.bottom);
		right = _elements[kElementStepBack].left + 1;
	}

	if (track)
		_elements[kElementTrack] = makeRect(left, bar.top, right, bar.bottom);
}

void ControllerLayout::placeSlots(const Common::Rect &bar, uint32 flags, bool showSound, bool sizeBox) {
	_bar = bar;
	_narrowTrack = false;

	for (int i = 0; i < kElementCount; i++)
		_elements[i] = Common::Rect();

	// Every button takes a slot of 16 pixels and reaches one pixel into the next slot
	const int kButtonWidth = kFrameSize + 1;
	int slots = (bar.width() - 1) / kFrameSize;
	int left = bar.left;
	int right = bar.right;
	bool buttons = slots > 0;

	if (sizeBox) {
		_elements[kElementSizeBox] = makeRect(bar.right - kButtonWidth, bar.top, bar.right, bar.bottom);
		right = bar.right - kFrameSize;
		if (slots > 0) {
			slots--;
			buttons = slots > 0;
		}
	}

	if (buttons) {
		const bool custom = (flags & kFlagUseCustomButton) != 0;
		const bool speaker = !(flags & kFlagSuppressSpeakerButton) && showSound;

		if (speaker && slots >= (custom ? 1 : 0) + 2) {
			_elements[kElementSpeaker] = makeRect(bar.left, bar.top, bar.left + kButtonWidth, bar.bottom);
			left = bar.left + kFrameSize;
			slots--;
		}

		_elements[kElementPlay] = makeRect(left, bar.top, left + kButtonWidth, bar.bottom);
		left += kFrameSize;
		slots--;

		if (slots > 0 && custom) {
			_elements[kElementCustom] = makeRect(right - kButtonWidth, bar.top, right, bar.bottom);
			right -= kFrameSize;
			slots--;
		}
	}

	if (slots >= 2 && !(flags & kFlagSuppressStepButtons)) {
		_elements[kElementStepForward] = makeRect(right - kButtonWidth, bar.top, right, bar.bottom);
		right -= kFrameSize;
		_elements[kElementStepBack] = makeRect(right - kButtonWidth, bar.top, right, bar.bottom);
		right -= kFrameSize;
	}

	if (right - left > 0) {
		_elements[kElementTrack] = makeRect(left, bar.top, right, bar.bottom);
		_narrowTrack = right - left <= 2 * kFrameSize;
	}
}

int ControllerLayout::hitTest(const Common::Point &point) const {
	for (int i = 0; i < kElementCount; i++) {
		if (!_elements[i].isEmpty() && _elements[i].contains(point))
			return i;
	}

	return kElementNone;
}

namespace {

// value * multiplier / divisor with a 64 bit product, the quotient cut off toward zero
int32 mulDivTruncated(int32 value, int32 multiplier, int32 divisor) {
	if (divisor == 0)
		return (value < 0) != (multiplier < 0) ? INT32_MIN : INT32_MAX;

	return (int32)((int64)value * multiplier / divisor);
}

// The rates go from the limit backward to the limit forward; 5.02 reaches farther than the releases before it
QuickTime::Fixed shuttleLimit(Version version) {
	return version >= kVersion5_02 ? 0x30000 : 0x28000;
}

// The part of the slider at each end that the rates do not reach
int shuttleInset(Version version) {
	return version >= kVersion4_12 && version < kVersion5_02 ? 3 : 2;
}

// The pixels of a row of the ellipse that a rectangle holds, from left to right (right is not in it)
void ovalRow(int width, int height, int y, int &left, int &right) {
	const int row = 2 * y + 1 - height;
	const uint64 chord = squareRootWide((uint64)(height * height - row * row) << 16);
	const int wide = (int)((uint64)width * chord / height);
	left = (width * 256 - wide + 256) / 512;
	right = width - left;
	if (left > right)
		left = right = width / 2;
}

} // End of anonymous namespace

Common::Rect ControllerShuttle::area(Version version, const ControllerLayout &layout) {
	Common::Rect both = layout.element(kElementStepBack);
	both.extend(layout.element(kElementStepForward));

	// 5.02 spreads the slider over the whole of the buttons; the releases before it over what is inside their borders
	if (version >= kVersion5_02)
		return both;

	return makeRect(both.left + 1, both.top + 1, both.right - 1, both.bottom - 1);
}

Common::Rect ControllerShuttle::span(Version version, const Common::Rect &area) {
	if (version >= kVersion5_02)
		return makeRect(area.left + 6, area.top + 6, area.right - 6, area.bottom - 6);

	return area;
}

Fixed ControllerShuttle::rateAt(Version version, const Common::Rect &span, int x) {
	const int center = (span.right + span.left + 1) >> 1;
	const int negativeEdge = center - 2;
	const int positiveEdge = center + 2;
	const int inset = shuttleInset(version);
	const Fixed limit = shuttleLimit(version);

	if (negativeEdge <= x) {
		if (positiveEdge >= x)
			return 0;

		const Fixed rate = mulDivTruncated(x - positiveEdge, limit, span.right - positiveEdge - inset);
		return rate > limit ? limit : rate;
	}

	const Fixed rate = mulDivTruncated(x - negativeEdge, limit, negativeEdge - span.left - inset);
	return rate < -limit ? -limit : rate;
}

int ControllerShuttle::positionOf(Version version, const Common::Rect &span, Fixed rate) {
	int center = (span.right + span.left + 1) >> 1;
	const int inset = shuttleInset(version);
	const Fixed limit = shuttleLimit(version);

	if (rate < 0) {
		const int edge = center - 2;
		center = edge + mulDivTruncated(rate, edge - span.left - inset, limit);
	} else if (rate > 0) {
		const int edge = center + 2;
		center = edge + mulDivTruncated(rate, span.right - edge - inset, limit);
	}

	return center;
}

struct ControllerBar::Painter {
	Graphics::ManagedSurface &surface;
	Common::Point origin;   // Where the surface is in the coordinates of the layout.

	explicit Painter(Graphics::ManagedSurface &target) : surface(target) {}

	uint32 color(uint32 rgb) const { return surface.format.RGBToColor((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); }

	void paint(const Common::Rect &area, uint32 rgb) {
		Common::Rect clipped = area;
		clipped.clip(Common::Rect(surface.w, surface.h));
		if (clipped.isEmpty())
			return;

		// Surface::fillRect has no 24 bit case
		if (surface.format.bytesPerPixel != 3) {
			surface.fillRect(clipped, color(rgb));
			return;
		}

		const uint32 value = color(rgb);
		for (int y = clipped.top; y < clipped.bottom; y++) {
			for (int x = clipped.left; x < clipped.right; x++)
				surface.setPixel(x, y, value);
		}
	}

	void plot(int x, int y, uint32 rgb) {
		if (x >= 0 && y >= 0 && x < surface.w && y < surface.h)
			surface.setPixel(x, y, color(rgb));
	}
};

ControllerPopup ControllerPopup::forVersion(Version version) {
	ControllerPopup popup;

	if (version >= kVersion5_02) {
		popup.width = 15;
		popup.height = 71;
		popup.thumbHeight = 14;
		popup.span = 47;
		popup.markReach = 1;
		popup.gap = 1;
	} else {
		popup.width = 17;
		popup.height = 73;
		popup.thumbHeight = 10;
		popup.span = 57;
		popup.markReach = 2;
		popup.gap = 3;
	}

	return popup;
}

ControllerBar::ControllerBar(Version version, const ResourcePack *resources) : _version(version), _resources(resources),
		_faceColor(kDefaultFace), _textColor(kDefaultText), _sheet(nullptr), _trackPattern(nullptr), _image(nullptr), _popupBackground(nullptr),
		_popupThumb(nullptr) {
	memset(_sheetPalette, 0, sizeof(_sheetPalette));
	memset(_popupPalette, 0, sizeof(_popupPalette));

	if (_resources) {
		if (_version >= kVersion5_02) {
			loadImage();
		} else {
			loadSheet();
			loadPatterns();
			buildPalette();
		}

		loadPopup();
	}
}

ControllerBar::~ControllerBar() {
	if (_sheet) {
		_sheet->free();
		delete _sheet;
	}

	if (_trackPattern) {
		_trackPattern->free();
		delete _trackPattern;
	}

	if (_image) {
		_image->free();
		delete _image;
	}

	if (_popupBackground) {
		_popupBackground->free();
		delete _popupBackground;
	}

	if (_popupThumb) {
		_popupThumb->free();
		delete _popupThumb;
	}
}

void ControllerBar::setSystemColors(uint32 face, uint32 text) {
	_faceColor = face;
	_textColor = text;
	buildPalette();
}

void ControllerBar::loadSheet() {
	// The sheet with the 4 bit pictures; its colours are made when the colours of the system are
	// known
	byte palette[256 * 3];
	_sheet = _resources->loadSurface(_version, "mcpm", ResourcePack::kBitmap, 46356, palette);
	if (!_sheet) {
		warning("QuickTime: the picture of the controller buttons is not in the resource pack: the bar is plain");
		return;
	}

	// Without colours of the system the sheet keeps the ramp of greys that the pack holds
	memcpy(_sheetPalette, palette, sizeof(_sheetPalette));
}

void ControllerBar::loadImage() {
	_image = _resources->loadSurface(_version, "PICT", ResourcePack::kBitmap, 46353, nullptr);
	if (_image && _image->format.bytesPerPixel != 4) {
		_image->free();
		delete _image;
		_image = nullptr;
	}

	if (!_image)
		warning("QuickTime: the picture of the controller is not in the resource pack: the bar is plain");
}

void ControllerBar::loadPatterns() {
	byte palette[256 * 3];
	_trackPattern = _resources->loadSurface(_version, "ppat", ResourcePack::kBitmap, 46357, palette);
	if (!_trackPattern)
		warning("QuickTime: the pattern of the controller time track is not in the resource pack");
}

void ControllerBar::loadPopup() {
	// The pictures of the slider of the volume: before 5.02 a background and a thumb with sixteen
	// colours, then two pictures of 32 bits
	byte palette[256 * 3];
	if (_version >= kVersion5_02) {
		_popupBackground = _resources->loadSurface(_version, "PICT", ResourcePack::kBitmap, 46355, nullptr);
		_popupThumb = _resources->loadSurface(_version, "PICT", ResourcePack::kBitmap, 46354, nullptr);
	} else {
		_popupBackground = _resources->loadSurface(_version, "PICT", ResourcePack::kBitmap, 46356, palette);
		_popupThumb = _resources->loadSurface(_version, "PICT", ResourcePack::kBitmap, 46355, nullptr);
		memcpy(_popupPalette, palette, sizeof(_popupPalette));
	}

	const uint bytes = _version >= kVersion5_02 ? 4 : 1;
	if (_popupBackground && _popupThumb && _popupBackground->format.bytesPerPixel == bytes && _popupThumb->format.bytesPerPixel == bytes)
		return;

	warning("QuickTime: the pictures of the volume slider are not in the resource pack: the slider is plain");
	if (_popupBackground) {
		_popupBackground->free();
		delete _popupBackground;
		_popupBackground = nullptr;
	}

	if (_popupThumb) {
		_popupThumb->free();
		delete _popupThumb;
		_popupThumb = nullptr;
	}
}

void ControllerBar::buildPalette() {
	if (!_sheet || _version >= kVersion4_12)
		return;

	// The 16 entries are a white, four tints from the colour of the buttons towards white, ten
	// shades of it towards black and the colour of the text
	const uint32 face[3] = {((_faceColor >> 16) & 0xFF) * 257u, ((_faceColor >> 8) & 0xFF) * 257u, (_faceColor & 0xFF) * 257u};
	const uint32 text[3] = {((_textColor >> 16) & 0xFF) * 257u, ((_textColor >> 8) & 0xFF) * 257u, (_textColor & 0xFF) * 257u};

	_sheetPalette[0] = _sheetPalette[1] = _sheetPalette[2] = 0xFF;
	for (int channel = 0; channel < 3; channel++) {
		int32 tint = (int32)face[channel] + 3 * 0xFFFF;
		for (int entry = 1; entry <= 4; entry++) {
			_sheetPalette[entry * 3 + channel] = (byte)(((uint16)(tint >> 2)) >> 8);
			tint += (int32)face[channel] - 0xFFFF;
		}

		uint32 shade = 10u * face[channel];
		for (int entry = 5; entry <= 14; entry++) {
			_sheetPalette[entry * 3 + channel] = (byte)(((uint16)(shade / 11)) >> 8);
			shade -= face[channel];
		}

		_sheetPalette[15 * 3 + channel] = (byte)(text[channel] >> 8);
	}
}

int ControllerBar::thumbPosition(const ControllerLayout &layout, TimeValue movieTime, TimeValue duration) const {
	const Common::Rect &track = layout.element(kElementTrack);
	const uint8 thumbInset = _version >= kVersion4_12 ? 2 : 1;
	const uint8 thumbWidth = _version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10);

	const int span = track.width() - 2 * thumbInset - thumbWidth;
	const int offset = duration != 0 ? mulDiv(movieTime, span, duration) : 0;
	return track.left + thumbInset + offset;
}

Common::Rect ControllerBar::thumbRect(const ControllerLayout &layout, TimeValue movieTime, TimeValue duration) const {
	const Common::Rect &track = layout.element(kElementTrack);
	if (track.isEmpty())
		return Common::Rect();

	const int left = thumbPosition(layout, movieTime, duration);
	return makeRect(left, track.top, left + (_version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10)), track.bottom);
}

TimeValue ControllerBar::positionToTime(const ControllerLayout &layout, int x, TimeValue duration) const {
	const Common::Rect &track = layout.element(kElementTrack);
	const int offset = x - track.left - (_version >= kVersion4_12 ? 2 : 0);
	if (duration <= 0 || offset <= 0)
		return 0;

	const int span = track.width() - (_version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10)) - (_version >= kVersion4_12 ? 4 : 0);
	TimeValue result = mulDiv(offset, duration, span);
	return MIN(result, duration);
}

void ControllerBar::draw(Graphics::ManagedSurface &surface, const ControllerLayout &layout, const ControllerBarState &state) const {
	Painter painter(surface);

	if (_version >= kVersion5_02) {
		if (_image)
			drawImageBar(surface, layout, state);
		else
			drawPlain(painter, layout, state);
	} else if (_sheet) {
		drawSheet(painter, layout, state);
	} else {
		drawPlain(painter, layout, state);
	}

	if (state.popup)
		drawPopup(surface, state.popupOrigin, state.popupClip, state.popupVolume, state.popupMaxVolume);
}

void ControllerBar::drawPopup(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, int volume, int maxVolume) const {
	drawPopup(surface, origin, clip, ControllerPopup::forVersion(_version), volume, maxVolume);
}

void ControllerBar::drawPopup(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, const ControllerPopup &popup,
		int volume, int maxVolume) const {
	if (surface.format.bytesPerPixel < 2)
		return;

	if (!_popupBackground || !_popupThumb) {
		drawPopupPlain(surface, origin, clip, popup, volume, maxVolume);
		return;
	}

	// The slider is put together in 32 bits, as the original draws it in a picture of its own, and
	// then goes to the surface
	const Common::Rect area(0, 0, popup.width, popup.height);
	Graphics::ManagedSurface work(popup.width, popup.height, Graphics::PixelFormat::createFormatRGBA32());
	Graphics::Surface *target = work.surfacePtr();

	TransferOptions options;
	options.path = kPathCopyBits;
	const byte *colors = _version == kVersion3_0 ? _sheetPalette : _popupPalette;
	const bool indexed = _version < kVersion5_02;

	// A background of another width than the window is stretched over it
	const Common::Rect background(0, 0, _popupBackground->w, _popupBackground->h);
	if (indexed)
		transferRect(TransferSource(*_popupBackground, 4, colors, 16), background, TransferTarget(*target), area, options, _version);
	else
		transferRect(TransferSource(*_popupBackground), background, TransferTarget(*target), area, options, _version);

	// Held with the shift key the slider reaches 768: short marks at its thirds show where the 256
	// steps are
	if (maxVolume > 256) {
		const uint32 black = work.format.RGBToColor(0, 0, 0);

		for (int third = 1; third <= 2; third++) {
			const int y = third * popup.height / 3;

			for (int x = 0; x <= popup.markReach; x++)
				work.setPixel(x, y, black);

			for (int x = popup.width - 2; x < popup.width; x++)
				work.setPixel(x, y, black);
		}
	}

	// The thumb is in the middle of the slider, higher the louder the volume
	const int thumbLeft = (popup.width - _popupThumb->w) / 2;
	const int thumbTop = popup.span + popup.thumbHeight / 2 - popup.span * CLIP(volume, 0, maxVolume) / maxVolume - 2;
	const Common::Rect thumb(0, 0, _popupThumb->w, _popupThumb->h);
	const Common::Rect thumbPlace(thumbLeft, thumbTop, thumbLeft + thumb.width(), thumbTop + thumb.height());
	if (indexed)
		transferRect(TransferSource(*_popupThumb, 4, colors, 16), thumb, TransferTarget(*target), thumbPlace, options, _version);
	else
		transferRect(TransferSource(*_popupThumb), thumb, TransferTarget(*target), thumbPlace, options, _version);

	const Graphics::PixelFormat &format = surface.format;
	for (int y = 0; y < popup.height; y++) {
		for (int x = 0; x < popup.width; x++) {
			if (!clip.contains(origin.x + x, origin.y + y) || origin.x + x >= surface.w || origin.y + y >= surface.h)
				continue;

			byte red, green, blue;
			work.format.colorToRGB(*(const uint32 *)work.getBasePtr(x, y), red, green, blue);
			surface.setPixel(origin.x + x, origin.y + y, format.RGBToColor(red, green, blue));
		}
	}
}

void ControllerBar::drawPopupPlain(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, const ControllerPopup &popup,
		int volume, int maxVolume) const {
	// Without the pictures the slider is a grey panel with a dark track and a light thumb
	Painter painter(surface);
	const Common::Rect panel(origin.x, origin.y, origin.x + popup.width, origin.y + popup.height);

	painter.paint(panel.findIntersectingRect(clip), 0x000000);
	painter.paint(makeRect(panel.left + 1, panel.top + 1, panel.right - 1, panel.bottom - 1).findIntersectingRect(clip), 0xC0C0C0);

	const int trackLeft = panel.left + popup.width / 2 - 1;
	painter.paint(makeRect(trackLeft, panel.top + popup.thumbHeight, trackLeft + 3, panel.top + popup.thumbHeight + popup.span).findIntersectingRect(clip),
		0x808080);

	const int top = panel.top + popup.span + popup.thumbHeight - popup.span * CLIP(volume, 0, maxVolume) / maxVolume - popup.thumbHeight / 2;
	painter.paint(makeRect(panel.left + 2, top, panel.right - 2, top + popup.thumbHeight).findIntersectingRect(clip), 0x000000);
	painter.paint(makeRect(panel.left + 3, top + 1, panel.right - 3, top + popup.thumbHeight - 1).findIntersectingRect(clip), 0xFFFFFF);
}

void ControllerBar::drawFrame(Painter &painter, const Common::Rect &bar, int frame, int row, int sourceWidth, const Common::Rect &target, bool whole) const {
	if (target.isEmpty())
		return;

	// The picture of a button held down replaces what is inside the border of the button: the
	// border keeps the colours that the button had
	Region inside(makeRect(target.left + 1, target.top + 1, target.right - 1, target.bottom - 1));
	TransferOptions options;
	if (row != 0 && !whole)
		options.clip = &inside;

	const Common::Rect source(frame * kFrameSize, row * kFrameSize, frame * kFrameSize + sourceWidth, (row + 1) * kFrameSize);
	transferRect(TransferSource(*_sheet, 4, _sheetPalette, 16), source, TransferTarget(*painter.surface.surfacePtr()), target, options, _version);

	// The rounded bar has a dark line down its outer edges, over everything that was drawn there
	if ((row == 0 || whole) && _version >= kVersion4_12 && _version < kVersion5_02) {
		if (target.left == bar.left)
			painter.paint(makeRect(target.left, target.top, target.left + 1, target.bottom), 0x000000);
		else if (target.right == bar.right)
			painter.paint(makeRect(target.right - 1, target.top, target.right, target.bottom), 0x000000);
	}
}

void ControllerBar::drawButton(Painter &painter, const Common::Rect &bar, int frame, int look, const Common::Rect &target, bool again) const {
	const bool pressed = look != ControllerRedrawList::kLookNormal;
	if (!(again && pressed))
		drawFrame(painter, bar, frame, 0, kFrameSize, target);

	if (pressed)
		drawFrame(painter, bar, frame, 1, kFrameSize, target, look == ControllerRedrawList::kLookHeldWhole);
}

void ControllerBar::fillPattern(Painter &painter, const Common::Rect &bar, const Common::Rect &area, const Graphics::Surface &pattern) const {
	Common::Rect clipped = area;
	clipped.clip(Common::Rect(painter.surface.w, painter.surface.h));

	// The pattern is anchored to the bar, not to the rectangle that it fills
	for (int y = clipped.top; y < clipped.bottom; y++) {
		for (int x = clipped.left; x < clipped.right; x++) {
			const byte index = *((const byte *)pattern.getBasePtr((x - bar.left) & 15, (y - bar.top) & 15)) & 15;
			painter.surface.setPixel(x, y,
				painter.surface.format.RGBToColor(_sheetPalette[index * 3], _sheetPalette[index * 3 + 1], _sheetPalette[index * 3 + 2]));
		}
	}
}

void ControllerBar::paintOval(Painter &painter, const Common::Rect &oval, uint32 fill, uint32 outline) const {
	// The oval is the ellipse that the rectangle holds: a row is as wide as the ellipse is at its middle, rounded to the
	// nearest pixel. The outline is what the oval has and the oval one pixel in from it does not.
	const int height = oval.height();
	if (oval.width() <= 0 || height <= 0)
		return;

	const Common::Rect inner = makeRect(oval.left + 1, oval.top + 1, oval.right - 1, oval.bottom - 1);
	for (int y = 0; y < height; y++) {
		int left, right;
		ovalRow(oval.width(), height, y, left, right);
		painter.paint(makeRect(oval.left + left, oval.top + y, oval.left + right, oval.top + y + 1), fill);

		int innerLeft = right;
		int innerRight = right;
		if (y >= 1 && y - 1 < inner.height() && inner.width() > 0) {
			ovalRow(inner.width(), inner.height(), y - 1, innerLeft, innerRight);
			innerLeft++;
			innerRight++;
		}

		if (innerLeft >= innerRight) {
			painter.paint(makeRect(oval.left + left, oval.top + y, oval.left + right, oval.top + y + 1), outline);
		} else {
			painter.paint(makeRect(oval.left + left, oval.top + y, oval.left + innerLeft, oval.top + y + 1), outline);
			painter.paint(makeRect(oval.left + innerRight, oval.top + y, oval.left + right, oval.top + y + 1), outline);
		}
	}
}

void ControllerBar::drawShuttleSheet(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	const Common::Rect &back = layout.element(kElementStepBack);
	const Common::Rect &forward = layout.element(kElementStepForward);
	if (back.isEmpty() || forward.isEmpty())
		return;

	const Common::Rect area = ControllerShuttle::area(_version, layout);
	const Common::Rect span = ControllerShuttle::span(_version, area);

	if (_version >= kVersion4_12) {
		// The two buttons are replaced by the halves of the slider, which the sheet holds under the pictures of the pressed buttons
		drawFrame(painter, layout.bar(), 13, 1, kFrameSize, back, true);
		drawFrame(painter, layout.bar(), 14, 1, kFrameSize, forward, true);

		// The marker is four lines of the colours 12, 1, 0 and 13 of the sheet
		static const int kMarkerColors[4] = {12, 1, 0, 13};
		Common::Rect both = back;
		both.extend(forward);
		const Common::Rect inside = makeRect(both.left + 3, both.top + 7, both.right - 3, both.bottom - 7);
		const int left = ControllerShuttle::positionOf(_version, inside, state.shuttleRate) - 3;
		for (int line = 0; line < 4; line++) {
			const byte *color = _sheetPalette + kMarkerColors[line] * 3;
			painter.paint(makeRect(left + line, inside.top, left + line + 1, inside.bottom), (color[0] << 16) | (color[1] << 8) | color[2]);
		}

		return;
	}

	// The releases before it draw the slider: a frame with the pattern of the time track on both sides of the middle, and a marker in the shape of an oval
	painter.paint(area, 0xFFFFFF);
	const Common::Rect frame = makeRect(area.left - 1, area.top + 4, area.right + 1, area.bottom - 4);
	painter.paint(makeRect(frame.left, frame.top, frame.right, frame.top + 1), 0x000000);
	painter.paint(makeRect(frame.left, frame.bottom - 1, frame.right, frame.bottom), 0x000000);
	painter.paint(makeRect(frame.left, frame.top, frame.left + 1, frame.bottom), 0x000000);
	painter.paint(makeRect(frame.right - 1, frame.top, frame.right, frame.bottom), 0x000000);

	Common::Rect leftFill = makeRect(frame.left + 1, frame.top + 1, frame.right - 1, frame.bottom - 1);
	Common::Rect rightFill = leftFill;
	leftFill.right = (leftFill.right + leftFill.left - 3) >> 1;
	rightFill.left = leftFill.right + 4;
	if (_trackPattern) {
		fillPattern(painter, layout.bar(), leftFill, *_trackPattern);
		fillPattern(painter, layout.bar(), rightFill, *_trackPattern);
	}

	const int markerLeft = ControllerShuttle::positionOf(_version, span, state.shuttleRate) - 2;
	paintOval(painter, makeRect(markerLeft, area.top + 2, markerLeft + 4, area.bottom - 2), 0xFFFFFF, 0x000000);
}

void ControllerBar::drawShuttleImage(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	const Common::Rect &back = layout.element(kElementStepBack);
	const Common::Rect &forward = layout.element(kElementStepForward);
	if (back.isEmpty() || forward.isEmpty())
		return;

	const Common::Rect area = ControllerShuttle::area(_version, layout);
	drawImageStretched(painter, layout, area, 120, 200, 9, state.active);

	// The marker is a light line with a dark one inside it, four pixels wide
	const Common::Rect span = ControllerShuttle::span(_version, area);
	const Common::Rect line = makeRect(span.left + 1, span.top, span.right, span.bottom - 1);
	const int left = ControllerShuttle::positionOf(_version, line, state.shuttleRate) - 2;
	Common::Rect marker = makeRect(left, line.top, left + 4, line.bottom);
	marker.translate(-painter.origin.x, -painter.origin.y);
	painter.paint(marker, 0xB3B3B3);
	painter.paint(makeRect(marker.left + 1, marker.top, marker.right - 1, marker.bottom), 0x3A3A3A);
}

void ControllerBar::drawPlain(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	const Common::Rect &bar = layout.bar();
	painter.paint(bar, 0xC0C0C0);

	for (int i = 0; i < kElementCount; i++) {
		const Common::Rect &part = layout.element(i);
		if (part.isEmpty() || i == kElementThumb)
			continue;

		const uint32 fill = i == kElementTrack ? 0x808080 : (i == state.pressedElement ? 0xA0A0A0 : 0xC0C0C0);
		painter.paint(part, 0x000000);
		painter.paint(makeRect(part.left + 1, part.top + 1, part.right - 1, part.bottom - 1), fill);
	}

	if (layout.hasTrack()) {
		const Common::Rect thumb = thumbRect(layout, state.movieTime, state.duration);
		painter.paint(thumb, 0x000000);
		painter.paint(makeRect(thumb.left + 1, thumb.top + 1, thumb.right - 1, thumb.bottom - 1), 0xFFFFFF);
	}
}

void ControllerBar::drawSheet(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	static const int kOrder[] = {kElementSpeaker, kElementPlay, kElementTrack, kElementStepBack, kElementStepForward, kElementSizeBox, kElementCustom};

	for (uint i = 0; i < ARRAYSIZE(kOrder); i++)
		drawSheetPart(painter, layout, state, kOrder[i], lookOf(state, kOrder[i]), false);

	// A part that was drawn again after the bar covers the pixels that it shares with its
	// neighbours; a button that is held is drawn again with its pressed picture alone, which does
	// not reach the border
	for (uint i = 0; i < state.redrawn.count; i++)
		drawSheetPart(painter, layout, state, state.redrawn.parts[i], state.redrawn.looks[i], true);

	if (state.shuttle)
		drawShuttleSheet(painter, layout, state);
}

void ControllerBar::drawSheetPart(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state, int part, int pressed, bool again) const {

	switch (part) {
	case kElementSpeaker: {
		// The speaker shows the volume in four steps; a movie without sound has a dead one
		const Common::Rect &speaker = layout.element(kElementSpeaker);
		if (speaker.isEmpty())
			break;

		int frame = kFrameSpeakerDead;
		if (state.hasSound) {
			if (state.volume > 200)
				frame = kFrameSpeakerLoud;
			else if (state.volume > 80)
				frame = kFrameSpeakerMedium;
			else if (state.volume > 0)
				frame = kFrameSpeakerLow;
			else
				frame = kFrameSpeakerMuted;
		}

		drawButton(painter, layout.bar(), frame, pressed, speaker, again);
		break;
	}
	case kElementPlay:
		drawButton(painter, layout.bar(), state.playing ? kFramePause : kFramePlay, pressed, layout.element(kElementPlay), again);
		break;
	case kElementTrack:
		if (layout.hasTrack())
			drawTrack(painter, layout, state);

		break;
	case kElementStepBack:
		drawButton(painter, layout.bar(), kFrameStepBack, pressed, layout.element(kElementStepBack), again);
		break;
	case kElementStepForward:
		drawButton(painter, layout.bar(), kFrameStepForward, pressed, layout.element(kElementStepForward), again);
		break;
	case kElementSizeBox:
		drawButton(painter, layout.bar(), kFrameSizeBox, false, layout.element(kElementSizeBox), again);
		break;
	case kElementCustom:
		drawButton(painter, layout.bar(), kFrameCustom, pressed, layout.element(kElementCustom), again);
		break;
	default:
		break;
	}
}

void ControllerBar::drawTrack(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	const Common::Rect &track = layout.element(kElementTrack);

	Common::Rect cap = makeRect(track.left, track.top, track.left + kFrameSize, track.bottom);
	drawFrame(painter, layout.bar(), kFrameTrackLeft, 0, kFrameSize, cap);

	cap = makeRect(track.right - kFrameSize, track.top, track.right, track.bottom);
	drawFrame(painter, layout.bar(), kFrameTrackRight, 0, kFrameSize, cap);

	if (_trackPattern) {
		const Common::Rect fill = makeRect(track.left + kFrameSize, track.top, cap.left, track.bottom);
		fillPattern(painter, layout.bar(), fill, *_trackPattern);
	}

	const Common::Rect thumb = thumbRect(layout, state.movieTime, state.duration);
	int frame = state.thumbPressed ? kFrameThumbPressed : kFrameThumb;
	if (state.editing)
		frame = state.thumbPressed ? kFrameThumbEditingPressed : kFrameThumbEditing;

	if (_version == kVersion4_12)
		drawRoundThumb(painter, frame, thumb);
	else
		drawFrame(painter, layout.bar(), frame, 0, _version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10), thumb);
}

void ControllerBar::drawRoundThumb(Painter &painter, int frame, const Common::Rect &thumb) const {
	// The thumb is an oval of 12 by 14 pixels in a frame of 12 by 16: the rows above and below, and
	// the corners, show the track
	static const int kRows = 14;
	static const int kSpanLeft[kRows] = {2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2};
	static const int kSpanRight[kRows] = {10, 11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 11, 10};

	Region oval;
	for (int row = 0; row < kRows; row++)
		oval.unionRect(makeRect(thumb.left + kSpanLeft[row], thumb.top + 1 + row, thumb.left + kSpanRight[row], thumb.top + 2 + row));

	TransferOptions options;
	options.clip = &oval;
	const Common::Rect source(frame * kFrameSize, 0, frame * kFrameSize + (_version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10)),
			kFrameSize);
	transferRect(TransferSource(*_sheet, 4, _sheetPalette, 16), source, TransferTarget(*painter.surface.surfacePtr()), thumb, options, _version);
}

// The newest bar is cut from one picture. Its first rows hold the images of the buttons (one row
// for each look, 16 pixels wide each); the last two rows hold the pieces of the time track, a row
// for the live bar and a row for the dimmed one.

void ControllerBar::copyImage(Painter &painter, const Common::Rect &source, const Common::Rect &target) const {
	if (source.isEmpty() || target.isEmpty())
		return;

	Common::Rect moved = target;
	moved.translate(-painter.origin.x, -painter.origin.y);
	transferRect(TransferSource(*_image), source, TransferTarget(*painter.surface.surfacePtr()), moved, TransferOptions(), _version);
}

void ControllerBar::copyImageMasked(Painter &painter, const Common::Rect &source, const Common::Rect &mask, const Common::Rect &place) const {
	Common::Rect target = place;
	target.translate(-painter.origin.x, -painter.origin.y);

	Common::Rect area = target;
	area.clip(Common::Rect(painter.surface.w, painter.surface.h));
	const Graphics::PixelFormat &format = painter.surface.format;

	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++) {
			const int dx = x - target.left;
			const int dy = y - target.top;
			byte red, green, blue;
			_image->format.colorToRGB(*(const uint32 *)_image->getBasePtr(source.left + dx, source.top + dy), red, green, blue);

			// The mask is a picture of greys: black lets the picture through, white keeps what is
			// there
			byte maskRed, maskGreen, maskBlue;
			_image->format.colorToRGB(*(const uint32 *)_image->getBasePtr(mask.left + dx, mask.top + dy), maskRed, maskGreen, maskBlue);
			const int keep = maskRed;

			uint32 old = format.bytesPerPixel == 4 ? *(const uint32 *)painter.surface.getBasePtr(x, y) : *(const uint16 *)painter.surface.getBasePtr(x, y);
			byte oldRed, oldGreen, oldBlue;
			format.colorToRGB(old, oldRed, oldGreen, oldBlue);

			if (keep == 0)
				painter.surface.setPixel(x, y, format.RGBToColor(red, green, blue));
			else
				painter.surface.setPixel(x, y,
					format.RGBToColor(blend(oldRed, red, 255 - keep), blend(oldGreen, green, 255 - keep), blend(oldBlue, blue, 255 - keep)));
		}
	}
}

void ControllerBar::drawImageElement(Painter &painter, const ControllerLayout &layout, int element, int column, int maskColumn, int row, bool pressed,
		bool active) const {
	drawImagePart(painter, layout, element, layout.element(element), column, maskColumn, row, pressed, active);
}

void ControllerBar::drawImagePart(Painter &painter, const ControllerLayout &layout, int element, const Common::Rect &target, int column,
		int maskColumn, int row, bool pressed, bool active) const {
	// The columns of the picture where the images of a part start, in units of 16 pixels; the time
	// track has none, it is cut in pieces
	static const int kImageColumn[kElementCount] = {0, 4, 19, -1, 14, 15, 17, -1, 16};
	if (target.isEmpty() || kImageColumn[element] < 0)
		return;

	if (!active)
		row = 0;
	else if (row == 2 && pressed)
		row = 3;

	Common::Rect source(0, 0, target.width(), target.height());
	source.translate((column + kImageColumn[element]) * kFrameSize, row * kFrameSize);

	if (maskColumn > 0) {
		Common::Rect mask(0, 0, source.width(), source.height());
		mask.translate((maskColumn + kImageColumn[element]) * kFrameSize, row * kFrameSize);
		copyImageMasked(painter, source, mask, target);
	} else {
		copyImage(painter, source, target);
	}

	// The last column of the picture closes the bar at its ends
	source.left = _image->w - 1;
	source.right = _image->w;
	if (target.left == layout.bar().left)
		copyImage(painter, source, makeRect(target.left, target.top, target.left + 1, target.bottom));

	if (target.right == layout.bar().right)
		copyImage(painter, source, makeRect(target.right - 1, target.top, target.right, target.bottom));
}

void ControllerBar::drawImageStretched(Painter &painter, const ControllerLayout &layout, const Common::Rect &target, int imageLeft, int imageRight, int cap,
		bool active) const {
	if (cap < 0)
		return;

	// A piece of the track is the two ends of the picture with copies of the middle between them
	const int width = target.width();
	Common::Rect source(0, _image->h - kFrameSize - (active ? 0 : kFrameSize), 0, _image->h - (active ? 0 : kFrameSize));
	Common::Rect part = target;

	if (cap > 0) {
		source.left = imageLeft;
		source.right = imageLeft + cap;
		if (width < 2 * cap)
			source.right = imageLeft + width / 2;

		part.right = part.left - imageLeft + source.right;
		copyImage(painter, source, part);
	}

	const int middleEnd = imageRight - cap;
	source.left = imageLeft + cap;
	source.right = middleEnd;
	const int middleWidth = source.right - source.left;

	if (middleWidth > 0) {
		int x = target.left + cap;
		while (x <= target.right - cap) {
			const int next = middleWidth + x;
			part.left = x;
			part.right = next;
			if (next > target.right - cap) {
				part.right = target.right - cap;
				source.right = part.right - x + source.left;
			}

			copyImage(painter, source, part);
			x = next;
		}
	}

	if (cap > 0) {
		source.left = middleEnd;
		source.right = imageRight;
		if (width < 2 * cap)
			source.left = imageRight - width / 2 - width % 2;

		part.right = target.right;
		part.left = part.right - imageRight + source.left;
		copyImage(painter, source, part);
	}

	// The last column of the picture closes the bar at its ends
	source = makeRect(_image->w - 1, active ? 2 * kFrameSize : 0, _image->w, (active ? 2 * kFrameSize : 0) + part.height());
	if (target.left == layout.bar().left)
		copyImage(painter, source, makeRect(target.left, target.top, target.left + 1, target.bottom));

	if (target.right == layout.bar().right)
		copyImage(painter, source, makeRect(target.right - 1, target.top, target.right, target.bottom));
}

void ControllerBar::drawImageTrack(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	const Common::Rect &track = layout.element(kElementTrack);
	if (track.isEmpty())
		return;

	if (!layout.hasThumb()) {
		drawImageStretched(painter, layout, track, 280, _image->w, 1, state.active);
		return;
	}

	drawImageStretched(painter, layout, track, 0, 120, 9, state.active);

	const int column = state.editing ? 2 : 0;
	drawImagePart(painter, layout, kElementThumb, thumbRect(layout, state.movieTime, state.duration), column, column + 1, state.thumbPressed ? 3 : 2, false,
		state.active);
}

void ControllerBar::drawImageBar(Graphics::ManagedSurface &surface, const ControllerLayout &layout, const ControllerBarState &state) const {
	// The bar is put together with the full precision of the picture, then it goes to the display
	// with the colours that the display has
	const Common::Rect area = layout.bar();
	Graphics::ManagedSurface work(area.width(), area.height(), _image->format);
	Painter painter(work);
	painter.origin = Common::Point(area.left, area.top);
	drawImage(painter, layout, state);

	const Graphics::PixelFormat &format = surface.format;
	for (int y = 0; y < area.height(); y++) {
		for (int x = 0; x < area.width(); x++) {
			if (area.left + x < 0 || area.top + y < 0 || area.left + x >= surface.w || area.top + y >= surface.h)
				continue;

			byte red, green, blue;
			work.format.colorToRGB(*(const uint32 *)work.getBasePtr(x, y), red, green, blue);
			surface.setPixel(area.left + x, area.top + y, format.RGBToColor(red, green, blue));
		}
	}
}

void ControllerBar::drawImage(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state) const {
	static const int kOrder[] = {kElementSpeaker, kElementPlay, kElementTrack, kElementStepBack, kElementStepForward, kElementSizeBox, kElementCustom};

	for (uint i = 0; i < ARRAYSIZE(kOrder); i++)
		drawImagePartOf(painter, layout, state, kOrder[i], lookOf(state, kOrder[i]));

	// A part that was drawn again after the bar covers the pixels that it shares with its
	// neighbours
	for (uint i = 0; i < state.redrawn.count; i++)
		drawImagePartOf(painter, layout, state, state.redrawn.parts[i], state.redrawn.looks[i]);

	if (state.shuttle)
		drawShuttleImage(painter, layout, state);
}

void ControllerBar::drawImagePartOf(Painter &painter, const ControllerLayout &layout, const ControllerBarState &state, int part, int look) const {
	const bool pressed = look != ControllerRedrawList::kLookNormal;

	switch (part) {
	case kElementSpeaker: {
		// The speaker shows the volume in four steps; the row is the dimmed one for a movie without
		// sound
		const int volumeColumn = (state.volume > 0) + (state.volume > 80) + (state.volume > 200);
		drawImageElement(painter, layout, kElementSpeaker, volumeColumn, 0, state.hasSound ? 2 : 1, pressed, state.active);
		break;
	}
	case kElementPlay:
		drawImageElement(painter, layout, kElementPlay, state.playing ? 1 : 0, 0, 2, pressed, state.active);
		break;
	case kElementTrack:
		drawImageTrack(painter, layout, state);
		break;
	case kElementStepBack:
		drawImageElement(painter, layout, kElementStepBack, 0, 0, 2, pressed, state.active);
		break;
	case kElementStepForward:
		drawImageElement(painter, layout, kElementStepForward, 0, 0, 2, pressed, state.active);
		break;
	case kElementSizeBox:
		drawImageElement(painter, layout, kElementSizeBox, 0, 0, 2, false, state.active);
		break;
	case kElementCustom:
		drawImageElement(painter, layout, kElementCustom, 0, 0, 2, pressed, state.active);
		break;
	default:
		break;
	}
}

} // End of namespace QuickTimeModern
