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

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagBrightness = MKTAG('b', 'r', 'y', 't');
const OSType kTagContrast = MKTAG('c', 'n', 't', 'r');

// The formats that the effect writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel32BGRA, kPixel16BE555, kPixel32ARGB, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// The effect that changes the brightness and the contrast of its source ('brco'). The two numbers are percents, which the sample gives as
// the atoms 'bryt' and 'cntr' and are 0 when it does not.
class BrightnessEffect : public EffectCodec {
public:
	explicit BrightnessEffect(Version version) : EffectCodec("Brightness and Contrast", version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;
};

// The level that a channel is brought to for each level that it has: its mean level stays where it is and the others move away from it by the
// contrast, and the brightness moves them all (the divisions truncate). The levels go from 0 to top: 255 for a byte, 31 for a channel of 5 bits.
void buildTable(byte *table, int mean, int16 brightness, int16 contrast, bool positiveContrast, int top) {
	if (positiveContrast) {
		const int shiftedMean = (int16)(mean + (-top * brightness) / 100);
		const int divisor = top - (top * contrast) / 100;
		const int halfDivisor = divisor >> 1;

		for (int level = 0; level <= top; level++) {
			int value;
			if (divisor == 0) {
				value = level < shiftedMean ? 0 : top;
			} else {
				int difference = level < shiftedMean ? shiftedMean - level : level - shiftedMean;
				int step = (halfDivisor + top * difference) / divisor;
				if (level < shiftedMean)
					step = -step;

				value = mean + step;
			}

			table[level] = (byte)CLIP(value, 0, top);
		}
	} else {
		const int scale = (top * contrast) / 100 + top;
		const int base = (int16)(mean + (top * brightness) / 100);

		for (int level = 0; level <= top; level++) {
			const int difference = level < mean ? mean - level : level - mean;
			int step = (scale * difference + (top >> 1)) / top;
			if (level < mean)
				step = -step;

			table[level] = (byte)CLIP(base + step, 0, top);
		}
	}
}

// The mean level of each channel, as a whole number. The counters of the original are 16 bits that wrap and are read as signed
int meanLevel(const uint32 *count, int levels) {
	int32 total = 0;
	int32 weighted = 0;
	for (int level = 0; level < levels; level++) {
		const int32 entry = (int16)(uint16)count[level];
		total += entry;
		weighted += level * entry;
	}

	return total ? (int16)(weighted / total) : 0;
}

void adjust32(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 brightness, int32 contrast) {
	uint32 count[3][256];
	memset(count, 0, sizeof(count));
	for (int y = 0; y < height; y++) {
		const byte *pixel = static_cast<const byte *>(source.getBasePtr(0, y));
		for (int x = 0; x < width; x++, pixel += 4) {
			count[0][pixel[2]]++;
			count[1][pixel[1]]++;
			count[2][pixel[0]]++;
		}
	}

	byte tables[3][256];
	for (int channel = 0; channel < 3; channel++)
		buildTable(tables[channel], meanLevel(count[channel], 256), (int16)brightness, (int16)contrast, contrast >= 0, 255);

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(source.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			to[x * 4 + 3] = from[x * 4 + 3];
			to[x * 4 + 2] = tables[0][from[x * 4 + 2]];
			to[x * 4 + 1] = tables[1][from[x * 4 + 1]];
			to[x * 4] = tables[2][from[x * 4]];
		}
	}
}

// The same for 16 bit pixels: the channels have 5 bits (a 565 pixel loses the lowest bit of its green on the way in and has it again, from the
// bit above, on the way out) and a 555 pixel keeps its top bit
void adjust16(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 brightness, int32 contrast, bool green6) {
	uint32 count[3][32];
	memset(count, 0, sizeof(count));
	for (int y = 0; y < height; y++) {
		const uint16 *pixel = static_cast<const uint16 *>(source.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			const uint32 reduced = green6 ? (uint32)((pixel[x] & 0x1F) | ((pixel[x] >> 1) & 0x7FE0)) : pixel[x];
			count[0][(reduced >> 10) & 0x1F]++;
			count[1][(reduced >> 5) & 0x1F]++;
			count[2][reduced & 0x1F]++;
		}
	}

	byte tables[3][32];
	for (int channel = 0; channel < 3; channel++)
		buildTable(tables[channel], meanLevel(count[channel], 32), (int16)brightness, (int16)contrast, contrast >= 0, 31);

	for (int y = 0; y < height; y++) {
		const uint16 *from = static_cast<const uint16 *>(source.getBasePtr(0, y));
		uint16 *to = static_cast<uint16 *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			const uint32 reduced = green6 ? (uint32)((from[x] & 0x1F) | ((from[x] >> 1) & 0x7FE0)) : from[x];
			const uint32 red = tables[0][(reduced >> 10) & 0x1F];
			const uint32 green = tables[1][(reduced >> 5) & 0x1F];
			const uint32 blue = tables[2][reduced & 0x1F];
			const uint32 value = (reduced & 0x8000) | blue | (((red << 5) | green) << 5);
			to[x] = green6 ? (uint16)((value & 0x3F) | ((value & 0xFFFFFFE0) << 1)) : (uint16)value;
		}
	}
}

void BrightnessEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult BrightnessEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(source.w, out.w);
	const int height = MIN(source.h, out.h);

	int32 brightness = 0;
	int32 contrast = 0;
	uint32 size = 0;
	const AtomContainer::Atom brightnessAtom = frame.parameters.findChildById(0, kTagBrightness, 1);
	const byte *data = brightnessAtom ? frame.parameters.dataOf(brightnessAtom, size) : nullptr;
	if (data && size == 4) {
		brightness = (int32)READ_BE_UINT32(data);

		// The contrast is read after the brightness: without it the brightness holds and the contrast is 0
		const AtomContainer::Atom contrastAtom = frame.parameters.findChildById(0, kTagContrast, 1);
		data = contrastAtom ? frame.parameters.dataOf(contrastAtom, size) : nullptr;
		if (data && size == 4)
			contrast = (int32)READ_BE_UINT32(data);
	}

	if (out.format.bytesPerPixel == 2)
		adjust16(source, out, width, height, brightness, contrast, out.format.gBits() == 6);
	else
		adjust32(source, out, width, height, brightness, contrast);

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createBrightnessEffect(Version version) {
	return new BrightnessEffect(version);
}

} // End of namespace QuickTimeModern
