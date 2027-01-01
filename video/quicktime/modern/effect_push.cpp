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

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');
const OSType kTagAngle = MKTAG('a', 'n', 'g', 'l');
const OSType kTagFrom = MKTAG('f', 'r', 'o', 'm');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');

// The formats that the effects write, and the ones that they ask for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel16BE555, kPixel32ARGB, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

const Fixed kDegrees90 = 0x005A0000;
const Fixed kDegrees180 = 0x00B40000;
const Fixed kDegrees270 = 0x010E0000;

// Where the picture of a source lands in the picture of the effect: the point of the effect that its top left corner is at
struct Offset {
	int32 x;
	int32 y;

	Offset() : x(0), y(0) {}
};

// A 16.16 number rounded to a whole number as a 16 bit one
int32 roundToWhole(Fixed value) {
	return (int16)((uint32)(value + 0x8000) >> 16);
}

// The sine and the cosine of an angle in degrees, 16.16. The angles that are a quarter of a turn have their exact values.
void sineAndCosine(Fixed degrees, Fixed &sine, Fixed &cosine) {
	switch (degrees) {
	case 0:
		sine = 0;
		cosine = 0x10000;
		return;
	case kDegrees90:
		sine = 0x10000;
		cosine = 0;
		return;
	case kDegrees180:
		sine = 0;
		cosine = -0x10000;
		return;
	case kDegrees270:
		sine = -0x10000;
		cosine = 0;
		return;
	default:
		break;
	}

	const double radians = (double)degrees / 65536.0 * 3.14159265358979323846 / 180.0;
	sine = (Fixed)(sin(radians) * 65536.0);
	cosine = (Fixed)(cos(radians) * 65536.0);
}

// The effects that move the second picture over the first one ('slid') or both of them across the picture ('push'): the first one
// goes out as the second one comes in from the side that 'from' names (1 top, 2 right, 3 bottom, 4 left) or at the angle 'angl'
class PushEffect : public EffectCodec {
public:
	PushEffect(const char *name, bool slide, Version version) : EffectCodec(name, version, 2), _slide(slide) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;

private:
	bool _slide;

	static Fixed defaultAngle(const EffectFrame &frame);
	static bool angleIsTween(const EffectFrame &frame);
};

// A slide whose angle changes over the effect moves the picture the length of the diagonal, whatever the angle is
bool PushEffect::angleIsTween(const EffectFrame &frame) {
	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom atom = parameters.findChildById(0, kTagAngle, 1);
	return atom && parameters.countChildren(atom, frame.version >= kVersion5_02 ? 0 : kTagData) > 0;
}

// The angle that the side of 'from' means; 'from' is a number of the sample, and a tween of it is none of the four
Fixed PushEffect::defaultAngle(const EffectFrame &frame) {
	const AtomContainer &parameters = frame.parameters;
	uint32 from = 1;

	const AtomContainer::Atom atom = parameters.findChildById(0, kTagFrom, 1);
	if (atom) {
		const uint children = parameters.countChildren(atom, kTagData);
		uint32 size = 0;
		const byte *data = parameters.dataOf(atom, size);
		if (children > 0)
			from = children;
		else if (data && size >= 4)
			from = READ_BE_UINT32(data);
	}

	switch (from) {
	case 1:
		return 0;
	case 2:
		return kDegrees90;
	case 3:
		return kDegrees180;
	case 4:
		return kDegrees270;
	default:
		return 0;
	}
}

void PushEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult PushEffect::render(const EffectFrame &frame) {
	Graphics::Surface &out = frame.destination;
	const int32 width = out.w;
	const int32 height = out.h;
	const Fixed percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	const Fixed fallback = defaultAngle(frame);
	const Fixed angle = effectFixedParameter(frame, kTagAngle, fallback, fallback);

	Offset first;
	Offset second;
	if (_slide) {
		// The second picture slides in over the first one, along the angle; the way it has to go is the length of the picture in that direction
		Fixed sine, cosine;
		sineAndCosine(angle, sine, cosine);
		Fixed distance;
		if (angleIsTween(frame))
			distance = 2 * effectFracSqrt((uint32)(width * width + height * height));
		else if (cosine > 0x1000 || cosine < -0x1000)
			distance = fixDiv(height << 16, cosine);
		else
			distance = fixDiv(width << 16, sine);

		if (distance < 0)
			distance = -distance;

		const Fixed remaining = fixMul(0x10000 - percent, distance);
		second.x = roundToWhole(fixMul(sine, remaining));
		second.y = roundToWhole(fixMul(-cosine, remaining));
	} else if (angle == 0) {
		first.y = roundToWhole(fixMul(percent, height << 16));
		second.y = first.y - height;
	} else if (angle == kDegrees90) {
		first.x = -roundToWhole(fixMul(percent, width << 16));
		second.x = first.x + width;
	} else if (angle == kDegrees180) {
		first.y = -roundToWhole(fixMul(percent, height << 16));
		second.y = first.y + height;
	} else if (angle == kDegrees270) {
		first.x = roundToWhole(fixMul(percent, width << 16));
		second.x = first.x - width;
	}

	// What neither picture covers keeps what the buffer holds
	const Graphics::Surface &one = *frame.sources[0];
	const Graphics::Surface &two = *frame.sources[1];
	const int pixelSize = out.format.bytesPerPixel;
	for (int32 y = 0; y < height; y++) {
		byte *row = static_cast<byte *>(out.getBasePtr(0, y));
		const bool insideSecond = y >= second.y && y < second.y + height;
		const bool insideFirst = y >= first.y && y < first.y + height;
		for (int32 x = 0; x < width; x++) {
			const byte *pixel = nullptr;
			if (insideSecond && x >= second.x && x < second.x + width)
				pixel = static_cast<const byte *>(two.getBasePtr(x - second.x, y - second.y));
			else if (insideFirst && x >= first.x && x < first.x + width)
				pixel = static_cast<const byte *>(one.getBasePtr(x - first.x, y - first.y));

			if (pixel)
				memcpy(row + x * pixelSize, pixel, pixelSize);
		}
	}

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createPushEffect(Version version) {
	return new PushEffect("Push", false, version);
}

EffectCodec *createSlideEffect(Version version) {
	return new PushEffect("Slide", true, version);
}

} // End of namespace QuickTimeModern
