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

#include "video/quicktime/legacy/controller_bar.h"

#include "common/endian.h"
#include "common/textconsole.h"
#include "common/util.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

namespace {

// The colours of the bar: the button face of the system, its two shades and the frame
const uint32 kFace = 0xC0C0C0;
const uint32 kShade = 0x808080;
const uint32 kLight = 0xFFFFFF;
const uint32 kFrame = 0x000000;

// The bitmaps of a large bar are those of the small one plus 100
const int kLargeBitmapBias = 100;

const int kBitmapCount = 130;
const int kIconFirst = 500;
const int kIconCount = 9;
const int kPanelFirst = 507;

enum BitmapId {
	kBitmapGrowBox = 1,
	kBitmapGrowBoxInactive = 2,
	kBitmapGrowBoxHeld = 3,
	kBitmapPlayHeld = 4,
	kBitmapPlayInactive = 5,
	kBitmapPlay = 6,
	kBitmapPauseHeld = 7,
	kBitmapPauseInactive = 8,
	kBitmapPause = 9,
	kBitmapStepBackHeld = 10,
	kBitmapStepBackInactive = 11,
	kBitmapStepBack = 12,
	kBitmapStepForwardHeld = 13,
	kBitmapStepForwardInactive = 14,
	kBitmapStepForward = 15,
	kBitmapSpeakerLoud = 16,
	kBitmapSpeakerMedium = 19,
	kBitmapSpeakerLow = 22,
	kBitmapSpeakerSilent = 25,
	kBitmapSpeakerMuted = 17,
	kBitmapSpeakerNoSupport = 28
};

const int kIconThumb = 500;
const int kIconThumbHeld = 501;
const int kIconThumbInactive = 502;
const int kIconBadge = 506;

// The module of the original that holds the pictures of a release
const char *moduleOf(Version version) {
	return version >= kVersion2_12 ? "MC32.QTC" : "QCMC.QTC";
}

} // End of anonymous namespace

/**
 * Draws with the colours of the bar into a picture of the display: the colours
 * become the pixels of its format, or the nearest entries of its palette.
 * What lies outside the clip or the picture is left out.
 */
class ControllerCanvas {
public:
	ControllerCanvas(Graphics::ManagedSurface &surface, const Common::Rect &clip, const DisplayModel &display)
			: _surface(surface), _display(display), _cached(0) {
		_clip = clip;
		_clip.clip(Common::Rect(surface.w, surface.h));
	}

	uint32 pixelOf(uint32 rgb) {
		for (uint i = 0; i < _cached; i++) {
			if (_cache[i].rgb == rgb)
				return _cache[i].pixel;
		}

		const byte red = (byte)(rgb >> 16), green = (byte)(rgb >> 8), blue = (byte)rgb;
		uint32 pixel = 0;

		if (!_display.isIndexed()) {
			pixel = _surface.format.RGBToColor(red, green, blue);
		} else {
			uint32 nearest = 0xFFFFFFFFu;
			for (uint i = 0; i < _display.paletteSize(); i++) {
				const int dr = (int)_display.palette[i * 3] - red;
				const int dg = (int)_display.palette[i * 3 + 1] - green;
				const int db = (int)_display.palette[i * 3 + 2] - blue;
				const uint32 distance = (uint32)(dr * dr + dg * dg + db * db);
				if (distance < nearest) {
					nearest = distance;
					pixel = i;
				}
			}
		}

		if (_cached < ARRAYSIZE(_cache)) {
			_cache[_cached].rgb = rgb;
			_cache[_cached].pixel = pixel;
			_cached++;
		}

		return pixel;
	}

	void plot(int x, int y, uint32 rgb) {
		if (!_clip.contains(x, y))
			return;

		byte *dst = (byte *)_surface.getBasePtr(x, y);
		const uint32 pixel = pixelOf(rgb);

		switch (_surface.format.bytesPerPixel) {
		case 1:
			*dst = (byte)pixel;
			break;
		case 2:
			*(uint16 *)dst = (uint16)pixel;
			break;
		case 3:
			WRITE_UINT24(dst, pixel);
			break;
		default:
			*(uint32 *)dst = pixel;
			break;
		}
	}

	void fill(const Common::Rect &area, uint32 rgb) {
		for (int y = area.top; y < area.bottom; y++) {
			for (int x = area.left; x < area.right; x++)
				plot(x, y, rgb);
		}
	}

	void frame(const Common::Rect &area, uint32 rgb) {
		for (int x = area.left; x < area.right; x++) {
			plot(x, area.top, rgb);
			plot(x, area.bottom - 1, rgb);
		}

		for (int y = area.top; y < area.bottom; y++) {
			plot(area.left, y, rgb);
			plot(area.right - 1, y, rgb);
		}
	}

	// A picture of 0xAARRGGBB words at x, y; the part outside the window is left out.
	void blit(const uint32 *pixels, int width, int height, int x, int y, const Common::Rect &window, bool masked) {
		Common::Rect area(x, y, x + width, y + height);
		area.clip(window);

		for (int py = area.top; py < area.bottom; py++) {
			for (int px = area.left; px < area.right; px++) {
				const uint32 word = pixels[(py - y) * width + (px - x)];
				if (masked && (word >> 24) == 0)
					continue;

				plot(px, py, word & 0xFFFFFF);
			}
		}
	}

private:
	struct Cached {
		uint32 rgb;
		uint32 pixel;
	};

	Graphics::ManagedSurface &_surface;
	const DisplayModel &_display;
	Common::Rect _clip;
	Cached _cache[64];
	uint _cached;
};

namespace {

/**
 * The picture of a slider before it goes to the bar: the track, the selection
 * and the thumb are drawn into it the way the original draws into a bitmap of
 * its own.
 */
class SliderImage {
public:
	SliderImage(int width, int height) : _width(width), _height(height), _pixels(width * height) {}

	int width() const { return _width; }
	int height() const { return _height; }
	const uint32 *data() const { return _pixels.data(); }

	void plot(int x, int y, uint32 rgb) {
		if (x >= 0 && y >= 0 && x < _width && y < _height)
			_pixels[y * _width + x] = 0xFF000000u | rgb;
	}

	void fill(const Common::Rect &area, uint32 rgb) {
		for (int y = area.top; y < area.bottom; y++) {
			for (int x = area.left; x < area.right; x++)
				plot(x, y, rgb);
		}
	}

	// A line up to the point before the end point, as the lines of the original run.
	void line(int x0, int y0, int x1, int y1, uint32 rgb) {
		const int dx = ABS(x1 - x0), sx = x0 < x1 ? 1 : -1;
		const int dy = -ABS(y1 - y0), sy = y0 < y1 ? 1 : -1;
		int error = dx + dy;

		while (x0 != x1 || y0 != y1) {
			plot(x0, y0, rgb);
			const int twice = 2 * error;

			if (twice >= dy) {
				error += dy;
				x0 += sx;
			}

			if (twice <= dx) {
				error += dx;
				y0 += sy;
			}
		}
	}

	// An area filled with the brush colour and framed in the pen colour; the right and the bottom
	// side are not part of it.
	void box(int left, int top, int right, int bottom, uint32 pen, uint32 brush) {
		fill(Common::Rect(left, top, right, bottom), brush);
		line(left, top, right - 1, top, pen);
		line(right - 1, top, right - 1, bottom - 1, pen);
		line(right - 1, bottom - 1, left, bottom - 1, pen);
		line(left, bottom - 1, left, top, pen);
	}

	// A picture with a mask: only the pixels that are not transparent.
	void icon(const uint32 *pixels, int width, int height, int x, int y) {
		for (int py = 0; py < height; py++) {
			for (int px = 0; px < width; px++) {
				const uint32 word = pixels[py * width + px];
				if ((word >> 24) != 0)
					plot(x + px, y + py, word & 0xFFFFFF);
			}
		}
	}

private:
	int _width;
	int _height;
	Common::Array<uint32> _pixels;
};

} // End of anonymous namespace

ControllerMetrics ControllerMetrics::forButtonSize(int button) {
	ControllerMetrics m;
	m.button = button;

	if (button == kControllerLargeBarHeight) {
		m.sliderX = 6;
		m.sliderY = 6;
		m.thumbWidth = 12;
		m.thumbHeight = 12;
		m.panelWidth = 26;
		m.panelHeight = 128;
		m.knobX = 10;
		m.faderTrack = 97;
		m.faderY = 19;
	} else {
		m.sliderX = 5;
		m.sliderY = 4;
		m.thumbWidth = 10;
		m.thumbHeight = 8;
		m.panelWidth = 20;
		m.panelHeight = 90;
		m.knobX = 8;
		m.faderTrack = 66;
		m.faderY = 15;
	}

	return m;
}

ControllerLayout::ControllerLayout() : _number(-1) {
	for (int i = 0; i < kPartCount; i++)
		_shown[i] = true;
}

void ControllerLayout::show(int part, int left, int top, int width, int height) {
	_rects[part] = Common::Rect(left, top, left + width, top + height);
	_shown[part] = true;
}

void ControllerLayout::hide(int part) {
	_shown[part] = false;
}

Common::Rect ControllerLayout::client(int part) const {
	Common::Rect inside = _rects[part];
	inside.left++;
	inside.top++;
	inside.right--;
	inside.bottom--;
	return inside;
}

int ControllerLayout::hitTest(const Common::Point &point) const {
	for (int part = kPartCount - 1; part >= 0; part--) {
		if (_shown[part] && !_rects[part].isEmpty() && client(part).contains(point))
			return part;
	}

	return kPartNone;
}

int ControllerLayout::place(int width, int height, int button, uint32 controllerFlags, bool growBox) {
	const bool steps = !(controllerFlags & 2);
	const bool volume = !(controllerFlags & 4);
	const int step = steps ? 1 : 0, speaker = volume ? 1 : 0, grow = growBox ? 1 : 0;

	// The smallest width of each layout: the buttons that it shows, overlapping by one pixel
	const int minimum[6] = {
		button * (3 + speaker + grow + 2 * step) - speaker - grow - 2 * step - 1,
		button * (3 + speaker + grow) - speaker - grow - 1,
		button * (3 + grow) - grow - 1,
		button * (1 + speaker + grow) - speaker - grow,
		button * (1 + grow) - grow,
		grow * button
	};

	int layout = 0;
	while (minimum[layout] > width) {
		if (++layout >= 6)
			return -1;
	}

	_number = layout;
	int left = 0, right = width;
	const int top = 0;

	switch (layout) {
	case 0:
	case 1:
	case 2: {
		// The speaker, the play button and the slider on the left, the grow box on the right, the
		// two step buttons before it
		if (volume && layout < 2) {
			show(kPartVolume, left, top, button, button);
			left += button - 1;
		} else {
			hide(kPartVolume);
		}

		show(kPartPlay, left, top, button, button);
		const int sliderLeft = left + button - 1;

		if (growBox) {
			show(kPartGrowBox, right - button, top, button, button);
			right = right - button + 1;
		} else {
			hide(kPartGrowBox);
		}

		if (layout == 0 && steps) {
			show(kPartStepForward, right - button, top, button, button);
			show(kPartStepBack, right - 2 * button + 1, top, button, button);
			right = right - 2 * button + 2;
		} else {
			hide(kPartStepForward);
			hide(kPartStepBack);
		}

		show(kPartSlider, sliderLeft, top, right - sliderLeft, height - top);
		break;
	}
	case 3:
		if (volume) {
			show(kPartVolume, left, top, button, button);
			left += button - 1;
		} else {
			hide(kPartVolume);
		}

		show(kPartPlay, left, top, button, button);
		if (growBox)
			show(kPartGrowBox, right - button, top, button, button);
		else
			hide(kPartGrowBox);

		hide(kPartStepForward);
		hide(kPartStepBack);
		hide(kPartSlider);
		break;
	case 4:
		show(kPartPlay, left, top, button, button);
		if (growBox)
			show(kPartGrowBox, right - button, top, button, button);
		else
			hide(kPartGrowBox);

		hide(kPartVolume);
		hide(kPartStepForward);
		hide(kPartStepBack);
		hide(kPartSlider);
		break;
	default:
		// The grow box is moved to the right edge, outside the bar; it is shown as it was
		if (growBox)
			_rects[kPartGrowBox] = Common::Rect(right, top, right + button, top + button);
		else
			hide(kPartGrowBox);

		hide(kPartVolume);
		hide(kPartPlay);
		hide(kPartStepForward);
		hide(kPartStepBack);
		hide(kPartSlider);
		break;
	}

	return layout;
}

ControllerBarState::ControllerBarState() : active(true), monochrome(false), playing(false), pressedPart(kPartNone), volumePressed(false), growBoxPressed(false),
		thumbPressed(false), speaker(kSpeakerLoud), movieTime(0), duration(0), selectionStart(-1), selectionDuration(0), trackWidth(0), fader(false),
		faderVolume(0) {
}

ControllerBar::ControllerBar(Version version, int button, const ResourcePack *resources)
		: _version(version), _metrics(ControllerMetrics::forButtonSize(button)), _resources(resources), _hasPictures(false) {
	_bitmaps.resize(kBitmapCount);
	_icons.resize(kIconCount);
	_panels.resize(2);

	if (!_resources) {
		warning("QuickTime: there is no resource pack: the bar of the movie controller is plain");
		return;
	}

	const int bias = button == kControllerLargeBarHeight ? kLargeBitmapBias : 0;
	for (int id = 1; id < 30; id++)
		load(_bitmaps[id + bias], ResourcePack::kBitmap, id + bias);

	for (int i = 0; i < kIconCount; i++)
		load(_icons[i], ResourcePack::kIcon, kIconFirst + i);

	for (int i = 0; i < 2; i++)
		load(_panels[i], ResourcePack::kBitmap, kPanelFirst + i);

	_hasPictures = !_bitmaps[kBitmapPlay + bias].empty();
	if (!_hasPictures)
		warning("QuickTime: the pictures of the movie controller are not in the resource pack: the bar is plain");
}

void ControllerBar::load(Picture &picture, ResourcePack::Kind kind, int id) {
	byte palette[256 * 3];
	Graphics::Surface *surface = _resources->loadSurface(_version, moduleOf(_version), kind, (uint16)id, palette);
	if (!surface)
		return;

	picture.width = surface->w;
	picture.height = surface->h;
	picture.pixels.resize(surface->w * surface->h);

	for (int y = 0; y < surface->h; y++) {
		for (int x = 0; x < surface->w; x++) {
			if (surface->format.bytesPerPixel == 1) {
				const byte index = *(const byte *)surface->getBasePtr(x, y);
				picture.pixels[y * surface->w + x] = 0xFF000000u | (palette[index * 3] << 16) | (palette[index * 3 + 1] << 8) | palette[index * 3 + 2];
			} else {
				byte alpha, red, green, blue;
				surface->format.colorToARGB(*(const uint32 *)surface->getBasePtr(x, y), alpha, red, green, blue);
				picture.pixels[y * surface->w + x] = ((uint32)alpha << 24) | (red << 16) | (green << 8) | blue;
			}
		}
	}

	surface->free();
	delete surface;
}

int ControllerBar::trackWidth(int sliderWidth) const {
	// What is inside the frame, plus one pixel for the small bar and two for the large one, less
	// the margins
	return (sliderWidth - 2) + (_metrics.button == kControllerBarHeight ? 1 : 2) - 2 * _metrics.sliderX;
}

int ControllerBar::thumbPosition(int trackWidth, TimeValue movieTime, TimeValue duration) const {
	const uint32 length = duration == 0 ? 1 : (uint32)duration;
	return (int)(((uint32)trackWidth * (uint32)movieTime) / length);
}

TimeValue ControllerBar::positionToTime(int trackWidth, int position, TimeValue duration) const {
	if (trackWidth == 0)
		return 0;

	return (TimeValue)(((uint32)duration * (uint32)position) / (uint32)trackWidth);
}

void ControllerBar::drawBadge(Graphics::ManagedSurface &surface, const Common::Point &origin, const DisplayModel &display) const {
	const Picture &icon = _icons[kIconBadge - kIconFirst];
	if (icon.empty())
		return;

	const Common::Rect window(surface.w, surface.h);
	ControllerCanvas canvas(surface, window, display);
	canvas.blit(icon.pixels.data(), icon.width, icon.height, origin.x, origin.y, window, true);
}

int ControllerBar::knobPosition(int volume) const {
	const int magnitude = volume < 0 ? -volume : volume;
	return _metrics.faderY + _metrics.faderTrack - ((_metrics.faderTrack * (magnitude + 1)) >> 8);
}

int ControllerBar::bitmapOf(int part, const ControllerBarState &state) const {
	const bool held = state.pressedPart == part;
	const bool mono = state.monochrome;

	switch (part) {
	case kPartGrowBox:
		if (state.active)
			return state.growBoxPressed ? kBitmapGrowBoxHeld : kBitmapGrowBox;

		return mono ? kBitmapGrowBox : kBitmapGrowBoxInactive;
	case kPartPlay:
		if (state.playing) {
			if (state.active)
				return held ? kBitmapPauseHeld : kBitmapPause;

			return mono ? kBitmapPause : kBitmapPauseInactive;
		}

		if (state.active)
			return held ? kBitmapPlayHeld : kBitmapPlay;

		return mono ? kBitmapPlay : kBitmapPlayInactive;
	case kPartStepBack:
		if (state.active)
			return held ? kBitmapStepBackHeld : kBitmapStepBack;

		return mono ? kBitmapStepBack : kBitmapStepBackInactive;
	case kPartStepForward:
		if (state.active)
			return held ? kBitmapStepForwardHeld : kBitmapStepForward;

		return mono ? kBitmapStepForward : kBitmapStepForwardInactive;
	case kPartVolume: {
		// The speakers come in series of three: held, deactivated and plain
		int base;
		switch (state.speaker) {
		case kSpeakerNoSupport:
			return mono ? kBitmapSpeakerNoSupport + 1 : kBitmapSpeakerNoSupport;
		case kSpeakerMuted:
			return mono ? kBitmapSpeakerMuted + 1 : kBitmapSpeakerMuted;
		case kSpeakerLoud:
			base = kBitmapSpeakerLoud;
			break;
		case kSpeakerMedium:
			base = kBitmapSpeakerMedium;
			break;
		case kSpeakerLow:
			base = kBitmapSpeakerLow;
			break;
		default:
			base = kBitmapSpeakerSilent;
			break;
		}

		if (state.active)
			return state.volumePressed ? base : base + 2;

		return mono ? base + 2 : base + 1;
	}
	default:
		return 0;
	}
}

void ControllerBar::drawPart(ControllerCanvas &canvas, int part, const Common::Rect &inside, const ControllerBarState &state) const {
	if (part == kPartSlider) {
		drawSlider(canvas, inside, state);
		return;
	}

	const int bias = _metrics.button == kControllerLargeBarHeight ? kLargeBitmapBias : 0;
	const int id = bitmapOf(part, state) + bias;
	const Picture &picture = _bitmaps[id];

	if (picture.empty()) {
		canvas.fill(inside, state.monochrome ? kLight : kFace);
		return;
	}

	canvas.blit(picture.pixels.data(), picture.width, picture.height, inside.left, inside.top, inside, false);
}

void ControllerBar::drawSlider(ControllerCanvas &canvas, const Common::Rect &inside, const ControllerBarState &state) const {
	const int width = inside.width(), height = inside.height();
	if (width <= 0 || height <= 0)
		return;

	SliderImage image(width, height);

	// The track: a bevel of the face colour, hollow when the controller is active
	image.fill(Common::Rect(width, height), state.monochrome ? kLight : kFace);
	image.line(0, height - 1, width - 1, height - 1, kShade);
	image.line(width - 1, height - 1, width - 1, 0, kShade);
	image.line(0, height - 1, 0, 0, kLight);
	image.line(0, 0, width - 1, 0, kLight);

	if (state.active)
		image.box(_metrics.sliderX, _metrics.sliderY, width - _metrics.sliderX, height - _metrics.sliderY, kFrame, kShade);

	// The selection is a black bar of at least one pixel over the track
	if (state.selectionStart != -1 && state.selectionDuration != 0 && state.active) {
		const int left = thumbPosition(state.trackWidth, state.selectionStart, state.duration) + _metrics.sliderX;
		int span = thumbPosition(state.trackWidth, state.selectionDuration, state.duration);
		if (span < 1)
			span = 1;

		image.fill(Common::Rect(left, _metrics.sliderY, left + span, _metrics.sliderY + _metrics.thumbHeight), kFrame);
	}

	// The thumb is an icon that goes one pixel left of the position of the time
	const int thumbLeft = thumbPosition(state.trackWidth, state.movieTime, state.duration) - 1;
	const int first = _metrics.button == kControllerLargeBarHeight ? 3 : 0;
	int which;

	if (state.active)
		which = state.thumbPressed ? kIconThumbHeld : kIconThumb;
	else
		which = state.monochrome ? kIconThumb : kIconThumbInactive;

	const Picture &thumb = _icons[which - kIconFirst + first];
	if (!thumb.empty())
		image.icon(thumb.pixels.data(), thumb.width, thumb.height, thumbLeft, 0);

	canvas.blit(image.data(), width, height, inside.left, inside.top, inside, false);
}

void ControllerBar::draw(Graphics::ManagedSurface &surface, const Common::Rect &bar, const DisplayModel &display, const ControllerLayout &layout,
		const ControllerBarState &state) const {
	ControllerCanvas canvas(surface, bar, display);

	// What the parts do not cover shows the background of the window
	canvas.fill(bar, kFace);

	for (int part = 0; part < kPartCount; part++) {
		if (!layout.shown(part) || layout.rect(part).isEmpty())
			continue;

		Common::Rect outer = layout.rect(part);
		outer.translate(bar.left, bar.top);
		canvas.frame(outer, kFrame);

		Common::Rect inside = layout.client(part);
		inside.translate(bar.left, bar.top);
		if (!inside.isEmpty())
			drawPart(canvas, part, inside, state);
	}
}

void ControllerBar::drawFader(Graphics::ManagedSurface &surface, const Common::Point &origin, const Common::Rect &clip, const DisplayModel &display,
		int volume) const {
	const Picture &panel = _panels[_metrics.button == kControllerLargeBarHeight ? 1 : 0];
	const Common::Rect area(origin.x, origin.y, origin.x + _metrics.panelWidth, origin.y + _metrics.panelHeight);
	Common::Rect visible = area;
	visible.clip(clip);
	ControllerCanvas canvas(surface, visible, display);

	if (panel.empty())
		canvas.fill(area, kFace);
	else
		canvas.blit(panel.pixels.data(), panel.width, panel.height, origin.x, origin.y, area, false);

	// The knob is an icon of its own at the left edge of the panel, put by the volume
	const Picture &knob = _icons[(_metrics.button == kControllerLargeBarHeight ? 8 : 7)];
	if (!knob.empty())
		canvas.blit(knob.pixels.data(), knob.width, knob.height, origin.x, origin.y + knobPosition(volume) - _metrics.knobX, area, true);
}

} // End of namespace QuickTimeLegacy
