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

const OSType kTagType = MKTAG('t', 'y', 'p', 'e');
const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');
const OSType kTagFuzz = MKTAG('f', 'u', 'z', 'z');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');

// The weights that the two kinds of matte of the sample give the levels of the matte picture: the
// picture is gray, 0 for white
const int kMatteLevels = 256;

// The travelling matte ('trav'): the third source is a matte, its levels say how much of the second
// source each pixel takes. The sample says how the levels are used: the atom 'type' with 1 or 2 (or
// none) takes the weight from the level itself, in either direction, and any other number makes a
// threshold of the percent 'pcnt', with an edge of the width 'fuzz' around it that goes smoothly
// from the first to the second source.
class TravelingMatteEffect : public EffectCodec {
public:
	explicit TravelingMatteEffect(Version version) : EffectCodec("Travelling Matte", version, 3) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
};

// What the sample says about the matte: a threshold of -1 or -2 for the matte as it is, or a
// threshold that is not negative and the width of its edge
void readMatteKind(const EffectFrame &frame, int16 &threshold, int16 &fuzz) {
	threshold = -1;
	fuzz = 0;

	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom atom = parameters.findChildById(0, kTagType, 1);
	if (!atom)
		return;

	// An atom that has 'data' children is a tween: its number is how many it has
	int32 kind = (int32)parameters.countChildren(atom, kTagData);
	if (kind == 0) {
		byte number[4];
		if (parameters.copyData(atom, number, 4) < 0)
			return;

		kind = (int32)READ_BE_UINT32(number);
	}

	if (kind > 0 && kind <= 2) {
		threshold = (int16)-kind;
		return;
	}

	const Fixed percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	threshold = (int16)((uint32)fixMul(0x00FF0000, percent) >> 16);
	fuzz = (int16)effectNumberParameter(frame, kTagFuzz, kTweenLong, 0, 0);
}

// The weight of the second source for each level of the matte. The levels that are well under the
// threshold take the second source, the ones well over it the first, and the edge between them,
// which is as wide as the fuzz says, mixes the two.
bool buildWeights(byte *weights, int16 threshold, int16 fuzz) {
	if (threshold == -2) {
		for (int i = 0; i < kMatteLevels; i++)
			weights[i] = (byte)i;

		return true;
	}

	if (threshold == -1) {
		for (int i = 0; i < kMatteLevels; i++)
			weights[i] = (byte)(-1 - i);

		return true;
	}

	const int32 halfFeather = fuzz / 2;
	const int32 divisor = 2 * halfFeather + 256;
	if (divisor == 0)
		return false;

	int32 scaledPosition = (int32)((uint32)halfFeather << 8);
	const int32 spread = scaledPosition / divisor;
	for (int i = 0; i < kMatteLevels; i++) {
		const int32 position = scaledPosition / divisor;
		byte weight;
		if (position > threshold - spread) {
			if (position < threshold + spread) {
				if (position <= threshold)
					weight = (byte)(127 * (threshold - position) / spread + 0x80);
				else
					weight = (byte)(127 * (threshold - position) / spread + 127);
			} else {
				weight = 0;
			}
		} else {
			weight = 0xFF;
		}

		scaledPosition += 256;
		weights[i] = weight;
	}

	return true;
}

// The level of a pixel of the matte once it is an 8 bit gray picture: those count 0 for white
byte matteLevel(const byte *pixel) {
	const int luminance = (pixel[2] * 30 + pixel[1] * 59 + pixel[0] * 11) / 100;
	return (byte)(255 - luminance);
}

// The weighted mix of two pixels: three channels, the weights of the two add up to 255 and the sum
// is cut down by 8 bits
uint32 mixPixels(const byte *first, const byte *second, int weight) {
	const uint32 blue = (uint32)(second[0] * weight + first[0] * (255 - weight)) >> 8;
	const uint32 green = (uint32)(second[1] * weight + first[1] * (255 - weight)) >> 8;
	const uint32 red = (uint32)(second[2] * weight + first[2] * (255 - weight)) >> 8;
	return blue | (green << 8) | (red << 16);
}

void blendRows(const Graphics::Surface &first, const Graphics::Surface &second, const Graphics::Surface &matte, Graphics::Surface &out,
		int width, int height, const byte *weights) {
	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(first.getBasePtr(0, y));
		const byte *other = static_cast<const byte *>(second.getBasePtr(0, y));
		const byte *level = static_cast<const byte *>(matte.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			const int weight = weights[matteLevel(level + x * 4)];
			uint32 pixel;
			if (weight == 0)
				pixel = READ_LE_UINT32(from + x * 4);
			else if (weight == 255)
				pixel = READ_LE_UINT32(other + x * 4);
			else
				pixel = mixPixels(from + x * 4, other + x * 4, weight);

			WRITE_LE_UINT32(to + x * 4, pixel);
		}
	}
}

ComponentResult TravelingMatteEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &first = *frame.sources[0];
	const Graphics::Surface &second = *frame.sources[1];
	const Graphics::Surface &matte = *frame.sources[2];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(MIN(MIN(first.w, second.w), matte.w), out.w);
	const int height = MIN(MIN(MIN(first.h, second.h), matte.h), out.h);

	int16 threshold;
	int16 fuzz;
	readMatteKind(frame, threshold, fuzz);

	byte weights[kMatteLevels];
	if (!buildWeights(weights, threshold, fuzz))
		return kCodecBadDataErr;

	blendRows(first, second, matte, out, width, height, weights);
	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createTravelingMatteEffect(Version version) {
	return new TravelingMatteEffect(version);
}

} // End of namespace QuickTimeModern
