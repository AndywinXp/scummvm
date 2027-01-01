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

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/effect_blit_noise.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The effect that fades from its first source to its second one ('dslv'): how far it has gone is the parameter 'pcnt', which goes from nothing to
// everything over the length of the effect when the sample does not give it.
class DissolveEffect : public EffectCodec {
public:
	explicit DissolveEffect(Version version) : EffectCodec("Cross Fade", version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;
};

const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');

// The formats that the blend writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel32ARGB, kPixel16BE555, kPixel32ABGR, kPixel24BGR, kPixel16LE555, kPixel32BGRA, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, kPixel24BGR, 0};

// The weights of the 16 bit blend of 3.0: the offset added to the weight of a pixel, by the row and the column of the pixel
const int kDither3[8] = {-2, 6, -4, 10, 4, -10, 2, -6};

// The weight of the second source, from 0 to 255
int blendWeight(const EffectFrame &frame) {
	const Fixed percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	const int weight = (int16)((uint32)fixMul(0x00FF0000, percent) >> 16);
	return CLIP<int>(weight, 0, 255);
}

// The pixel of a 565 picture as the 555 pixel that the blend works on: the lowest bit of the green is dropped
uint16 to555(uint16 pixel) {
	return (uint16)((pixel & 0x1F) | ((pixel >> 1) & 0x7FE0));
}

// And back: the lowest bit of the green is the one that is left of the 555 pixel
uint16 from555(uint16 pixel) {
	return (uint16)((pixel & 0x3F) | ((pixel & 0xFFE0) << 1));
}

// A weight of two 555 pixels: every colour is (second * weight + first * (255 - weight)) >> 8, which cannot reach 31
uint16 mix555(uint16 first, uint16 second, int weight) {
	const int inverse = 255 - weight;
	const int blue = (weight * (second & 0x1F) + inverse * (first & 0x1F)) >> 8;
	const int green = (weight * ((second >> 5) & 0x1F) + inverse * ((first >> 5) & 0x1F)) >> 8;
	const int red = (weight * ((second >> 10) & 0x1F) + inverse * ((first >> 10) & 0x1F)) >> 8;
	return (uint16)(blue | (green << 5) | (red << 10));
}

// The pixel of a row of a 16 bit picture, and the same pixel in the 555 form
uint16 pixel16(const byte *row, int x, bool green6) {
	const uint16 pixel = ((const uint16 *)(const void *)row)[x];
	return green6 ? to555(pixel) : pixel;
}

void put16(byte *row, int x, uint16 pixel555, bool green6) {
	((uint16 *)(void *)row)[x] = green6 ? from555(pixel555) : pixel555;
}

// A blend of the bytes of 32 bit pixels: the bytes are mixed alike, whatever they stand for
void blend32(const Graphics::Surface &first, const Graphics::Surface *second, Graphics::Surface &out, int weight) {
	const int inverse = 255 - weight;
	const int width = MIN(first.w, out.w);
	const int height = MIN(first.h, out.h);

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *to = second ? static_cast<const byte *>(second->getBasePtr(0, y)) : nullptr;
		byte *row = static_cast<byte *>(out.getBasePtr(0, y));
		for (int i = 0; i < width * 4; i++) {
			if (weight == 0)
				row[i] = from[i];
			else if (weight == 255)
				row[i] = to[i];
			else
				row[i] = (byte)((from[i] * inverse + to[i] * weight) >> 8);
		}
	}
}

// The same into 24 bit pixels, blue first, from 32 bit sources
void blend24(const Graphics::Surface &first, const Graphics::Surface *second, Graphics::Surface &out, int weight) {
	const int inverse = 255 - weight;
	const int width = MIN(first.w, out.w);
	const int height = MIN(first.h, out.h);

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *to = second ? static_cast<const byte *>(second->getBasePtr(0, y)) : nullptr;
		byte *row = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			for (int i = 0; i < 3; i++) {
				if (weight == 0)
					row[x * 3 + i] = from[x * 4 + i];
				else if (weight == 255)
					row[x * 3 + i] = to[x * 4 + i];
				else
					row[x * 3 + i] = (byte)((from[x * 4 + i] * inverse + to[x * 4 + i] * weight) >> 8);
			}
		}
	}
}

// The 16 bit blend of 4.1.2 and 5.02: the weight of a pixel is moved by the offset that the table has for its place, and a picture that is only
// the first or only the second source is copied
void blend16Noise(const Graphics::Surface &first, const Graphics::Surface *second, Graphics::Surface &out, int blendValue, bool green6) {
	const int8 *noise = effectBlitNoise();
	const int width = MIN(first.w, out.w);
	const int height = MIN(first.h, out.h);

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *to = second ? static_cast<const byte *>(second->getBasePtr(0, y)) : nullptr;
		byte *row = static_cast<byte *>(out.getBasePtr(0, y));

		for (int x = 0; x < width; x++) {
			if (blendValue == 0) {
				((uint16 *)(void *)row)[x] = ((const uint16 *)(const void *)from)[x];
			} else if (blendValue == 255) {
				((uint16 *)(void *)row)[x] = ((const uint16 *)(const void *)to)[x];
			} else {
				const int offset = noise[(y & 63) * 64 + (x & 63)] >> 2;
				const int weight = CLIP<int>(blendValue + offset, 0, 255);
				put16(row, x, mix555(pixel16(from, x, green6), pixel16(to, x, green6), weight), green6);
			}
		}
	}
}

// The 16 bit blend of 3.0: the offsets of the weights are the eight of a small pattern. The weight that the last pair
// of a row ends with decides how the next row is made: when it is 0 or 255 the next rows, and all the ones after it,
// are copies of one source
void blend16Pattern(const Graphics::Surface &first, const Graphics::Surface *second, Graphics::Surface &out, int blendValue, bool green6) {
	const int width = MIN(first.w, out.w);
	const int height = MIN(first.h, out.h);
	int weight = blendValue;
	int inverse = 0;

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *to = second ? static_cast<const byte *>(second->getBasePtr(0, y)) : nullptr;
		byte *row = static_cast<byte *>(out.getBasePtr(0, y));
		const int rowsLeft = height - 1 - y;
		const int pattern = 4 * (rowsLeft & 1);

		if (weight == 0) {
			for (int x = 0; x < width; x++)
				((uint16 *)(void *)row)[x] = ((const uint16 *)(const void *)from)[x];
		} else if (weight == 255) {
			for (int x = 0; x < width; x++)
				((uint16 *)(void *)row)[x] = ((const uint16 *)(const void *)to)[x];
		} else {
			// The pixels in pairs; the last one of an odd row has the weights of the last pair
			const int paired = width & ~1;
			for (int x = 0; x < width; x++) {
				if (x < paired) {
					weight = CLIP<int>(blendValue + kDither3[pattern + (x & 3)], 0, 255);
					inverse = 255 - weight;
				}

				const uint16 a = pixel16(from, x, green6);
				const uint16 b = pixel16(to, x, green6);
				const int blue = (weight * (b & 0x1F) + inverse * (a & 0x1F)) >> 8;
				const int green = (weight * ((b >> 5) & 0x1F) + inverse * ((a >> 5) & 0x1F)) >> 8;
				const int red = (weight * ((b >> 10) & 0x1F) + inverse * ((a >> 10) & 0x1F)) >> 8;
				put16(row, x, (uint16)(blue | (green << 5) | (red << 10)), green6);
			}
		}
	}
}

} // End of anonymous namespace

void DissolveEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult DissolveEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &first = *frame.sources[0];
	const Graphics::Surface *second = frame.sources.size() > 1 ? frame.sources[1] : nullptr;
	Graphics::Surface &out = frame.destination;

	// Without a second source the first one is shown as it is
	const int weight = second ? blendWeight(frame) : 0;

	switch (frame.format) {
	case kPixel16LE555:
	case kPixel16BE555:
	case kPixel16LE565:
	case kPixel16BE565: {
		const bool green6 = frame.format == kPixel16LE565 || frame.format == kPixel16BE565;
		if (frame.version >= kVersion4_12)
			blend16Noise(first, second, out, weight, green6);
		else
			blend16Pattern(first, second, out, weight, green6);
		break;
	}
	case kPixel24BGR:
		blend24(first, second, out, weight);
		break;
	default:
		blend32(first, second, out, weight);
		break;
	}

	return kNoErr;
}

EffectCodec *createDissolveEffect(Version version) {
	return new DissolveEffect(version);
}

} // End of namespace QuickTimeModern
