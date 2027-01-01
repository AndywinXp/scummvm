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
#include "common/memstream.h"
#include "common/ptr.h"
#include "image/pict.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/tween_types.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagMatte = MKTAG('m', 'a', 't', 't');
const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');
const OSType kTagFuzz = MKTAG('f', 'u', 'z', 'z');

// The formats that the wipe writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel32ARGB, kPixel16BE555, kPixel32ABGR, kPixel24BGR, kPixel16LE555, kPixel32BGRA, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel24BGR, kPixel16BE555, kPixel32ARGB, 0};

// The effect that wipes from its first source to its second one by a picture ('matt'): where the picture is darker than a level that rises
// with the length of the effect ('pcnt', from nothing to everything unless the sample gives it) the second source shows. The picture is
// drawn into a gray buffer of the size of the effect, whose levels go from 255 for black to 0 for white; without a picture the buffer is
// gray all over. From 4.1.2 the edge is soft when the sample gives 'fuzz' (a width in levels): the pixels near the level are a mix of the
// two sources.
class GradientWipeEffect : public EffectCodec {
public:
	explicit GradientWipeEffect(Version version) : EffectCodec("Gradient Wipe", version, 2) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;
};

// The level of gray that stands for a colour of 16 bit channels in the buffer: the weights are 5, 9 and 2 (of 16), the level counts from
// white (0) to black (255)
byte matteLevel(uint32 red, uint32 green, uint32 blue) {
	return (byte)(255 - ((80 * red + 144 * green + 32 * blue) >> 16));
}

// Draw the picture into the buffer, stretched to its size; a picture that is not one that can be read leaves it white
void drawPicture(const Common::Array<byte> &picture, int width, int height, Common::Array<byte> &matte) {
	matte.resize(width * height);
	memset(matte.data(), 0, matte.size());

	Common::MemoryReadStream stream(picture.data(), picture.size());
	Image::PICTDecoder decoder;
	if (!decoder.loadStream(stream))
		return;

	const Graphics::Surface *image = decoder.getSurface();
	if (!image || image->w <= 0 || image->h <= 0)
		return;

	const Graphics::Palette &palette = decoder.getPalette();
	for (int y = 0; y < height; y++) {
		const int sourceY = y * image->h / height;
		for (int x = 0; x < width; x++) {
			const int sourceX = x * image->w / width;
			byte red = 0, green = 0, blue = 0;
			const byte *pixel = static_cast<const byte *>(image->getBasePtr(sourceX, sourceY));
			if (image->format.bytesPerPixel == 1) {
				// The channels of a colour table are 16 bit numbers that the picture decoder cuts to a byte
				palette.get(*pixel, red, green, blue);
				matte[y * width + x] = matteLevel(red * 257u, green * 257u, blue * 257u);
			} else {
				uint32 word = 0;
				memcpy(&word, pixel, image->format.bytesPerPixel);
				image->format.colorToRGB(word, red, green, blue);
				matte[y * width + x] = matteLevel(red << 8, green << 8, blue << 8);
			}
		}
	}
}

// The buffer of the effect when the sample has no picture
void fillDefaultMatte(int width, int height, Common::Array<byte> &matte) {
	matte.resize(width * height);
	memset(matte.data(), 0x7F, matte.size());
}

// How much of the second source shows for each level of the matte (0: none, 255: all of it). Up to the level the second source shows;
// 'fuzz' is the width of the strip around the level where a weight in between is taken.
void makeWeights(int16 level, int16 fuzz, Version version, byte weights[256]) {
	const uint32 center = (uint32)(int32)level;
	const uint32 range = (uint32)(int32)fuzz;
	for (uint32 value = 0; value < 256; value++) {
		uint32 weight;
		if (version < kVersion4_12) {
			weight = value <= center ? 255 : 0;
		} else if (value > center) {
			weight = fuzz != 0 && value - center < range ? 0x7F / (value - center) : 0;
		} else {
			weight = fuzz != 0 && center - value + 1 < range ? 255 - 0x7F / (center - value + 1) : 255;
		}

		weights[value] = (byte)weight;
	}
}

// One row: the pixel of the first source, the pixel of the second one or a mix of their first three bytes, by the weight of the matte byte
void wipeRow(const byte *first, const byte *second, const byte *matte, const byte weights[256], byte *to, int width) {
	for (int x = 0; x < width; x++) {
		const int weight = weights[matte[x]];
		const byte *a = first + x * 4;
		const byte *b = second + x * 4;
		byte *out = to + x * 4;
		if (weight == 0) {
			memcpy(out, a, 4);
		} else if (weight == 255) {
			memcpy(out, b, 4);
		} else {
			for (int i = 0; i < 3; i++)
				out[i] = (byte)((b[i] * weight + a[i] * (255 - weight)) >> 8);

			out[3] = 0;
		}
	}
}

// The same for 24 bit pixels, blue first, from 32 bit sources
void wipeRow24(const byte *first, const byte *second, const byte *matte, const byte weights[256], byte *to, int width) {
	for (int x = 0; x < width; x++) {
		const int weight = weights[matte[x]];
		const byte *a = first + x * 4;
		const byte *b = second + x * 4;
		byte *out = to + x * 3;
		for (int i = 0; i < 3; i++)
			out[i] = weight == 0 ? a[i] : weight == 255 ? b[i] : (byte)((b[i] * weight + a[i] * (255 - weight)) >> 8);
	}
}

// The same for 16 bit pixels: a mix is made of the colours with 5 bits, the 565 pixels having lost the lowest bit of their green, which the
// result takes again from its second lowest bit
void wipeRow16(const byte *first, const byte *second, const byte *matte, const byte weights[256], byte *to, int width, bool green6) {
	const uint16 *a = (const uint16 *)(const void *)first;
	const uint16 *b = (const uint16 *)(const void *)second;
	uint16 *out = (uint16 *)(void *)to;

	for (int x = 0; x < width; x++) {
		const int weight = weights[matte[x]];
		if (weight == 0) {
			out[x] = a[x];
		} else if (weight == 255) {
			out[x] = b[x];
		} else {
			const uint16 pixel0 = green6 ? (uint16)((a[x] & 0x1F) | ((a[x] >> 1) & 0x7FE0)) : a[x];
			const uint16 pixel1 = green6 ? (uint16)((b[x] & 0x1F) | ((b[x] >> 1) & 0x7FE0)) : b[x];
			const int blue = (weight * (pixel1 & 0x1F) + (255 - weight) * (pixel0 & 0x1F)) >> 8;
			const int green = (weight * ((pixel1 >> 5) & 0x1F) + (255 - weight) * ((pixel0 >> 5) & 0x1F)) >> 8;
			const int red = (weight * ((pixel1 >> 10) & 0x1F) + (255 - weight) * ((pixel0 >> 10) & 0x1F)) >> 8;
			const uint16 mixed = (uint16)(blue | (green << 5) | (red << 10));
			out[x] = green6 ? (uint16)((mixed & 0x3F) | ((mixed & 0xFFE0) << 1)) : mixed;
		}
	}
}

void GradientWipeEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult GradientWipeEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &first = *frame.sources[0];
	const Graphics::Surface &second = *frame.sources[1];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(MIN(first.w, second.w), out.w);
	const int height = MIN(MIN(first.h, second.h), out.h);

	Common::Array<byte> matte;
	const AtomContainer::Atom atom = frame.parameters.findChildById(0, kTagMatte, 1);
	if (atom) {
		uint32 size = 0;
		const byte *data = frame.parameters.dataOf(atom, size);
		if (!data)
			return kCodecBadDataErr;

		Common::Array<byte> picture(data, size);
		drawPicture(picture, out.w, out.h, matte);
	} else {
		fillDefaultMatte(out.w, out.h, matte);
	}

	// A parameter that is not a number stops the frame
	if (!effectNumberParameterIsValid(frame, kTagPercent) || (frame.version >= kVersion4_12 && !effectNumberParameterIsValid(frame, kTagFuzz)))
		return kParamErr;

	const Fixed percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	const int16 level = (int16)((uint32)fixMul(0x00FF0000, percent) >> 16);
	int16 fuzz = 0;
	if (frame.version >= kVersion4_12)
		fuzz = (int16)effectNumberParameter(frame, kTagFuzz, kTweenLong, 0, 0);

	byte weights[256];
	makeWeights(level, fuzz, frame.version, weights);

	const int pixelSize = out.format.bytesPerPixel;
	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *other = static_cast<const byte *>(second.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		if (pixelSize == 2)
			wipeRow16(from, other, &matte[y * out.w], weights, to, width, out.format.gBits() == 6);
		else if (pixelSize == 3)
			wipeRow24(from, other, &matte[y * out.w], weights, to, width);
		else
			wipeRow(from, other, &matte[y * out.w], weights, to, width);
	}

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createGradientWipeEffect(Version version) {
	return new GradientWipeEffect(version);
}

} // End of namespace QuickTimeModern
