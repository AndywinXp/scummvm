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

const OSType kTagBottomPin = MKTAG('b', 'P', 'i', 'n');
const OSType kTagTopPin = MKTAG('t', 'P', 'i', 'n');
const OSType kTagGain = MKTAG('g', 'a', 'i', 'n');
const OSType kTagOffset = MKTAG('o', 'f', 'f', 's');

struct GainParameters {
	int32 bottomPin;
	int32 topPin;
	int32 gain; // 16.16
	int32 offset;
};

// The effect that changes the alpha of its source ('gain'): the alpha is multiplied by the gain, the offset is added, and the result is kept
// between the two pins and then between 0 and 255. The colour bytes are left as they are. The parameters are plain 32 bit numbers: one that is
// missing, that has another size or that is a tween is not read and has its default.
class AlphaGainEffect : public EffectCodec {
public:
	explicit AlphaGainEffect(Version version) : EffectCodec("Alpha Gain", version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	bool writesAlpha() const override { return true; }
};

int32 numberOrDefault(const AtomContainer &parameters, OSType type, int32 fallback) {
	byte data[4];
	if (parameters.copyData(parameters.findChildById(0, type, 1), data, 4) < 0)
		return fallback;

	return (int32)READ_BE_UINT32(data);
}

GainParameters readParameters(const AtomContainer &parameters) {
	GainParameters values;
	values.bottomPin = numberOrDefault(parameters, kTagBottomPin, 0);
	values.topPin = numberOrDefault(parameters, kTagTopPin, 255);
	values.gain = numberOrDefault(parameters, kTagGain, 0x10000);
	values.offset = numberOrDefault(parameters, kTagOffset, 0);
	return values;
}

// The new alpha of a pixel: the product with the gain is taken in 32 bits and shifted down as a signed number
int32 gainedAlpha(int32 alpha, const GainParameters &values) {
	int32 result = (int32)((uint32)alpha * (uint32)values.gain) >> 16;
	result += values.offset;
	if (values.topPin < result)
		result = values.topPin;

	if (values.bottomPin > result)
		result = values.bottomPin;

	return CLIP<int32>(result, 0, 255);
}

// One row of pixels with the blue byte first: the alpha is the last byte of a pixel
void gainRow(const byte *from, byte *to, int width, const GainParameters &values) {
	for (int x = 0; x < width; x++) {
		const uint32 pixel = READ_LE_UINT32(from + x * 4);
		WRITE_LE_UINT32(to + x * 4, (pixel & 0xFFFFFF) | ((uint32)gainedAlpha((int32)(pixel >> 24), values) << 24));
	}
}

ComponentResult AlphaGainEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(source.w, out.w);
	const int height = MIN(source.h, out.h);
	const GainParameters values = readParameters(frame.parameters);

	for (int y = 0; y < height; y++)
		gainRow(static_cast<const byte *>(source.getBasePtr(0, y)), static_cast<byte *>(out.getBasePtr(0, y)), width, values);

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createAlphaGainEffect(Version version) {
	return new AlphaGainEffect(version);
}

} // End of namespace QuickTimeModern
