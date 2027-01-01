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

#include "video/quicktime/modern/effects.h"

#include "common/endian.h"
#include "common/system.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/shape_raster.h"
#include "video/quicktime/modern/shape_span16.h"
#include "video/quicktime/modern/shape_stroke.h"
#include "video/quicktime/modern/smpte_wipes.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/tween_core.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagWipeID = MKTAG('w', 'p', 'I', 'D');
const OSType kTagSoft = MKTAG('s', 'o', 'f', 't');
const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');
const OSType kTagWidth = MKTAG('w', 'i', 'd', 't');
const OSType kTagColor = MKTAG('b', 'c', 'l', 'r');
const OSType kTagHorizontal = MKTAG('h', 'o', 'r', 'i');
const OSType kTagVertical = MKTAG('v', 'e', 'r', 't');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');

const int32 kDefaultWipe = 2;
const int32 kDefaultWipe5 = 1;

// The draw modes of a shape: an outline that is open or closed, and the fill of an outline
const int32 kModeBorder = 1;
const int32 kModeFill = 4;
const int32 kModeFillEvenOdd = 3;

// The formats that the effect writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel8Indexed, kPixel16LE555, kPixel16LE565, kPixel32BGRA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// How the order of the two fields of a source is told by its description: 18 when the first field is the
// first of the pictures, 33 when it is the second
const int kFirstFieldFirst = 18;
const int kSecondFieldFirst = 33;

// Where a wipe has its second picture: a plane with a byte for each pixel of the effect, 1 where the shape of the wipe covers it
class MaskFiller : public PathFiller {
public:
	MaskFiller(Version version, const Common::Rect &clip, byte *plane, int stride) : PathFiller(version, clip), _plane(plane), _stride(stride) {}

protected:
	uint32 read(int32 x, int32 y) const override { return _plane[y * _stride + x]; }
	void write(int32 x, int32 y, uint32 value) override { _plane[y * _stride + x] = (byte)value; }

private:
	byte *_plane;
	int _stride;
};

// The picture that the border of the wipe is drawn into: 32 bit pixels
class PictureFiller : public PathFiller {
public:
	PictureFiller(Version version, const Common::Rect &clip, Graphics::Surface &picture) : PathFiller(version, clip), _picture(picture) {}

protected:
	uint32 read(int32 x, int32 y) const override {
		int32 px = x;
		int32 py = y;
		return wrap(px, py) ? READ_LE_UINT32(_picture.getBasePtr(px, py)) : 0;
	}

	void write(int32 x, int32 y, uint32 value) override {
		int32 px = x;
		int32 py = y;
		if (wrap(px, py))
			WRITE_LE_UINT32(_picture.getBasePtr(px, py), value);
	}

private:
	Graphics::Surface &_picture;

	// The row is followed by the next one in memory
	bool wrap(int32 &x, int32 &y) const {
		if (x >= _picture.w) {
			x -= _picture.w;
			y++;
		}

		return x >= 0 && y >= 0 && y < _picture.h;
	}
};

// The picture of 16 bits that the border is drawn into. The spans are drawn two pixels at a time, as the original does, in pixels of
// 5-5-5 that a picture of 5-6-5 is made into and back.
class PictureFiller16 : public PathFiller {
public:
	PictureFiller16(Version version, const Common::Rect &clip, Graphics::Surface &picture) : PathFiller(version, clip), _picture(picture),
		_pairs(picture, picture.format.gBits() == 6, 0) {}

protected:
	bool paintSpan(const SpanRow &span, uint32 pattern, bool antialias) override {
		_pairs.draw(span, (pattern << 16) | (pattern & 0xFFFF), antialias);
		return true;
	}

	uint32 read(int32 x, int32 y) const override {
		return wrap(x, y) ? READ_UINT16(_picture.getBasePtr(x, y)) : 0;
	}

	void write(int32 x, int32 y, uint32 value) override {
		if (wrap(x, y))
			WRITE_UINT16(_picture.getBasePtr(x, y), (uint16)value);
	}

private:
	Graphics::Surface &_picture;
	Span16Writer _pairs;

	// The row is followed by the next one in memory
	bool wrap(int32 &x, int32 &y) const {
		if (x >= _picture.w) {
			x -= _picture.w;
			y++;
		}

		return x >= 0 && y >= 0 && y < _picture.h;
	}
};

// The picture of 8 bits that the border is drawn into, whose pixels are entries of the colour table of the display. A pixel that a shape
// covers in part is the entry that the lookup of the display gives for the mix of the two colours (the entries have 16 bit channels)
class PictureFiller8 : public PathFiller {
public:
	PictureFiller8(Version version, const Common::Rect &clip, Graphics::Surface &picture, const IndexedDevice &device) : PathFiller(version, clip),
		_picture(picture), _device(device) {}

protected:
	uint32 read(int32 x, int32 y) const override {
		int32 px = x;
		int32 py = y;
		return wrap(px, py) ? *static_cast<const byte *>(_picture.getBasePtr(px, py)) : 0;
	}

	void write(int32 x, int32 y, uint32 value) override {
		int32 px = x;
		int32 py = y;
		if (wrap(px, py))
			*static_cast<byte *>(_picture.getBasePtr(px, py)) = (byte)value;
	}

	uint32 blend(uint32 destination, uint32 color, int32 alpha) const override {
		if (alpha == 0x10000)
			return color;

		const int32 weight = (int16)((uint32)(fixMul(16711680, alpha) + 0x8000) >> 16);
		const int32 complement = 255 - weight;
		const byte *from = _device.palette() + (destination & 0xFF) * 3;
		const byte *to = _device.palette() + (color & 0xFF) * 3;
		int32 channel[3];
		for (int i = 0; i < 3; i++)
			channel[i] = CLIP<int32>((int32)(((uint32)from[i] * 257 * complement + (uint32)to[i] * 257 * weight) >> 8), 0, 0xFFFF);

		const uint32 r = _device.ditherLookup()[IndexedDevice::cell((byte)(channel[0] >> 8), (byte)(channel[1] >> 8), (byte)(channel[2] >> 8))];
		return r & 0xFF;
	}

	// The row of a span as the original draws it for pixels of a byte: by words of four pixels, and only the first pixel of the span and the
	// first pixel after it fade in and out (what the shape covers of each, whatever the slope of the edge)
	bool paintSpan(const SpanRow &span, uint32 pattern, bool antialias) override {
		if (!antialias || span.start < 0 || span.end < 0)
			return false;

		const byte color = (byte)pattern;
		const int32 firstWord = span.start >> 2;
		const int32 lastWord = span.end >> 2;
		// The pixels of a word that a part of the span covers, a bit for each, the first pixel being the lowest bit
		uint32 left = (0xFu << (span.start & 3)) & 0xFu;
		uint32 right = (1u << (span.end & 3)) - 1;
		if (lastWord == firstWord) {
			left &= right;
			right = 0;
		}

		const int32 middle = lastWord - firstWord - 2;
		const int32 row = span.row;
		int32 word = firstWord;

		fadeWord(word, row, left, color, span.leftCoverage);
		const bool leftReachesEnd = (left & 8) != 0;
		if (middle >= 0 || leftReachesEnd)
			++word;

		if (middle >= 0) {
			for (int32 x = 4 * word; x < 4 * (word + middle + 1); x++)
				write(x, row, color);

			word += middle + 1;
		}

		uint32 next;
		if (right) {
			for (int p = 0; p < 4; p++) {
				if (right & (1u << p))
					write(4 * word + p, row, color);
			}

			next = (right & 4) ? 8 : (right & 2) ? 4 : 2;
		} else if (leftReachesEnd) {
			next = 1;
		} else {
			next = (left << 1) & 0xFu;
		}

		if (span.rightPixels)
			fadeWord(word, row, next, color, span.rightCoverage);

		return true;
	}

private:
	Graphics::Surface &_picture;
	const IndexedDevice &_device;

	// The pixels of a word in the mask take the colour, the first of them faded by the part of it that the shape covers
	void fadeWord(int32 word, int32 row, uint32 mask, byte color, int32 coverage) {
		bool first = true;
		for (int p = 0; p < 4; p++) {
			if (!(mask & (1u << p)))
				continue;

			const int32 x = 4 * word + p;
			write(x, row, first ? blend(read(x, row), color, coverage) : color);
			first = false;
		}
	}

	// The row is followed by the next one in memory
	bool wrap(int32 &x, int32 &y) const {
		if (x >= _picture.w) {
			x -= _picture.w;
			y++;
		}

		return x >= 0 && y >= 0 && y < _picture.h;
	}
};

// What the sample gives for a wipe, and what the time of the frame makes of it
struct WipeParameters {
	int32 wipeID;
	int32 softEdges;
	Fixed percent;         // The percent of the rows of the first field, or of every row.
	Fixed percentSecond;   // The percent of the rows of the second field.
	bool interlaced;       // The two percents are not the same: each field is drawn on its rows.
	Fixed borderWidth;
	uint32 borderPixel;
	int32 horizontalRepeat;
	int32 verticalRepeat;

	WipeParameters() : wipeID(kDefaultWipe), softEdges(0), percent(0), percentSecond(0), interlaced(false), borderWidth(0), borderPixel(0),
		horizontalRepeat(1), verticalRepeat(1) {}
};

// The standard wipes ('smpt'): the second source covers the first one in the shape that 'wpID' names, a part of it that grows with the percentage
// 'pcnt' of the effect, which goes from nothing to everything over the length of the effect when the sample does not give it. The shape can
// be repeated in a grid ('hori', 'vert' times), drawn with a border ('widt' wide, in the colour 'bclr') and with soft edges ('soft').
class SmpteEffect : public EffectCodec {
public:
	explicit SmpteEffect(Version version) : EffectCodec("Wipe", version, 2), _state(nullptr), _seed(0), _width(0), _height(0) {}

	ComponentResult open(ComponentInstance *instance) override;
	void close(ComponentInstance *instance) override;
	ComponentResult bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;

private:
	// What the original keeps for each open instance of the effect: the wipe that a random wipe number chose, the edges that the fills
	// leave in the buffer that lives as long as the instance, and the time of the second field once it is known (half of the length of
	// a frame of an interlaced source)
	struct State {
		int32 randomWipe;
		Common::Array<int32> edgeMemory;
		TimeValue secondFieldTime;
		TimeScale secondFieldScale;

		State() : randomWipe(0), secondFieldTime(0), secondFieldScale(0) {}
	};

	State *_state;
	State _fallback;
	// The numbers of QuickDraw (3.0) or of the clock, which every wipe of the process shares
	uint32 _seed;
	int _width;
	int _height;

	static bool readNumber(const AtomContainer &parameters, OSType type, int32 &value);
	static uint32 borderPixel(const EffectFrame &frame, int bytesPerPixel);
	void readParameters(const EffectFrame &frame, WipeParameters &wipe);
	void readFieldPercents(const EffectFrame &frame, WipeParameters &wipe);
	void drawTiles(const WipeParameters &wipe, bool border, PathFiller &filler, uint32 color, bool antialias);
	void drawShape(const WipeParameters &wipe, Fixed percent, bool border, PathFiller &filler, uint32 color, bool antialias, const Common::Rect &tile);
	static void compose(Version version, const Graphics::Surface &first, const Graphics::Surface &second, const byte *mask, int maskStride,
			Graphics::Surface &out);
};

ComponentResult SmpteEffect::open(ComponentInstance *instance) {
	setStorage(instance, new State());
	return kNoErr;
}

void SmpteEffect::close(ComponentInstance *instance) {
	delete static_cast<State *>(storage(instance));
	setStorage(instance, nullptr);
}

ComponentResult SmpteEffect::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	_state = static_cast<State *>(storage(instance));
	if (!_state)
		_state = &_fallback;

	const ComponentResult result = EffectCodec::bandDecompress(instance, frame, completion);
	_state = nullptr;
	return result;
}

// A number of the sample: its value, or how many tween children it has
bool SmpteEffect::readNumber(const AtomContainer &parameters, OSType type, int32 &value) {
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (!atom)
		return false;

	const uint children = parameters.countChildren(atom, kTagData);
	if (children > 0) {
		value = (int32)children;
		return true;
	}

	uint32 size = 0;
	const byte *data = parameters.dataOf(atom, size);
	if (!data || size < 4)
		return false;

	value = (int32)READ_BE_UINT32(data);
	return true;
}

// The colour of the border as a pixel of the effect: the high byte of each of the three 16 bit numbers of the colour. The colour is
// the sample's, a tween of it, or black.
uint32 SmpteEffect::borderPixel(const EffectFrame &frame, int bytesPerPixel) {
	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom atom = parameters.findChildById(0, kTagColor, 1);
	uint16 rgb[3] = {0, 0, 0};
	if (atom) {
		uint32 size = 0;
		const byte *data = parameters.dataOf(atom, size);
		if (parameters.countChildren(atom, kTagData) > 0) {
			Tween tween(parameters, frame.version);
			TweenOutput output;
			if (tween.init(atom, frame.timing.virtualDuration) == kNoErr && tween.doTween(frame.timing.elapsed(), output) == kNoErr && output.size() >= 6)
				memcpy(rgb, output.data(), sizeof(rgb));
		} else if (data && size >= 6) {
			for (int i = 0; i < 3; i++)
				rgb[i] = READ_BE_UINT16(data + i * 2);
		}
	}

	// A pixel of 8 bits is the entry of the colour table of the display that is nearest to the colour
	if (bytesPerPixel == 1) {
		if (!frame.palette)
			return 0;

		IndexedDevice device(frame.version);
		device.setPalette(8, frame.palette, frame.paletteSize);
		return device.nearest((byte)(rgb[0] >> 8), (byte)(rgb[1] >> 8), (byte)(rgb[2] >> 8));
	}

	// A pixel of 16 bits is a 5-5-5 number
	if (bytesPerPixel == 2)
		return ((uint32)(rgb[0] >> 1) & 0xFC00) | ((uint32)(rgb[1] >> 6) & 0xFFE0) | (uint32)(rgb[2] >> 11);

	return ((uint32)(rgb[0] >> 8) << 16) | ((uint32)(rgb[1] >> 8) << 8) | (rgb[2] >> 8);
}

void SmpteEffect::readParameters(const EffectFrame &frame, WipeParameters &wipe) {
	const AtomContainer &parameters = frame.parameters;
	if (!readNumber(parameters, kTagWipeID, wipe.wipeID))
		wipe.wipeID = frame.version >= kVersion5_02 ? kDefaultWipe5 : kDefaultWipe;

	if (!readNumber(parameters, kTagSoft, wipe.softEdges))
		wipe.softEdges = 0;

	// The wipes that are chosen at random keep what was chosen
	if (wipe.wipeID == 409 || (wipe.wipeID >= 501 && wipe.wipeID <= 504)) {
		// QuickTime 3 draws from the numbers of QuickDraw, which start at 1; the later releases start from the clock
		if (_seed == 0)
			_seed = frame.version < kVersion4_12 ? 1u : g_system ? (uint32)g_system->getMillis() | 1u : 0x2545F491u;

		if (_state->randomWipe == 0)
			_state->randomWipe = SmpteWipes::pickRandomWipeID(frame.version, &_seed, wipe.wipeID == 409 ? 0 : (int16)wipe.wipeID);

		wipe.wipeID = _state->randomWipe;
	}

	wipe.percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	wipe.borderWidth = effectFixedParameter(frame, kTagWidth, 0, 0);
	wipe.horizontalRepeat = effectNumberParameter(frame, kTagHorizontal, kTweenLong, 1, 1);
	wipe.verticalRepeat = effectNumberParameter(frame, kTagVertical, kTweenLong, 1, 1);
	if (wipe.borderWidth != 0)
		wipe.borderPixel = borderPixel(frame, frame.destination.format.bytesPerPixel);

	wipe.percentSecond = wipe.percent;
	wipe.interlaced = false;
	if (frame.version >= kVersion4_12)
		readFieldPercents(frame, wipe);
}

// A source of two fields shows the second one half a frame after the first: its rows take the percent of that
// time. The description says which field is the one that is shown first; the rows that the first field draws
// are the even ones.
void SmpteEffect::readFieldPercents(const EffectFrame &frame, WipeParameters &wipe) {
	if (frame.fields.count != 2 || (frame.fields.detail != 1 && frame.fields.detail != 2 && frame.fields.detail != 5 && frame.fields.detail != 6))
		return;

	const int order = (frame.fields.detail == 1 || frame.fields.detail == 5) ? kFirstFieldFirst : kSecondFieldFirst;
	if (_state->secondFieldTime == 0 && frame.fields.duration / 2 != 0) {
		_state->secondFieldTime = frame.fields.duration / 2;
		_state->secondFieldScale = frame.fields.scale;
	}

	EffectTime later = frame.timing;
	if (_state->secondFieldTime != 0)
		later.value += (TimeValue)convertTimeScale(_state->secondFieldTime, _state->secondFieldScale, frame.timing.scale);

	const EffectFrame second(frame.parameters, frame.sources, later, frame.destination, frame.version, frame.accuracy, frame.format);
	const Fixed secondPercent = effectFixedParameter(second, kTagPercent, 0, 0x10000);
	const Fixed firstPercent = wipe.percent;
	if (order == kFirstFieldFirst) {
		wipe.percent = firstPercent;
		wipe.percentSecond = secondPercent;
	} else {
		wipe.percent = secondPercent;
		wipe.percentSecond = firstPercent;
	}

	wipe.interlaced = wipe.percent != wipe.percentSecond;
}

// Draw the shape of the wipe in every tile of the grid of repeats: the part that it covers or, for the border, the line along its outline.
// The last row and column take what the division leaves. A picture of two fields is drawn twice in each tile, the even rows with the
// percent of the first field and the odd ones with the one of the second.
void SmpteEffect::drawTiles(const WipeParameters &wipe, bool border, PathFiller &filler, uint32 color, bool antialias) {
	const int tileWidth = _width / wipe.horizontalRepeat;
	const int tileHeight = _height / wipe.verticalRepeat;
	int top = 0;
	for (int row = 0; row < wipe.verticalRepeat; row++) {
		const int bottom = row == wipe.verticalRepeat - 1 ? _height : top + tileHeight;
		int left = 0;
		for (int column = 0; column < wipe.horizontalRepeat; column++) {
			const int right = column == wipe.horizontalRepeat - 1 ? _width : left + tileWidth;
			const Common::Rect tile(left, top, right, bottom);
			if (wipe.interlaced) {
				filler.setRowFilter(false, true);
				drawShape(wipe, wipe.percent, border, filler, color, antialias, tile);
				filler.setRowFilter(true, false);
				drawShape(wipe, wipe.percentSecond, border, filler, color, antialias, tile);
				filler.setRowFilter(false, false);
			} else {
				drawShape(wipe, wipe.percent, border, filler, color, antialias, tile);
			}

			left += tileWidth;
		}

		top += tileHeight;
	}
}

void SmpteEffect::drawShape(const WipeParameters &wipe, Fixed percent, bool border, PathFiller &filler, uint32 color, bool antialias,
		const Common::Rect &tile) {
	Common::Array<int32> path(SmpteWipes::kPathWords);
	Common::Array<int32> outline;
	int32 mode = border ? kModeBorder : kModeFill;
	const int32 words = SmpteWipes::buildWipePath(version(), wipe.wipeID, &mode, percent, tile.left << 16, tile.top << 16, tile.right << 16,
		tile.bottom << 16, path.data(), &_seed);
	filler.setClip(tile);
	if (words > 0 && !border) {
		filler.fill(path.data(), words, color, antialias, mode != kModeFillEvenOdd);
	} else if (words > 0 && ShapeStroke::strokePath(path.data(), words, mode >= 2, wipe.borderWidth, outline)) {
		filler.fill(outline.data(), outline.size(), color, antialias, true);
	}
}

void SmpteEffect::compose(Version version, const Graphics::Surface &first, const Graphics::Surface &second, const byte *mask, int maskStride,
		Graphics::Surface &out) {
	const int width = MIN(MIN(first.w, second.w), out.w);
	const int height = MIN(MIN(first.h, second.h), out.h);
	const int pixelBytes = out.format.bytesPerPixel;
	for (int y = 0; y < height; y++) {
		const byte *one = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *two = static_cast<const byte *>(second.getBasePtr(0, y));
		byte *row = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			// Before 4.1.2 a pair of 16 bit pixels where the mask changes takes both pixels from the left one of the pair
			const bool useSecond = mask[y * maskStride + x] != 0;
			const int from = pixelBytes == 2 && version < kVersion4_12 && (x & 1) && useSecond != (mask[y * maskStride + x - 1] != 0) ? x - 1 : x;
			memcpy(row + x * pixelBytes, useSecond ? two + from * pixelBytes : one + from * pixelBytes, pixelBytes);
		}
	}
}

void SmpteEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult SmpteEffect::render(const EffectFrame &frame) {
	Graphics::Surface &out = frame.destination;
	_width = out.w;
	_height = out.h;

	WipeParameters wipe;
	readParameters(frame, wipe);

	Common::Array<byte> mask((uint)(_width * _height));
	memset(mask.data(), 0, mask.size());

	const bool tiled = wipe.horizontalRepeat > 0 && wipe.verticalRepeat > 0;
	if (tiled) {
		MaskFiller filler(frame.version, Common::Rect(_width, _height), mask.data(), _width);
		filler.setEdgeMemory(&_state->edgeMemory);
		drawTiles(wipe, false, filler, 1, false);
	}

	compose(frame.version, *frame.sources[0], *frame.sources[1], mask.data(), _width, out);

	if (tiled && wipe.borderWidth != 0 && out.format.bytesPerPixel == 1 && frame.palette) {
		const bool soft = frame.version >= kVersion4_12 ? wipe.softEdges != 0 : (wipe.softEdges & 1) != 0;
		IndexedDevice device(frame.version);
		device.setPalette(8, frame.palette, frame.paletteSize);
		PictureFiller8 filler(frame.version, Common::Rect(_width, _height), out, device);
		filler.setEdgeMemory(&_state->edgeMemory);
		drawTiles(wipe, true, filler, wipe.borderPixel, soft);
	} else if (tiled && wipe.borderWidth != 0 && out.format.bytesPerPixel != 1) {
		// Before 4.1.2 the soft edges are on for the odd numbers only
		const bool soft = frame.version >= kVersion4_12 ? wipe.softEdges != 0 : (wipe.softEdges & 1) != 0;
		if (out.format.bytesPerPixel == 2) {
			PictureFiller16 filler(frame.version, Common::Rect(_width, _height), out);
			filler.setEdgeMemory(&_state->edgeMemory);
			drawTiles(wipe, true, filler, wipe.borderPixel, soft);
		} else {
			PictureFiller filler(frame.version, Common::Rect(_width, _height), out);
			filler.setEdgeMemory(&_state->edgeMemory);
			drawTiles(wipe, true, filler, wipe.borderPixel, soft);
		}
	}

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createSmpteEffect(Version version) {
	return new SmpteEffect(version);
}

} // End of namespace QuickTimeModern
