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

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/tween_types.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');
const OSType kTagCenterX = MKTAG('x', 'c', 'n', 't');
const OSType kTagCenterY = MKTAG('y', 'c', 'n', 't');
const OSType kTagDestination = MKTAG('z', 'd', 's', 't');
const OSType kTagVariant = MKTAG('z', 'v', 'a', 'r');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');

const Fixed kOne = 0x10000;

// The accuracy of a sequence that is not asked for more
const uint32 kNormalAccuracy = 512;

// The formats that the effect writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel16BE555, kPixel32ARGB, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// The effect that zooms one of its sources while it goes to or from the other ('zoom'). The source
// that is zoomed is magnified about a centre; in the variants 1 to 4 the other one shows in a
// window around the centre that shrinks or grows with the percent.
//
// The atoms: 'pcnt' (16.16, the part of the effect that is over, 0 to 1), 'xcnt' and 'ycnt' (16.16,
// the centre, -1 to 1 from one side of the picture to the other, 0 the middle), 'zdst' (16.16, how
// far the zoom goes, 1 by default) and 'zvar' (the variant, 1 by default):
//  1  the first source is zoomed out of the second one's window, shrinking with the percent
//  2  the same with the sources the other way round and the window growing
//  3, 4  the same as 1 and 2 with the zoomed picture itself scaled
//  5, 6  only the zoomed picture, scaled
// The numbers are read one after the other and an atom that is not a number stops the effect.
class ZoomEffect : public EffectCodec {
public:
	explicit ZoomEffect(Version version) : EffectCodec("Zoom", version, 2) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;
};

// What the rows of the picture are made from
struct ZoomSetup {
	const Graphics::Surface *zoomed;
	const Graphics::Surface *background;
	int width;
	int height;
	int32 centerColumn;
	int32 centerRow;
	Fixed scale;         // How many pixels of the background one pixel of the window shows.
	Fixed step;          // The same for the zoomed picture; 1 when it is not scaled.
	bool scaled;
	int32 top;           // The window of the background.
	int32 bottom;
	int32 left;
	int32 right;
	bool smooth;         // The accuracy of the sequence is above the normal one.
};

// How the channels of a pixel are laid out in its word; the smooth kernels mix them one by one
struct ZoomChannels {
	int count;
	int shift[4];
	uint32 mask[4];

	explicit ZoomChannels(const Graphics::Surface &surface) {
		if (surface.format.bytesPerPixel == 4) {
			count = 4;
			for (int i = 0; i < 4; i++) {
				shift[i] = 8 * i;
				mask[i] = 0xFF;
			}
		} else {
			// A 565 word has a green of six bits; a 555 one leaves its top bit out
			count = 3;
			shift[0] = 0;
			shift[1] = 5;
			shift[2] = surface.format.gBits() == 6 ? 11 : 10;
			mask[0] = mask[2] = 0x1F;
			mask[1] = surface.format.gBits() == 6 ? 0x3F : 0x1F;
		}
	}
};

// The arithmetic of the original wraps around at 32 bits
int32 mulWrap(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// A pixel of a source by its row and column. The pixels are in a block, so a column past the end
// of a row is the start of the next one; what is outside the block reads as 0.
uint32 pixelAt(const Graphics::Surface &surface, int32 row, int32 column) {
	const int pixelBytes = surface.format.bytesPerPixel;
	const int64 offset = (int64)row * surface.pitch + (int64)column * pixelBytes;
	if (offset < 0 || offset + pixelBytes > (int64)surface.pitch * surface.h)
		return 0;

	const byte *pixel = static_cast<const byte *>(surface.getPixels()) + offset;
	return pixelBytes == 2 ? READ_UINT16(pixel) : READ_UINT32(pixel);
}

void putPixel(byte *&out, uint32 value, int pixelBytes) {
	if (pixelBytes == 2)
		WRITE_UINT16(out, (uint16)value);
	else
		WRITE_UINT32(out, value);

	out += pixelBytes;
}

// The pixels of the picture that the window does not cover: the zoomed source about the centre
void zoomedSpan(const ZoomSetup &setup, int32 zoomedRow, int32 column, int32 count, byte *&out) {
	const int32 start = mulWrap(column, setup.step);
	int32 sourceColumn = setup.centerColumn + (-mulWrap(setup.centerColumn, setup.step) >> 16) + (start >> 16);
	uint32 fraction = (uint16)start;
	const int pixelBytes = setup.zoomed->format.bytesPerPixel;
	for (; count > 0; count--) {
		putPixel(out, pixelAt(*setup.zoomed, zoomedRow, sourceColumn), pixelBytes);
		if (setup.scaled) {
			fraction += (uint32)setup.step;
			sourceColumn += (int32)(fraction >> 16);
			fraction = (uint16)fraction;
		} else {
			sourceColumn++;
		}
	}
}

// The pixels of the window: the other source, taking a pixel every scale pixels
void backgroundSpan(const ZoomSetup &setup, int32 backgroundRow, int32 count, byte *&out) {
	int32 sourceColumn = 0;
	uint32 accumulator = 0;
	const int pixelBytes = setup.background->format.bytesPerPixel;
	for (; count > 0; count--) {
		putPixel(out, pixelAt(*setup.background, backgroundRow, sourceColumn), pixelBytes);
		accumulator += (uint32)setup.scale;
		sourceColumn += (int32)(accumulator >> 16);
		accumulator = (uint16)accumulator;
	}
}

// The pixels of the zoomed source when the accuracy is above the normal one: when it is magnified,
// each pixel is mixed from the neighbours of its place in the row and in the next row; the weight
// of the next pixel is the part of the step, which carries at most one pixel at a time
void smoothZoomedSpan(const ZoomSetup &setup, int32 zoomedRow, uint32 rowFraction, int32 column, int32 count, byte *&out) {
	const Graphics::Surface &zoomed = *setup.zoomed;
	const int pixelBytes = zoomed.format.bytesPerPixel;
	const ZoomChannels channels(zoomed);
	const int32 start = mulWrap(column, setup.step);
	int32 sourceColumn = setup.centerColumn + (-mulWrap(setup.centerColumn, setup.step) >> 16) + (start >> 16);
	uint32 fraction = (uint16)start;
	const int32 nextRow = zoomedRow + 1 >= setup.height ? zoomedRow : zoomedRow + 1;
	const uint32 rowComplement = 0x10000 - rowFraction;

	uint32 currentFirst = pixelAt(zoomed, zoomedRow, sourceColumn);
	uint32 currentSecond = pixelAt(zoomed, nextRow, sourceColumn);
	uint32 previousFirst = currentFirst;
	uint32 previousSecond = currentSecond;
	if (sourceColumn > 0) {
		previousFirst = pixelAt(zoomed, zoomedRow, sourceColumn - 1);
		previousSecond = pixelAt(zoomed, nextRow, sourceColumn - 1);
	}

	for (; count > 0; count--) {
		if (fraction >= 0x10000) {
			previousFirst = currentFirst;
			previousSecond = currentSecond;
			sourceColumn++;
			currentFirst = pixelAt(zoomed, zoomedRow, sourceColumn);
			currentSecond = pixelAt(zoomed, nextRow, sourceColumn);
			fraction = (uint16)fraction;
		}

		uint32 pixel = 0;
		for (int i = 0; i < channels.count; i++) {
			const int shift = channels.shift[i];
			const uint32 mask = channels.mask[i];
			const uint32 first = (fraction * ((currentFirst >> shift) & mask) + (0x10000 - fraction) * ((previousFirst >> shift) & mask)) >> 16;
			const uint32 second = (fraction * ((currentSecond >> shift) & mask) + (0x10000 - fraction) * ((previousSecond >> shift) & mask)) >> 16;
			pixel |= ((rowComplement * first + rowFraction * second) >> 16) << shift;
		}

		putPixel(out, pixel, pixelBytes);
		fraction += (uint32)setup.step;
	}
}

// The pixels of the window when the accuracy is above the normal one: the mean of the four pixels
// that the place and the middle of its step reach, in this row and in the one the window takes
// for the middle of the row
void smoothBackgroundSpan(const ZoomSetup &setup, int32 backgroundRow, int32 nextRow, int32 count, byte *&out) {
	const Graphics::Surface &background = *setup.background;
	const int pixelBytes = background.format.bytesPerPixel;
	const ZoomChannels channels(background);
	const uint32 half = (uint32)setup.scale >> 1;
	int32 sourceColumn = 0;
	uint32 accumulator = 0;

	for (; count > 0; count--) {
		const uint32 firstHalf = half + accumulator;
		const int32 firstCarry = (int32)(firstHalf >> 16);
		const uint32 samples[4] = {
			pixelAt(background, backgroundRow, sourceColumn),
			pixelAt(background, backgroundRow, sourceColumn + firstCarry),
			pixelAt(background, nextRow, sourceColumn),
			pixelAt(background, nextRow, sourceColumn + firstCarry)};

		uint32 pixel = 0;
		for (int i = 0; i < channels.count; i++) {
			const int shift = channels.shift[i];
			const uint32 mask = channels.mask[i];
			const uint32 sum = ((samples[0] >> shift) & mask) + ((samples[1] >> shift) & mask) + ((samples[2] >> shift) & mask) +
				((samples[3] >> shift) & mask);
			pixel |= (sum >> 2) << shift;
		}

		putPixel(out, pixel, pixelBytes);

		const uint32 secondHalf = half + (uint16)firstHalf;
		sourceColumn += firstCarry + (int32)(secondHalf >> 16);
		accumulator = (uint16)secondHalf;
	}
}

void composeRows(const ZoomSetup &setup, Graphics::Surface &out) {
	for (int row = 0; row < setup.height; row++) {
		byte *to = static_cast<byte *>(out.getBasePtr(0, row));
		int32 head = setup.width;
		int32 middle = 0;
		int32 tail = 0;
		if (row >= setup.top && row < setup.bottom) {
			head = setup.left;
			middle = setup.right - setup.left;
			tail = setup.width - setup.right;
		}

		const int32 zoomedRow = setup.centerRow + (mulWrap(row - setup.centerRow, setup.step) >> 16);
		int32 backgroundRow = setup.centerRow + (mulWrap(row - setup.centerRow, setup.scale) >> 16);
		if (backgroundRow < 0)
			backgroundRow = 0;

		if (setup.smooth) {
			const int32 rowDelta = row - setup.centerRow;
			const uint32 rowFraction = (uint16)mulWrap(setup.step, rowDelta);
			const int32 nextIndex = setup.centerRow + (mulWrap(setup.scale, 2 * rowDelta + 1) >> 17);
			const int32 nextRow = nextIndex >= setup.height ? backgroundRow : nextIndex;

			if (setup.scaled)
				smoothZoomedSpan(setup, zoomedRow, rowFraction, 0, head, to);
			else
				zoomedSpan(setup, zoomedRow, 0, head, to);

			smoothBackgroundSpan(setup, backgroundRow, nextRow, middle, to);
			if (setup.scaled)
				smoothZoomedSpan(setup, zoomedRow, rowFraction, head + middle, tail, to);
			else
				zoomedSpan(setup, zoomedRow, head + middle, tail, to);

			continue;
		}

		zoomedSpan(setup, zoomedRow, 0, head, to);
		backgroundSpan(setup, backgroundRow, middle, to);
		zoomedSpan(setup, zoomedRow, head + middle, tail, to);
	}
}

void ZoomEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult ZoomEffect::render(const EffectFrame &frame) {
	const AtomContainer &parameters = frame.parameters;
	Graphics::Surface &out = frame.destination;

	// The variant: the number of the tween when the atom is one, 1 when there is no number
	int32 variant = 1;
	const AtomContainer::Atom variantAtom = parameters.findChildById(0, kTagVariant, 1);
	if (variantAtom) {
		const uint children = parameters.countChildren(variantAtom, kTagData);
		uint32 size = 0;
		const byte *data = parameters.dataOf(variantAtom, size);
		if (children > 0)
			variant = (int32)children;
		else if (data && size == 4)
			variant = (int32)READ_BE_UINT32(data);
	}

	// An atom that is not a number stops the reading of the others and nothing is drawn, unless it
	// is the last
	const EffectNumber percent = effectNumberParameterChecked(frame, kTagPercent, kTweenFixed, 0, kOne);
	if (!percent.valid)
		return kCodecBadDataErr;

	const EffectNumber centerX = effectNumberParameterChecked(frame, kTagCenterX, kTweenFixed, 0, 0);
	if (!centerX.valid)
		return kCodecBadDataErr;

	const EffectNumber centerY = effectNumberParameterChecked(frame, kTagCenterY, kTweenFixed, 0, 0);
	if (!centerY.valid)
		return kCodecBadDataErr;

	const Fixed destination = effectNumberParameterChecked(frame, kTagDestination, kTweenFixed, kOne, kOne).value;

	ZoomSetup setup;
	setup.width = out.w;
	setup.height = out.h;
	setup.centerColumn = (int16)((uint32)fixMul((Fixed)((uint32)setup.width << 16), (centerX.value + kOne) >> 1) >> 16);
	setup.centerRow = (int16)((uint32)fixMul((Fixed)((uint32)setup.height << 16), (centerY.value + kOne) >> 1) >> 16);

	// The variants 2, 4 and 6 zoom the second source, the others the first, and the percent runs
	// the other way
	if (variant == 2 || variant == 4 || variant == 6) {
		setup.background = frame.sources[0];
		setup.zoomed = frame.sources[1];
		setup.scale = fixMul(percent.value, destination) + kOne;
	} else {
		setup.zoomed = frame.sources[0];
		setup.background = frame.sources[1];
		setup.scale = fixMul(kOne - percent.value, destination) + kOne;
	}

	if (setup.scale < kOne)
		setup.scale = kOne;

	setup.top = (int16)(setup.centerRow + fixDiv(-setup.centerRow, setup.scale));
	setup.bottom = (int16)(setup.centerRow + fixDiv(setup.height - setup.centerRow, setup.scale));
	setup.left = (int16)(setup.centerColumn + fixDiv(-setup.centerColumn, setup.scale));
	setup.right = (int16)(setup.centerColumn + fixDiv(setup.width - setup.centerColumn, setup.scale));
	setup.smooth = frame.accuracy > kNormalAccuracy;
	setup.scaled = false;
	setup.step = kOne;
	switch (variant) {
	case 3:
	case 4:
		setup.scaled = true;
		setup.step = fixDiv(setup.scale, destination + kOne);
		break;
	case 5:
	case 6:
		setup.right = setup.top = setup.bottom = setup.left = 0;
		setup.scaled = true;
		setup.step = fixDiv(setup.scale, destination + kOne);
		break;
	default:
		break;
	}

	composeRows(setup, out);
	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createZoomEffect(Version version) {
	return new ZoomEffect(version);
}

} // End of namespace QuickTimeModern
