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

const OSType kTagKeyColor = MKTAG('k', 'e', 'y', 'c');

// The formats that the key writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel32ARGB, kPixel16BE555, kPixel32ABGR, kPixel24BGR, kPixel16LE555, kPixel32BGRA, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel24BGR, kPixel32ARGB, kPixel16BE555, 0};

// The effect that replaces the pixels of its first source that have the key colour by the pixels of its second one ('ckey'). The
// colour is the atom 'keyc', three 16 bit numbers (red, green, blue); the sample must have it.
//
// The pixels are compared as 32 bit words (alpha in the top byte, then red and green) with the blue byte left out, against the
// colour in the same order, so a pixel matches when its alpha is 0 and its red and green are those of the key and the blue
// of the key is 0.
class ChromaKeyEffect : public EffectCodec {
public:
	explicit ChromaKeyEffect(Version version) : EffectCodec("Chroma Key", version, 2) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;
};

// The key as the 5-5-5 pixel that the colour comes to: the top five bits of each component. The 16 bit formats of both releases make it
// from the components in their own way, which comes to the same pixel
uint16 key16(uint16 red, uint16 green, uint16 blue, Version version) {
	if (version >= kVersion4_12) {
		uint16 value = (uint16)((green & 0xF83F) | (blue >> 5));
		value = (uint16)(value >> 5);
		value = (uint16)(value | (red & 0xF801));
		return (uint16)(value >> 1);
	}

	return (uint16)((((green & 0xF83F) >> 5) | (blue >> 10) | (red & 0xF801)) >> 1);
}

// The pixels of the first source that are the key, as 32 bit words, are those of the second one. The destination has 3 or 4 bytes per pixel and the sources 4
void keyColors(const Graphics::Surface &first, const Graphics::Surface &second, Graphics::Surface &out, uint32 key, uint32 mask) {
	const int width = MIN(MIN(first.w, second.w), out.w);
	const int height = MIN(MIN(first.h, second.h), out.h);
	const int pixelSize = out.format.bytesPerPixel;

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *other = static_cast<const byte *>(second.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			const byte *pixel = (READ_LE_UINT32(from + x * 4) & mask) == key ? other + x * 4 : from + x * 4;
			if (pixelSize == 4)
				WRITE_LE_UINT32(to + x * 4, READ_LE_UINT32(pixel));
			else
				memcpy(to + x * 3, pixel, 3);
		}
	}
}

// The same for 16 bit pixels. The pixels are taken in pairs, so that the last pixel of a row of an odd width is left as it is in the destination
void keyWords(const Graphics::Surface &first, const Graphics::Surface &second, Graphics::Surface &out, uint16 key) {
	const int width = MIN(MIN(first.w, second.w), out.w) & ~1;
	const int height = MIN(MIN(first.h, second.h), out.h);

	for (int y = 0; y < height; y++) {
		const uint16 *from = static_cast<const uint16 *>(first.getBasePtr(0, y));
		const uint16 *other = static_cast<const uint16 *>(second.getBasePtr(0, y));
		uint16 *to = static_cast<uint16 *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++)
			to[x] = from[x] == key ? other[x] : from[x];
	}
}

void ChromaKeyEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult ChromaKeyEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &first = *frame.sources[0];
	const Graphics::Surface &second = *frame.sources[1];
	Graphics::Surface &out = frame.destination;

	uint32 size = 0;
	const AtomContainer::Atom atom = frame.parameters.findChildById(0, kTagKeyColor, 1);
	const byte *data = atom ? frame.parameters.dataOf(atom, size) : nullptr;
	if (!data || size < 6)
		return kCodecBadDataErr;

	if (out.format.bytesPerPixel == 2) {
		keyWords(first, second, out, key16(READ_BE_UINT16(data), READ_BE_UINT16(data + 2), READ_BE_UINT16(data + 4), frame.version));
		return kNoErr;
	}

	const uint32 red = data[0], green = data[2], blue = data[4];
	keyColors(first, second, out, (red << 16) | (green << 8) | blue, 0xFFFFFF00);
	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createChromaKeyEffect(Version version) {
	return new ChromaKeyEffect(version);
}

} // End of namespace QuickTimeModern
