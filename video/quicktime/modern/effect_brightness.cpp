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

// The effect that changes the brightness and the contrast of its source ('brco'). The two numbers are percents, which the sample gives as
// the atoms 'bryt' and 'cntr' and are 0 when it does not.
class BrightnessEffect : public EffectCodec {
public:
	explicit BrightnessEffect(Version version) : EffectCodec("Brightness and Contrast", version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
};

// The level that a channel is brought to for each level that it has: its mean level stays where it is and the others move away from it by the
// contrast, and the brightness moves them all (the divisions truncate)
void buildTable(byte *table, int mean, int16 brightness, int16 contrast, bool positiveContrast) {
	if (positiveContrast) {
		const int shiftedMean = (int16)(mean + (-255 * brightness) / 100);
		const int divisor = 255 - (255 * contrast) / 100;
		const int halfDivisor = divisor >> 1;

		for (int level = 0; level < 256; level++) {
			int value;
			if (divisor == 0) {
				value = level < shiftedMean ? 0 : 255;
			} else {
				int difference = level < shiftedMean ? shiftedMean - level : level - shiftedMean;
				int step = (halfDivisor + 255 * difference) / divisor;
				if (level < shiftedMean)
					step = -step;

				value = mean + step;
			}

			table[level] = (byte)CLIP(value, 0, 255);
		}
	} else {
		const int scale = (255 * contrast) / 100 + 255;
		const int base = (int16)(mean + (255 * brightness) / 100);

		for (int level = 0; level < 256; level++) {
			const int difference = level < mean ? mean - level : level - mean;
			int step = (scale * difference + 127) / 255;
			if (level < mean)
				step = -step;

			table[level] = (byte)CLIP(base + step, 0, 255);
		}
	}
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
	if (data && size >= 4) {
		brightness = (int32)READ_BE_UINT32(data);

		// The contrast is read after the brightness: without it the brightness holds and the contrast is 0
		const AtomContainer::Atom contrastAtom = frame.parameters.findChildById(0, kTagContrast, 1);
		data = contrastAtom ? frame.parameters.dataOf(contrastAtom, size) : nullptr;
		if (data && size >= 4)
			contrast = (int32)READ_BE_UINT32(data);
	}

	// The mean level of each channel, as a whole number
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
	for (int channel = 0; channel < 3; channel++) {
		int32 total = 0;
		int32 weighted = 0;
		for (int level = 0; level < 256; level++) {
			// The counters of the original are 16 bits that wrap and are read as signed
			const int32 entry = (int16)(uint16)count[channel][level];
			total += entry;
			weighted += level * entry;
		}

		const int mean = total ? (int16)(weighted / total) : 0;
		buildTable(tables[channel], mean, (int16)brightness, (int16)contrast, contrast >= 0);
	}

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

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createBrightnessEffect(Version version) {
	return new BrightnessEffect(version);
}

} // End of namespace QuickTimeModern
