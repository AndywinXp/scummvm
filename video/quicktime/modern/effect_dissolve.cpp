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
};

const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');

// The weight of the second source, from 0 to 255
int blendWeight(const EffectFrame &frame) {
	const Fixed percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	const int weight = (int16)((uint32)fixMul(0x00FF0000, percent) >> 16);
	return CLIP<int>(weight, 0, 255);
}

ComponentResult DissolveEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &first = *frame.sources[0];
	const Graphics::Surface *second = frame.sources.size() > 1 ? frame.sources[1] : nullptr;
	Graphics::Surface &out = frame.destination;

	// Without a second source the first one is shown as it is
	const int weight = second ? blendWeight(frame) : 0;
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

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createDissolveEffect(Version version) {
	return new DissolveEffect(version);
}

} // End of namespace QuickTimeModern
