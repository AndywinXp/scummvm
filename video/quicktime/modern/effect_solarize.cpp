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

#include "video/quicktime/modern/effect_pixels.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/tween_types.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagLevel = MKTAG('s', 'o', 'l', 'r');
const OSType kTagThreshold = MKTAG('s', 'o', 'l', 'p');
const OSType kTagPosterize = MKTAG('p', 'o', 's', 't');

// The effect that turns the levels of its source above a threshold back on themselves ('solr'): a level below the threshold stays as it is
// (scaled by the level when that is not 1) and one above it goes to the full scale minus itself. The levels can also be posterised.
class SolarizeEffect : public EffectCodec {
public:
	explicit SolarizeEffect(Version version) : EffectCodec("Solarize", version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;
};

// The formats that the effect writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel32ARGB, kPixel16BE555, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

void SolarizeEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult SolarizeEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(source.w, out.w);
	const int height = MIN(source.h, out.h);

	// A parameter that is not a number stops the reading of the others and nothing is drawn, unless it is the last one
	const EffectNumber levelParameter = effectNumberParameterChecked(frame, kTagLevel, kTweenLong, 1, 1);
	if (!levelParameter.valid)
		return kCodecBadDataErr;

	const EffectNumber pivotParameter = effectNumberParameterChecked(frame, kTagThreshold, kTweenLong, 0x80, 0x80);
	if (!pivotParameter.valid)
		return kCodecBadDataErr;

	const int32 level = levelParameter.value;
	const int32 pivot = pivotParameter.value;
	const int32 posterize = effectNumberParameterChecked(frame, kTagPosterize, kTweenLong, 0, 0).value;

	const EffectLevels levels(out);
	const int32 scale = levels.scale;
	const int32 threshold = scale + scale * pivot / -255 + 1;
	const int32 doubleScaleLevel = level * scale;
	int32 step = 8 * scale * posterize / 255 - 1;
	if (step < 0)
		step = 0;

	byte table[256];
	for (int32 j = 0; j < 256; j++) {
		int32 value = j;
		if (level) {
			if (threshold > j)
				value = level * j;
			else
				value = doubleScaleLevel - j;
		}

		if (value > scale)
			value = scale;

		if (value < 0)
			value = 0;

		if (step > 0)
			value = step * (value / step);

		table[j] = (byte)value;
	}

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(source.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++, from += levels.bytes, to += levels.bytes) {
			const EffectChannels pixel = effectUnpack(from, levels);
			effectPack(to, table[pixel.red], table[pixel.green], table[pixel.blue], pixel.kept, levels);
		}
	}

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createSolarizeEffect(Version version) {
	return new SolarizeEffect(version);
}

} // End of namespace QuickTimeModern
