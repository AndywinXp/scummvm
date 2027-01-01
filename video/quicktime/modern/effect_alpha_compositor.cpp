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

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagBlendMode = MKTAG('b', 'M', 'o', 'd');
const OSType kTagMultiplier = MKTAG('p', 'M', 'u', 'l');

enum BlendMode {
	kBlendStraight = 1,      // The first source over the second, by the alpha of the first.
	kBlendPremultiplied = 2, // The first source already multiplied by its alpha, with a colour taken out of it.
	kBlendReverse = 3        // The second source over the first.
};

struct BlendParameters {
	int32 mode;
	int multiplier[3]; // Red, green and blue, from 0 to 255.
};

struct Pixel {
	int alpha;
	int red;
	int green;
	int blue;
};

// The effect that composites its two sources by the alpha channel of the first ('blnd'). The mode is the atom 'bMod' (a 32 bit number, 1 when the
// sample does not have it) and the multipliers of the pre-multiplied mode are 'pMul' (three 16 bit numbers, red, green and blue; the effect
// uses their high bytes, and when the atom is missing the multipliers are 0). A mode that is not one of the three leaves the picture white.
class AlphaCompositorEffect : public EffectCodec {
public:
	explicit AlphaCompositorEffect(Version version) : EffectCodec("Alpha Compositor", version, 2) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
};

BlendParameters readParameters(const AtomContainer &parameters) {
	BlendParameters values;
	values.mode = kBlendStraight;
	values.multiplier[0] = values.multiplier[1] = values.multiplier[2] = 0;

	byte data[6];
	if (parameters.copyData(parameters.findChildById(0, kTagBlendMode, 1), data, 4) >= 0)
		values.mode = (int32)READ_BE_UINT32(data);

	if (parameters.copyData(parameters.findChildById(0, kTagMultiplier, 1), data, 6) >= 0) {
		for (int i = 0; i < 3; i++)
			values.multiplier[i] = data[i * 2];
	}

	return values;
}

// A pixel of a source in the layout of its own surface; the sources of the releases that do not convert a picture are the bytes of the file
Pixel readPixel(const Graphics::Surface &surface, int x, int y) {
	uint32 word;
	memcpy(&word, static_cast<const byte *>(surface.getBasePtr(x, y)), 4);
	byte a, r, g, b;
	surface.format.colorToARGB(word, a, r, g, b);
	Pixel pixel = {a, r, g, b};
	return pixel;
}

void writePixel(const Graphics::Surface &surface, int x, int y, int red, int green, int blue) {
	const uint32 word = surface.format.ARGBToColor(0xFF, (byte)red, (byte)green, (byte)blue);
	memcpy(const_cast<byte *>(static_cast<const byte *>(surface.getBasePtr(x, y))), &word, 4);
}

// The first over the second: each channel is weighed by the alpha and what is left of it, with a shift by 8 instead of a division by 255
void blendStraight(const Pixel &first, const Pixel &second, int &red, int &green, int &blue) {
	const int alpha = first.alpha;
	const int inverse = 255 - alpha;
	red = (first.red * alpha + second.red * inverse) >> 8;
	green = (first.green * alpha + second.green * inverse) >> 8;
	blue = (first.blue * alpha + second.blue * inverse) >> 8;
}

void blendReverse(const Pixel &first, const Pixel &second, int &red, int &green, int &blue) {
	const int alpha = first.alpha;
	const int inverse = 255 - alpha;
	red = (second.red * alpha + first.red * inverse) >> 8;
	green = (second.green * alpha + first.green * inverse) >> 8;
	blue = (first.blue * inverse + second.blue * alpha) >> 8;
}

// What is left of the alpha of the first pixel. The older releases take it from the top byte of 255 minus the whole pixel, which is not the
// same as 255 minus its alpha when the colour of the pixel is not black.
int remainingAlpha(const Pixel &first, Version version) {
	if (version >= kVersion4_12)
		return 255 - first.alpha;

	const uint32 word = ((uint32)first.alpha << 24) | ((uint32)first.red << 16) | ((uint32)first.green << 8) | (uint32)first.blue;
	return (int)((255u - word) >> 24);
}

void blendPremultiplied(const Pixel &first, const Pixel &second, const int multiplier[3], Version version, int &red, int &green, int &blue) {
	const int inverse = remainingAlpha(first, version);
	red = MAX(0, 255 * first.red - multiplier[0] * inverse);
	green = MAX(0, 255 * first.green - multiplier[1] * inverse);
	blue = MAX(0, 255 * first.blue - multiplier[2] * inverse);
	red = CLIP((red + second.red * inverse) >> 8, 0, 255);
	green = CLIP((green + second.green * inverse) >> 8, 0, 255);
	blue = CLIP((blue + second.blue * inverse) >> 8, 0, 255);
}

ComponentResult AlphaCompositorEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &first = *frame.sources[0];
	const Graphics::Surface &second = *frame.sources[1];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(MIN(first.w, second.w), out.w);
	const int height = MIN(MIN(first.h, second.h), out.h);
	const BlendParameters values = readParameters(frame.parameters);

	// The buffer that the original draws from is white and a mode that is not known does not write to it
	if (values.mode < kBlendStraight || values.mode > kBlendReverse) {
		for (int y = 0; y < out.h; y++)
			memset(out.getBasePtr(0, y), 0xFF, out.w * 4);

		return kNoErr;
	}

	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const Pixel a = readPixel(first, x, y);
			const Pixel b = readPixel(second, x, y);
			int red, green, blue;
			switch (values.mode) {
			case kBlendStraight:
				blendStraight(a, b, red, green, blue);
				break;
			case kBlendPremultiplied:
				blendPremultiplied(a, b, values.multiplier, frame.version, red, green, blue);
				break;
			default:
				blendReverse(a, b, red, green, blue);
				break;
			}

			writePixel(out, x, y, red, green, blue);
		}
	}

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createAlphaCompositorEffect(Version version) {
	return new AlphaCompositorEffect(version);
}

} // End of namespace QuickTimeModern
