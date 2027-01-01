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

#include "common/array.h"
#include "common/endian.h"
#include "common/system.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/synth_math.h"
#include "video/quicktime/modern/tween_types.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagLens = MKTAG('l', 'e', 'n', 's');
const OSType kTagSize = MKTAG('s', 'i', 'z', 'e');
const OSType kTagBrightness = MKTAG('g', 'b', 'r', 'i');
const OSType kTagCenterX = MKTAG('x', 'c', 'n', 't');
const OSType kTagCenterY = MKTAG('y', 'c', 'n', 't');
const OSType kTagType = MKTAG('f', 't', 'y', 'p');
const OSType kTagFlareSize = MKTAG('f', 's', 'i', 'z');
const OSType kTagLocationX = MKTAG('f', 'x', 'l', 'c');
const OSType kTagLocationY = MKTAG('f', 'y', 'l', 'c');
const OSType kTagSecondSize = MKTAG('f', 's', 'z', '1');
const OSType kTagFlareBrightness = MKTAG('f', 'b', 'r', 'i');
const OSType kTagColor = MKTAG('f', 'l', 'r', 'c');
const OSType kTagPoints = MKTAG('f', 'n', 'u', 'm');
const OSType kTagAnamorphic = MKTAG('f', 'a', 'n', 'a');
const OSType kTagRepeats = MKTAG('f', 'c', 'n', 't');
const OSType kTagSeed = MKTAG('f', 's', 'e', 'd');

// The elements that the original makes room for in the list of each flare
const int kElementsPerFlare = 50;

enum FlareType {
	kDisc = 1,
	kSoftDisc = 2,
	kRing = 3,
	kSoftRing = 4,
	kStar = 5,
	kPetals = 6
};

// One thing to draw: a flare, or one of the repeats of a flare, with the numbers that its drawing
// needs
struct Element {
	// The colour, 0 to 255 and more, already scaled by the brightness
	int32 red, green, blue;
	int32 type;
	// The radius in pixels
	Fixed size;
	// The place on the axis through the light and the centre of the picture
	Fixed locationY;
	// The inner radius of the discs and rings, the turn of the stars and petals
	Fixed locationX;
	Fixed brightness;
	// The width of the solid edge of the discs and rings
	Fixed secondSize;
	int32 pointCount;
	int32 anamorphic;
	int32 repeatCount;
	uint32 seed;
	// The place and size as the sample gives them: the repeats vary around them
	Fixed baseLocationY;
	Fixed baseSize;
	uint16 baseRed, baseGreen, baseBlue;
	// The horizontal step in pixels of the source for each pixel of the element
	Fixed aspect;
	int32 centerX, centerY;
	// The offset of the pixel that is drawn from the centre, and its square distance
	int32 dx, dy;
	int32 distanceSquared;
	Fixed distance;
	int32 fraction;
	int32 startDx;
	int32 left, right;
	int32 visible;
	Fixed inverseSize;
	Fixed starHalfStep, starQuarterStep, starScale;
	Fixed petalAngleStep, petalDoubleStep, petalCosine, petalFalloff;
};

// The sums of the three channels of a pixel: they can go over 255 while the elements add their
// light
struct Light {
	int32 red, green, blue;
};

// The coefficients of the polynomials that the root of a number is made of, for the 12 values that
// the top nibble of the number can have once it is normalised; the first seven have
// seven coefficients, the others six. The first one is the highest power.
const double kRootCoefficients[12][7] = {
	{-0.010928339744258985, 0.09007882204314203, -0.3250891353781684, 0.6805992356875007, -0.9531246636984823, 1.2799840729400123, 0.2384800081502547},
	{-0.0036023420313191436, 0.036302048947025115, -0.1602303651993466, 0.41041638147923665, -0.7034468028032136, 1.1566241445339338, 0.26393914023620985},
	{-0.0014323181048767235, 0.01706120113971307, -0.08903011953517206, 0.26966246591774534, -0.5466646263918349, 1.063325476682897, 0.2871127256819554},
	{-0.0006505401573178196, 0.00894207622568882, -0.05385376964908255, 0.18828096525187676, -0.440625998274682, 0.9895440410080819, 0.3085301966722644},
	{-0.0003263421918586132, 0.005084235596479734, -0.0347079669730303, 0.1375570642054688, -0.3649620525606085, 0.9292906263583479, 0.3285418390151674},
	{-0.00017682808272465563, 0.003079145324349185, -0.02349559935096939, 0.10409250104832404, -0.30873782055422616, 0.8788720670018485, 0.3473946948636346},
	{-0.00010189916204796072, 0.0019612370716677375, -0.01654192910972322, 0.08100988189726134, -0.26561129617194346, 0.8358719552956518, 0.36526991145287474},
	{0.00023658787256850523, -0.004371954919590136, 0.03518150194475435, -0.1684828503054063, 0.7260247284481076, 0.41705921791749784, 0},
	{0.00016251121490589077, -0.0032642943650862634, 0.028553827343136235, -0.1486467812015372, 0.6963292318953405, 0.43484842278186825, 0},
	{0.00011490932023333548, -0.002492833641059435, 0.023551089828900917, -0.13242059366998027, 0.6700059171588514, 0.4519355980993017, 0},
	{8.329210417060758e-05, -0.001940809223379902, 0.019694730472152214, -0.11894674468342, 0.6464607842867067, 0.46839811100795614, 0},
	{6.168623432867932e-05, -0.0015365135741524582, 0.016667852222240393, -0.10761309633002263, 0.6252369593260274, 0.4842999327833289, 0}
};

union DoubleBits {
	double value;
	uint64 bits;
};

double doubleFromBits(uint64 bits) {
	DoubleBits converted;
	converted.bits = bits;
	return converted.value;
}

// The square root of a number as the Toolbox makes it (the result is 2^15 times the root): the
// number is brought to the top of the 32 bits by shifts of two, a polynomial gives the root of what
// is left, and the sum with a power of two puts the result in the low bits of a double.
int32 fracSqrt(uint32 value) {
	if (!value)
		return 0;

	double scale = 4194304.0;
	uint32 shifted = value;
	if ((value & 0xC0000000u) == 0) {
		for (;;) {
			scale = scale * 2.0;
			shifted <<= 2;
			if (shifted & 0xC0000000u)
				break;
		}
	}

	volatile double normalized = (double)shifted * 9.313225746154785e-10;
	volatile double accumulator;
	const uint32 nibble = shifted >> 28;
	if (nibble >= 4) {
		const double *coefficients = kRootCoefficients[nibble - 4];
		const int count = nibble <= 10 ? 7 : 6;
		accumulator = normalized;
		accumulator = accumulator * coefficients[0];
		for (int i = 1; i < count; i++) {
			accumulator = accumulator + coefficients[i];
			if (i < count - 1)
				accumulator = accumulator * normalized;
		}

		accumulator = accumulator + scale;
	} else {
		accumulator = 4194304.0 + 2.0;
	}

	DoubleBits stored;
	stored.value = accumulator;
	return (int32)(uint32)stored.bits;
}

// The angle of the point (b, a) in radians (16.16), by a polynomial in the ratio of the smaller of
// the two numbers to the larger and the octant that the signs and the order of the numbers say
int32 fixATan2(int32 a, int32 b) {
	uint32 first = (uint32)a;
	uint32 second = (uint32)b;
	uint32 octant = 0;
	if (a < 0) {
		first = 0u - first;
		octant = 2;
	}

	if (b < 0) {
		second = 0u - second;
		octant++;
	}

	volatile double ratio;
	if (second > first) {
		octant += 4;
		ratio = (double)first / (double)second;
	} else if (first == 0) {
		ratio = 0.0;
	} else {
		ratio = (double)second / (double)first;
	}

	volatile double square = ratio * ratio;
	volatile double accumulator = doubleFromBits(0xBF880033BA736CFDull) * square;
	accumulator = accumulator + doubleFromBits(0x3FAAF497F23BD4ECull);
	accumulator = accumulator * square;
	accumulator = accumulator - doubleFromBits(0x3FBDCE203913A3EBull);
	accumulator = accumulator * square;
	accumulator = accumulator + doubleFromBits(0x3FC8C5EE583340C0ull);
	accumulator = accumulator * square;
	accumulator = accumulator - doubleFromBits(0x3FD549B141DEA8E2ull);
	accumulator = square * accumulator;
	accumulator = accumulator + doubleFromBits(0x3FEFFFD039962F40ull);
	accumulator = accumulator * ratio;
	accumulator = accumulator + doubleFromBits(0x4230000000000000ull);

	DoubleBits stored;
	stored.value = accumulator;
	const uint32 low = (uint32)stored.bits;
	switch (octant) {
	case 0:
		return (int32)low;
	case 1:
		return (int32)(0u - low);
	case 2:
		return (int32)(0x32440u - low);
	case 3:
		return (int32)(low - 0x32440u);
	case 4:
		return (int32)(0x19220u - low);
	case 5:
		return (int32)(low - 0x19220u);
	case 6:
		return (int32)(low + 0x19220u);
	default:
		return (int32)(0u - 0x19220u - low);
	}
}

// The products of the original wrap around in 32 bits
int32 multiply(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// The seconds since 1 January 1904 that the sample asks for as a seed when it says 0
uint32 secondsSince1904() {
	if (!g_system)
		return 0;

	TimeDate now;
	g_system->getTimeAndDate(now);
	int32 year = now.tm_year + 1900;
	int32 month = now.tm_mon + 1;
	// Days from the civil date (the proleptic Gregorian calendar), counted from 1904
	year -= month <= 2 ? 1 : 0;
	const int32 era = (year >= 0 ? year : year - 399) / 400;
	const int32 yearOfEra = year - era * 400;
	const int32 dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + now.tm_mday - 1;
	const int32 dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
	const int32 days = era * 146097 + dayOfEra - 719468;
	const int32 daysTo1904 = -24107;
	return (uint32)((days - daysTo1904) * 86400 + now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec);
}

// The next number of the generator of the repeats of a flare
uint32 nextRandom(uint32 &seed) {
	const uint32 rotated = (seed << 31) | (seed >> 1);
	seed = rotated ^ ((rotated & 0x80000000u) != 0 ? 0x23000000u : 0u);
	return seed;
}

// One of the red, green and blue levels of a colour, from the 16 bits of the sample, scaled by the
// brightness
int32 colorLevel(uint16 color, Fixed brightness) {
	return (int16)((uint32)fixMul(16711680, fixMul(fixRatio((int16)(color >> 1), 0x7FFF), brightness)) >> 16);
}

// What the colour channel of a repeat is: the one of the flare moved by a random number, kept
// inside the 16 bits
uint16 randomColor(uint32 &seed, uint16 base) {
	int32 channel = (int32)nextRandom(seed) % 0x7FFF + base;
	if (channel < 0)
		return 0;

	return (uint16)MIN<int32>(channel, 0xFFFF);
}

// The rest of the kernel of the 32 bit display: the picture goes through a line of sums that every
// element adds its light to
// The sums go up to the highest level of a channel: 255, or 31 for a picture of 16 bits
void blendChannel(int32 &channel, int32 level, int32 weight, int32 top) {
	if (level)
		channel += multiply(multiply(weight, level), top - channel) >> 16;
}

void blend(Light &light, const Element &element, int32 weight, int32 top) {
	blendChannel(light.red, element.red, weight, top);
	blendChannel(light.green, element.green, weight, top);
	blendChannel(light.blue, element.blue, weight, top);
}

// The light that fills the solid part of a disc or a ring
void blendSolidChannel(int32 &channel, int32 level, int32 top) {
	if (level)
		channel += (int16)(multiply(level, top - channel) >> 8);
}

class LensFlareEffect : public EffectCodec {
public:
	explicit LensFlareEffect(Version version) : EffectCodec("Lens Flare", version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;

private:
	struct Picture {
		int width;
		int height;
		int centerColumn;
		int centerRow;
		Fixed size;
		Fixed brightness;
	};

	void readLong(const AtomContainer &parameters, AtomContainer::Atom lens, OSType type, int32 id, int32 defaultValue, int32 &value) const;
	ComponentResult buildElements(const EffectFrame &frame, const Picture &picture, Common::Array<Element> &elements) const;
};

void LensFlareEffect::readLong(const AtomContainer &parameters, AtomContainer::Atom lens, OSType type, int32 id, int32 defaultValue, int32 &value) const {
	const AtomContainer::Atom atom = parameters.findChildById(lens, type, id);
	if (!atom) {
		value = defaultValue;
		return;
	}

	// A number of the wrong size leaves the previous value
	uint32 number = (uint32)value;
	if (parameters.copyData(atom, &number, 4) >= 0)
		value = (int32)FROM_BE_32(number);
}

ComponentResult LensFlareEffect::buildElements(const EffectFrame &frame, const Picture &picture, Common::Array<Element> &elements) const {
	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom lens = parameters.findChildById(0, kTagLens, 1);
	const int32 flareCount = (int32)parameters.countChildren(lens, kTagType);

	// The unit of the sizes of the flares is the longer side of the picture times the size of the
	// group, the aspect the step of the anamorphic flares
	Fixed scaledSize;
	Fixed aspect;
	if (picture.width <= picture.height) {
		scaledSize = fixMul(picture.height << 16, picture.size);
		aspect = fixRatio((int16)picture.width, (int16)picture.height);
	} else {
		scaledSize = fixMul(picture.width << 16, picture.size);
		aspect = fixRatio((int16)picture.height, (int16)picture.width);
	}

	// The offset from the light to the centre of the picture, along which the flares lie
	const Fixed halfWidth = (picture.width / 2) << 16;
	const Fixed halfHeight = (picture.height / 2) << 16;
	const Fixed lightOffsetX = halfWidth - (picture.centerColumn << 16);
	const Fixed lightOffsetY = halfHeight - (picture.centerRow << 16);

	// The numbers of one flare go on to the next one when the sample does not set them
	Element element;
	memset(&element, 0, sizeof(element));
	uint16 flareColor[3] = {0, 0, 0};
	Fixed randomizedBrightness = 0;

	for (int32 flare = 1; flare <= flareCount; flare++) {
		const AtomContainer::Atom anamorphicAtom = parameters.findChildById(lens, kTagAnamorphic, flare);
		bool anamorphic = false;
		if (anamorphicAtom) {
			uint32 number = (uint32)element.anamorphic;
			if (parameters.copyData(anamorphicAtom, &number, 4) >= 0)
				element.anamorphic = (int32)FROM_BE_32(number);

			anamorphic = element.anamorphic != 0;
		} else {
			element.anamorphic = 0;
		}

		element.aspect = anamorphic ? aspect : 0x10000;

		readLong(parameters, lens, kTagRepeats, flare, 1, element.repeatCount);
		if (frame.version >= kVersion5_02) {
			// A seed of 0 asks for a different picture each time: the time of the day is the seed
			const AtomContainer::Atom seedAtom = parameters.findChildById(lens, kTagSeed, flare);
			if (seedAtom) {
				uint32 number = element.seed;
				if (parameters.copyData(seedAtom, &number, 4) >= 0)
					element.seed = FROM_BE_32(number);

				if (element.seed == 0)
					element.seed = secondsSince1904();
			} else {
				element.seed = 500;
			}
		} else {
			int32 seed = (int32)element.seed;
			readLong(parameters, lens, kTagSeed, flare, 500, seed);
			element.seed = (uint32)seed;
		}

		readLong(parameters, lens, kTagPoints, flare, 1, element.pointCount);
		readLong(parameters, lens, kTagType, flare, 1, element.type);
		readLong(parameters, lens, kTagFlareBrightness, flare, 0x10000, element.brightness);
		element.brightness = fixMul(picture.brightness, element.brightness);

		// The colour is three 16 bit numbers, white when the sample has none
		const AtomContainer::Atom colorAtom = parameters.findChildById(lens, kTagColor, flare);
		if (colorAtom) {
			byte color[6];
			if (parameters.copyData(colorAtom, color, 6) >= 0) {
				for (int i = 0; i < 3; i++)
					flareColor[i] = READ_BE_UINT16(color + 2 * i);
			}
		} else {
			flareColor[0] = flareColor[1] = flareColor[2] = 0xFFFF;
		}

		element.baseRed = flareColor[0];
		element.baseGreen = flareColor[1];
		element.baseBlue = flareColor[2];
		element.red = colorLevel(flareColor[0], element.brightness);
		element.green = colorLevel(flareColor[1], element.brightness);
		element.blue = colorLevel(flareColor[2], element.brightness);

		readLong(parameters, lens, kTagFlareSize, flare, 0x8000, element.size);
		element.baseSize = element.size;
		readLong(parameters, lens, kTagLocationX, flare, 0, element.locationX);
		readLong(parameters, lens, kTagLocationY, flare, 0, element.locationY);
		readLong(parameters, lens, kTagSecondSize, flare, 0, element.secondSize);
		element.size = fixMul(scaledSize, element.size);

		if (element.type == kStar) {
			element.starHalfStep = fixRatio(1, (int16)(2 * element.pointCount));
			element.starQuarterStep = fixRatio(1, (int16)(4 * element.pointCount));
			element.starScale = (int32)((uint32)element.pointCount << 18);
			element.secondSize += 0x8000;
			element.inverseSize = fixDiv(0x10000, element.size);
		} else if (element.type == kPetals) {
			element.pointCount += 2;
			element.locationX = fixMul(element.locationX >> 1, 205888);
			element.petalAngleStep = fixDiv(205888, (int32)((uint32)element.pointCount << 16));
			element.petalDoubleStep = fixMul(0x20000, element.petalAngleStep);
			const Fract cosine = synthFracCos(element.petalAngleStep);
			element.petalCosine = fixDiv(0x10000, (cosine + 0x2000) >> 14);
			Fixed secondSize = element.secondSize;
			if (secondSize < 2) {
				secondSize = 2;
				element.secondSize = 2;
			}

			element.secondSize = fixDiv(secondSize, 0x20000);
			element.petalFalloff = fixDiv(0x10000, 0x10000 - element.secondSize);
			element.inverseSize = fixDiv(0x10000, element.size);
		} else {
			element.locationX = fixMul(scaledSize, element.locationX);
			element.secondSize = fixMul(scaledSize, element.secondSize);
			element.size += element.secondSize + element.locationX;
			element.inverseSize = fixDiv(0x10000, element.size - element.secondSize - element.locationX);
		}

		element.baseLocationY = element.locationY;
		element.seed *= 1245301u;
		nextRandom(element.seed);

		// The first one is the flare as the sample gives it and each repeat takes a new place,
		// colour, brightness and size around it
		const uint capacity = (uint)flareCount * kElementsPerFlare;
		int32 repeatsLeft = element.repeatCount--;
		while (repeatsLeft != 0) {
			const Fixed location = element.locationY;
			element.centerX = (int16)((uint32)(halfWidth + fixMul(location, lightOffsetX)) >> 16);
			element.centerY = (int16)((uint32)(halfHeight + fixMul(location, lightOffsetY)) >> 16);

			// The original does not stop at the end of the room it made: what does not fit is left
			// out
			if (elements.size() < capacity)
				elements.push_back(element);
			else
				break;

			if (element.repeatCount != 0) {
				int32 range = element.baseLocationY;
				if (range < 0)
					range = -range;

				// The original divides by zero when the flare does not have a place to vary
				const int32 span = (int32)(2u * (uint32)range);
				if (span == 0)
					return kCodecBadDataErr;

				int32 offset;
				do {
					offset = (int32)(nextRandom(element.seed) & 0x7FFFFFFFu) % span;
					element.locationY = offset - range;
				} while (offset == range);

				flareColor[0] = randomColor(element.seed, element.baseRed);
				flareColor[1] = randomColor(element.seed, element.baseGreen);
				flareColor[2] = randomColor(element.seed, element.baseBlue);

				Fixed brightness;
				const Fixed halfBrightness = fixMul(element.brightness, 0x8000);
				if (halfBrightness) {
					const int32 modulus = halfBrightness < 0 ? -halfBrightness : halfBrightness;
					const int32 random = (int32)nextRandom(element.seed);
					brightness = element.brightness + random % modulus;
					randomizedBrightness = CLIP<Fixed>(brightness, 0, 0x20000);
					brightness = randomizedBrightness;
				} else {
					brightness = randomizedBrightness;
				}

				if (!picture.brightness) {
					brightness = 0;
					randomizedBrightness = 0;
				}

				element.red = colorLevel(flareColor[0], brightness);
				element.green = colorLevel(flareColor[1], brightness);
				element.blue = colorLevel(flareColor[2], brightness);

				Fixed size;
				const Fixed quarterSize = fixMul(element.baseSize, 0x4000);
				if (quarterSize) {
					const int32 modulus = quarterSize < 0 ? -quarterSize : quarterSize;
					const int32 random = (int32)nextRandom(element.seed);
					size = CLIP<Fixed>(element.baseSize + random % modulus, 0, 0x20000);
					element.size = size;
				} else {
					size = element.size;
				}

				const Fixed scaled = fixMul(scaledSize, size);
				element.size = scaled;
				if (element.type != kStar && element.type != kPetals)
					element.size = element.secondSize + element.locationX + scaled;

				element.inverseSize = fixDiv(0x10000, scaled);
			}

			repeatsLeft = element.repeatCount--;
		}
	}

	return kNoErr;
}

// What the element adds to a pixel that is at a given distance from its centre: the weight is the
// share of the element's light that the pixel takes, 0 to 256. A pixel is only given to the element
// when the distance is not more than its size.
void addElement(Light &light, Element &element, Fixed distance, int32 top) {
	switch (element.type) {
	case kDisc:
	case kSoftDisc: {
		const Fixed inner = element.locationX;
		if (distance < inner) {
			const Fixed depth = inner - distance;
			if (depth < 0x10000)
				blend(light, element, (0x10000 - depth) >> 8, top);
		} else {
			const Fixed outside = distance - inner;
			if (outside >= element.secondSize) {
				Fixed falloff = fixMul(element.size - inner - outside, element.inverseSize);
				if (element.type == kSoftDisc)
					falloff = fixMul(falloff, falloff);

				blend(light, element, falloff >> 8, top);
			} else {
				blendSolidChannel(light.red, element.red, top);
				blendSolidChannel(light.green, element.green, top);
				blendSolidChannel(light.blue, element.blue, top);
			}
		}

		break;
	}
	case kRing:
	case kSoftRing:
		if (element.size - element.secondSize - 0x10000 <= distance) {
			Fixed difference = distance - element.size;
			if (difference < 0)
				difference = -difference;

			if (difference > 0x10000)
				difference = 0x10000;

			blend(light, element, difference >> 8, top);
		} else if (distance >= element.locationX) {
			Fixed falloff = fixMul(distance - element.locationX, element.inverseSize);
			if (element.type == kSoftRing)
				falloff = fixMul(falloff, falloff);

			blend(light, element, falloff >> 8, top);
		}

		break;
	case kStar: {
		const Fixed angle = fixATan2(element.dx, element.dy);
		const Fixed angleScaled = fixMul(angle, 5215);
		const Fixed phase = 0x8000 - element.locationX + angleScaled;
		const int32 pointStep = fixDiv(phase, element.starHalfStep);
		const Fixed wholeSteps = fixMul(pointStep & (int32)0xFFFF0000, element.starHalfStep);
		Fixed offset = fixMul(phase - element.starQuarterStep - wholeSteps, element.starScale);
		if (offset < 0)
			offset = -offset;

		const Fixed square = fixMul(offset, offset);
		Fixed ray = (int32)(4u * (uint32)fixMul(square, element.secondSize)) - 196608;
		if (ray < 0)
			ray = 0;

		const Fixed radial = fixMul(distance, element.inverseSize);
		const Fixed radialSquare = fixMul(radial, radial);
		const Fixed level = CLIP<Fixed>(fixMul(0x10000 - radialSquare, ray), 0, 0x10000);
		blend(light, element, level >> 8, top);
		break;
	}
	case kPetals: {
		const Fixed angle = element.locationX + fixATan2(element.dx, element.dy);
		const int32 petalStep = fixDiv(angle, element.petalDoubleStep);
		const Fixed wholePetals = fixMul(petalStep & (int32)0xFFFF0000, element.petalDoubleStep);
		const Fract cosine = synthFracCos(angle - (element.petalAngleStep + wholePetals));
		const Fixed petal = fixMul((cosine + 0x2000) >> 14, element.petalCosine);
		const Fixed radial = fixMul(distance, element.inverseSize);
		const Fixed level = fixMul(radial, petal);
		if (level <= 0x10000) {
			Fixed weight = 0x10000;
			if (level >= element.secondSize)
				weight = 0x10000 - fixMul(level - element.secondSize, element.petalFalloff);

			blend(light, element, weight >> 8, top);
		}

		break;
	}
	default:
		break;
	}
}

// The first thing that is worked out for each element: the columns that it reaches and where the
// offset from its centre starts on the row
void placeElements(Common::Array<Element> &elements) {
	for (uint i = 0; i < elements.size(); i++) {
		Element &element = elements[i];
		const int32 halfWidth = (int16)((uint32)fixDiv(element.size, element.aspect) >> 16);
		element.right = halfWidth + element.centerX;
		element.left = element.centerX - halfWidth;
		element.startDx = -(int16)(element.size >> 16);
		if (element.left < 0)
			element.startDx = element.startDx - (int16)((uint32)fixMul((int32)((uint32)element.left << 16), element.aspect) >> 16);
	}
}

// The elements that a row crosses start their walk along it; the answer is whether there are any
bool startRow(Common::Array<Element> &elements, int row, int width) {
	bool crossesRow = false;
	for (uint i = 0; i < elements.size(); i++) {
		Element &element = elements[i];
		const int32 halfSize = (int16)(element.size >> 16);
		element.dx = element.startDx;
		element.visible = 0;
		element.fraction = 0;
		element.dy = element.centerY - row;
		if (element.dy <= halfSize && element.dy >= -halfSize && element.centerX + halfSize >= 0 && element.centerX - halfSize <= width) {
			element.visible = 1;
			crossesRow = true;
			element.distanceSquared = multiply(element.dx, element.dx) + multiply(element.dy, element.dy);
			element.distance = fixDiv(0x8000, fracSqrt((uint32)element.distanceSquared));
		}
	}

	return crossesRow;
}

// The light of one element along its columns of the row. The distance of each pixel from the centre
// is not worked out with a root every time: a step of the iteration that refines the reciprocal
// root follows the squared distance from pixel to pixel.
void addElementToRow(Light *row, Element &element, int width, int32 top) {
	const int32 firstColumn = MAX(element.left, 0);
	const int32 lastColumn = MIN(element.right, width - 1);
	if (firstColumn > lastColumn)
		return;

	Light *light = row + firstColumn;
	for (int32 remaining = lastColumn - firstColumn + 1; remaining; remaining--, light++) {
		element.fraction += element.aspect;
		if (element.fraction >= 0x10000) {
			const int32 previousDx = element.dx;
			element.distanceSquared += 2 * previousDx + 1;
			element.dx = previousDx + (int16)((uint32)element.fraction >> 16);
			element.fraction = (uint16)element.fraction;
		}

		Fixed distance;
		if (element.distanceSquared >= 5) {
			const Fixed half = element.distance >> 1;
			const Fixed product = fixMul(element.distance, multiply(element.distance, element.distanceSquared));
			const Fixed refined = fixMul(196608 - product, half);
			element.distance = refined;
			distance = multiply(refined, element.distanceSquared);
		} else {
			const int32 root = fracSqrt((uint32)element.distanceSquared);
			element.distance = fixDiv(0x8000, root);
			distance = root >> 1;
		}

		if (distance <= element.size)
			addElement(*light, element, distance, top);
	}
}

// A number of the sample that is neither a tween nor four bytes long stops the effect
bool numberIsReadable(const EffectFrame &frame, OSType type) {
	const AtomContainer::Atom atom = frame.parameters.findChildById(0, type, 1);
	if (!atom)
		return true;

	const OSType children = frame.version >= kVersion5_02 ? 0 : MKTAG('d', 'a', 't', 'a');
	if (frame.parameters.countChildren(atom, children) > 0)
		return true;

	uint32 size = 0;
	return frame.parameters.dataOf(atom, size) && size == 4;
}

// The effect asks for a picture of 32 bits for a display of 32 bits and one of 16 bits for the others, a palette included. A picture of 16 bits
// cannot be drawn into a display of 24 bits, so the picture that the ICM makes then is one of 32 bits
void LensFlareEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	const bool wide = destination == kPixel32BGRA || destination == kPixel32ARGB || destination == kPixel32ABGR || destination == kPixel32RGBA ||
		destination == kPixel24RGB || destination == kPixel24BGR;
	list.push_back(wide ? kPixel32BGRA : kPixel16LE555);
}

ComponentResult LensFlareEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	Graphics::Surface &out = frame.destination;

	if (!numberIsReadable(frame, kTagSize) || !numberIsReadable(frame, kTagBrightness) || !numberIsReadable(frame, kTagCenterX) ||
		!numberIsReadable(frame, kTagCenterY))
		return kCodecBadDataErr;

	Picture picture;
	picture.width = MIN(source.w, out.w);
	picture.height = MIN(source.h, out.h);

	picture.size = effectFixedParameter(frame, kTagSize, 0x10000, 0x10000);
	picture.brightness = effectFixedParameter(frame, kTagBrightness, 0x10000, 0x10000);
	const Fixed centerX = effectFixedParameter(frame, kTagCenterX, 0, 0);
	const Fixed centerY = effectFixedParameter(frame, kTagCenterY, 0, 0);
	picture.centerColumn = (int16)((picture.width >> 1) + (uint16)((uint32)fixMul(picture.width << 16, centerX) >> 16));
	picture.centerRow = (int16)((picture.height >> 1) + (uint16)((uint32)fixMul(picture.height << 16, centerY) >> 16));

	Common::Array<Element> elements;
	const ComponentResult result = buildElements(frame, picture, elements);
	if (result != kNoErr)
		return result;

	placeElements(elements);
	const bool words = out.format.bytesPerPixel == 2;
	const int32 top = words ? 31 : 255;
	Common::Array<Light> row;
	row.resize(picture.width);
	for (int y = 0; y < picture.height; y++) {
		const byte *from = static_cast<const byte *>(source.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		if (!startRow(elements, y, picture.width)) {
			memcpy(to, from, picture.width * (words ? 2 : 4));
			continue;
		}

		for (int x = 0; x < picture.width; x++) {
			if (words) {
				const uint32 pixel = READ_UINT16(from + x * 2);
				row[x].red = (pixel >> 10) & 0x1F;
				row[x].green = (pixel >> 5) & 0x1F;
				row[x].blue = pixel & 0x1F;
			} else {
				row[x].red = from[x * 4 + 2];
				row[x].green = from[x * 4 + 1];
				row[x].blue = from[x * 4];
			}
		}

		for (uint i = 0; i < elements.size(); i++) {
			if (elements[i].visible)
				addElementToRow(row.data(), elements[i], picture.width, top);
		}

		// Each channel stops at the top level above, but not below
		for (int x = 0; x < picture.width; x++) {
			const int32 red = MIN<int32>(row[x].red, top);
			const int32 green = MIN<int32>(row[x].green, top);
			const int32 blue = MIN<int32>(row[x].blue, top);
			if (words) {
				WRITE_UINT16(to + x * 2, (uint16)((uint32)blue | (((uint32)green | ((uint32)red << 5)) << 5)));
				continue;
			}

			const uint32 pixel = (uint32)blue | (((uint32)green | ((uint32)red << 8)) << 8);
			to[x * 4] = (byte)pixel;
			to[x * 4 + 1] = (byte)(pixel >> 8);
			to[x * 4 + 2] = (byte)(pixel >> 16);
			to[x * 4 + 3] = (byte)(pixel >> 24);
		}
	}

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createLensFlareEffect(Version version) {
	return new LensFlareEffect(version);
}

int32 effectFracSqrt(uint32 value) {
	return fracSqrt(value);
}

} // End of namespace QuickTimeModern
