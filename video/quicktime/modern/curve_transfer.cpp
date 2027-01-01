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

#include "video/quicktime/modern/curve_transfer.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/modern/shape_math.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace ShapeMath;

namespace {

// The spaces that the colours are made in: the low seven bits of the number of a space; bit 7 adds an alpha component, bits 8 to 11 say how many
// bits each component has when the colour is packed into one number
enum Space {
	kNoSpace = 0,
	kRgbSpace = 1,
	kCmykSpace = 2,
	kHsvSpace = 3,
	kHlsSpace = 4,
	kGraySpace = 10,
	kIndexedSpace = 11,
	kAlphaFlag = 0x80,
	kRgbAlphaSpace = 0x81,
	kGrayAlphaSpace = 0x8A,
	kPixel16Space = 0x501,  // a 16 bit pixel, 5 bits for each of the three components
	kPixel32Space = 0x801   // a 32 bit pixel, 8 bits for each of the three components
};

enum SpaceClass {
	kClassNone = 0,
	kClassRgb = 1,
	kClassCmyk = 2,
	kClassCie = 6
};

// The components that a space has
const int8 kComponentCount[12] = {4, 3, 4, 3, 3, 3, 3, 3, 3, 3, 1, 1};

int spaceClass(uint32 space) {
	static const int kClasses[12] = {1, 1, 2, 1, 1, 6, 6, 6, 6, 6, 1, 1};
	const uint32 index = space & 0x7F;
	return index < 12 ? kClasses[index] : kClassNone;
}

int packedCount(uint32 space) {
	switch (space & 0x7F) {
	case 0:
	case 2:
		return 4;
	case 1:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
		return 3;
	case 0xA:
	case 0xB:
		return 1;
	default:
		return 0;
	}
}

// A packed colour has all its components in one number: unpack it into 16 bit components, each repeated to fill its 16 bits
uint32 unpackComponents(uint32 packed, uint16 *components, uint32 space) {
	uint32 result = (byte)space;
	int count = packedCount(space);
	if ((space & 0x7F) == 2)
		result = space & 0x7F;

	int alphaIndex = -1;
	int bits = (space >> 8) & 0xF;
	if (!bits)
		bits = 16;

	if ((result & 0x80u) != 0) {
		if ((space & 0x1000) != 0)
			alphaIndex = count;
		else
			++count;
	}

	if (count > 4)
		count = 4;

	uint32 value = packed;
	for (int i = count - 1; i >= 0; i--) {
		uint16 word = (uint16)((uint16)value << (16 - bits));
		for (int shift = bits; shift < 16; shift *= 2)
			word |= (uint16)(word >> shift);

		components[i] = word;
		value >>= bits;
	}

	if (alphaIndex >= 0 && alphaIndex < 4) {
		uint16 word = (uint16)((uint16)value << (16 - bits));
		for (int shift = bits; shift < 16; shift *= 2)
			word |= (uint16)(word >> shift);

		components[alphaIndex] = word;
	}

	return result;
}

uint32 packComponents(const uint16 *components, uint32 space) {
	int count = packedCount(space);
	bool hasAlpha = (int8)space < 0;
	if ((space & 0x7F) == 2)
		hasAlpha = false;

	int bits = (space >> 8) & 0xF;
	if (!bits)
		bits = 16;

	uint32 result = 0;
	if (hasAlpha) {
		if ((space & 0x1000) != 0)
			result = (uint16)((count < 4 ? components[count] : 0) >> (16 - bits));
		else
			++count;
	}

	if (count > 4)
		count = 4;

	for (int i = 0; i < count; i++)
		result = (uint32)((uint16)(components[i] >> (16 - bits)) | (result << bits));

	return result;
}

void hsvToRgb(const uint16 *hsv, uint16 *rgb) {
	const uint16 saturation = hsv[1];
	if (!saturation) {
		rgb[0] = rgb[1] = rgb[2] = hsv[2];
		return;
	}

	const uint16 value = hsv[2];
	const int32 hueScaled = 6 * (int32)hsv[0];
	const int32 product = fixedMultiply(saturation, value);
	const int16 scaledSaturation = (int16)product;
	const int16 sextantStep = (int16)fixedMultiply(product, (uint16)hueScaled);
	const uint16 low = (uint16)(value - scaledSaturation);
	const uint16 falling = (uint16)(value - sextantStep);
	const uint16 rising = (uint16)(value + sextantStep - scaledSaturation);

	switch (hueScaled >> 16) {
	case 1:
		rgb[0] = falling;
		rgb[1] = value;
		rgb[2] = low;
		break;
	case 2:
		rgb[0] = low;
		rgb[1] = value;
		rgb[2] = rising;
		break;
	case 3:
		rgb[0] = low;
		rgb[1] = falling;
		rgb[2] = value;
		break;
	case 4:
		rgb[0] = rising;
		rgb[1] = low;
		rgb[2] = value;
		break;
	case 5:
		rgb[0] = value;
		rgb[1] = low;
		rgb[2] = falling;
		break;
	default:
		rgb[0] = value;
		rgb[1] = rising;
		rgb[2] = low;
		break;
	}
}

uint16 clampWord(int32 value) {
	return (uint16)CLIP<int32>(value, 0, 0xFFFF);
}

void hlsToRgb(uint16 *hls, uint16 *rgb) {
	const int32 lightness = hls[1];
	const int32 saturation = hls[2];
	int32 upper;
	int32 scaled;
	if ((uint16)lightness > 0x8000u) {
		scaled = fixedMultiply(0xFFFF - lightness, saturation);
		upper = lightness + scaled;
	} else {
		scaled = fixedMultiply(lightness, saturation);
		upper = lightness + scaled;
	}

	const int32 lower = lightness - scaled;
	const int32 ratio = upper ? fixedDivide(upper - lower, upper) : 0;
	hls[2] = clampWord(ratio);
	hls[1] = clampWord(upper);
	SWAP(hls[1], hls[2]);
	hsvToRgb(hls, rgb);
}

void rgbToHsv(const uint16 *rgb, uint16 *hsv) {
	int32 minimum = MIN(rgb[0], MIN(rgb[1], rgb[2]));
	const int32 maximum = MAX(rgb[0], MAX(rgb[1], rgb[2]));
	hsv[2] = (uint16)maximum;
	const int32 range = maximum - minimum;
	int32 saturation = 0;
	if (maximum && (saturation = fixedDivide(range, maximum)) != 0) {
		if (saturation >= 0x10000)
			saturation = 0xFFFF;

		hsv[1] = (uint16)saturation;
		const int32 sextant = fixedMultiply(393216, range);
		if (maximum == rgb[0])
			hsv[0] = (uint16)fixedDivide((int32)rgb[1] - (int32)rgb[2], sextant);
		else if (maximum == rgb[1])
			hsv[0] = (uint16)(fixedDivide((int32)rgb[2] - (int32)rgb[0], sextant) + 21845);
		else
			hsv[0] = (uint16)(fixedDivide((int32)rgb[0] - (int32)rgb[1], sextant) - 21845);
	} else {
		hsv[0] = 0;
		hsv[1] = 0;
	}
}

void rgbToHls(const uint16 *rgb, uint16 *hls) {
	rgbToHsv(rgb, hls);
	const uint16 saturation = hls[1];
	const uint16 value = hls[2];
	hls[1] = value;
	hls[2] = saturation;
	if (!saturation)
		return;

	const int32 v = value;
	const int32 lower = v - fixedMultiply(v, saturation);
	const int32 half = fixedMultiply(0x8000, lower + v);
	const int32 divisor = half > 0x8000 ? 0x20000 - v - lower : lower + v;
	const int32 ratio = fixedDivide(v - lower, divisor);
	hls[1] = clampWord(half);
	hls[2] = clampWord(ratio);
}

int32 rgbToGray(const uint16 *rgb) {
	return (((rgb[1] + rgb[0] + 2 * rgb[2]) >> 2) + rgb[1] + rgb[1] + rgb[0]) >> 2;
}

void rgbToCmyk(uint16 *words) {
	const uint16 red = words[0];
	const uint16 green = words[1];
	const uint16 blue = words[2];
	const uint16 black = (uint16)(0xFFFF - MAX(red, MAX(green, blue)));
	words[3] = black;
	words[0] = (uint16)(0xFFFF - black - red);
	words[1] = (uint16)(0xFFFF - green - black);
	words[2] = (uint16)(0xFFFF - blue - black);
}

void cmykToRgb(uint16 *words) {
	const uint16 red = (uint16)(0xFFFF - words[0]);
	const uint16 green = (uint16)(0xFFFF - words[1]);
	const uint16 black = words[3];
	const uint16 blue = (uint16)(0xFFFF - words[2]);
	words[0] = black >= red ? 0 : (uint16)(red - black);
	words[1] = green <= black ? 0 : (uint16)(green - black);
	words[2] = blue <= black ? 0 : (uint16)(blue - black);
}

// The white point and the scales of the conversions to and from the CIE spaces. The conversion of a colour makes them all from one
// record: the white point is that of D50 (the Y component of it, one, does not fit a 16 bit number and is zero) and the rest is zero.
struct CieProfile {
	int16 whitePoint[3];
	int32 whiteU, whiteV;
	int32 normalizeScale[3];
	int32 denormalizeScale[3];
};

const CieProfile kCieProfile = {{-2348, 0, -11477}, 0, 0, {0, 0, 0}, {0, 0, 0}};

// The quotient of two numbers as a fraction of 16 bits, one bit after the other
uint32 fractionDivide16(uint32 dividend, uint32 divisor) {
	uint32 quotient = 1;
	do {
		quotient *= 2;
		dividend *= 2;
		if (divisor <= dividend) {
			dividend -= divisor;
			++quotient;
		}
	} while (quotient < 0x10000);

	return quotient - 0x10000;
}

// The cube root of a 16.16 number, three bits of the number for each bit of the root and then ten bits more
int32 cubeRoot(int32 value) {
	if (!value)
		return 0;

	const int32 magnitude = value < 0 ? -value : value;
	uint32 remainder = (uint32)(magnitude >> 30);
	int32 low = magnitude & 0x3FFFFFFF;
	uint32 trial = 1;
	int32 root = 0;
	for (int step = 9; step >= 0; step--) {
		if (remainder < trial) {
			trial = 4 * trial - (uint32)(6 * root) - 3;
		} else {
			const int32 doubledPlusTwo = 2 * root + 2;
			remainder -= trial;
			++root;
			trial = (uint32)(9 * doubledPlusTwo) + 4 * trial - 3;
		}

		root *= 2;
		const int32 carry = low >> 27;
		low = 8 * (low & 0x7FFFFFF);
		remainder = (uint32)carry + 8 * remainder;
	}

	int shift = 0;
	int budget = 10;
	while (remainder) {
		if (!budget--)
			break;

		shift += 3;
		if (remainder < trial) {
			trial = (trial >> 1) - (uint32)((6 * root + 3) >> shift);
		} else {
			const int32 doubledPlusTwo = 2 * root + 2;
			remainder -= trial;
			++root;
			trial = (uint32)((9 * doubledPlusTwo - 3) >> shift) + (trial >> 1);
		}

		root *= 2;
	}

	int32 result;
	if (remainder) {
		// A quotient by zero stops the original, which here has no remainder to add
		if ((uint16)trial)
			result = (int32)((remainder << 10) / (uint16)trial + (uint32)root * 1024u);
		else
			result = (int32)((uint32)(root + 1) << 10);
	} else {
		result = (int32)((uint32)root << (budget + 10));
	}

	return value < 0 ? -result : result;
}

const int32 kGammaInput[9] = {0, 0x2000, 0x4000, 24576, 0x8000, 40960, 49152, 57344, 0x10000};
const int32 kGammaDecoded[9] = {0, 676, 3104, 7574, 14263, 23303, 34803, 48854, 0x10000};
const int32 kGammaEncoded[9] = {0, 25467, 34899, 41962, 47824, 52930, 57503, 61677, 0x10000};

// The gamma of the YIQ space: a line from each point of a table to the next
int32 gammaCurve(int32 value, const int32 *output) {
	if (value > 0x10000)
		return 0x10000;

	if (value < 0)
		return 0;

	int segment = 0;
	if (value > 0x2000) {
		do {
			++segment;
		} while (kGammaInput[segment + 1] < value);
	}

	return (((value - kGammaInput[segment]) * (output[segment + 1] - output[segment])) >> 13) + output[segment];
}

void yxyToXyz(const uint16 *yxy, uint16 *xyz) {
	xyz[1] = (uint16)(yxy[0] >> 1);
	const uint32 quotient = fractionDivide16((uint32)(yxy[0] >> 2), (uint32)yxy[2]);
	if ((int32)(4 * quotient) >= 262140) {
		xyz[0] = xyz[1] = xyz[2] = 0;
		return;
	}

	const int32 scaled = (int32)(4 * quotient) >> 2;
	xyz[0] = (uint16)(((uint32)scaled * (uint32)yxy[1]) >> 15);
	xyz[2] = (uint16)(((uint32)scaled * (uint32)(0xFFFF - (int32)yxy[1] - (int32)yxy[2])) >> 15);
}

void luvToXyz(const uint16 *luv, uint16 *xyz, const CieProfile &profile) {
	const uint32 lightness = luv[0];
	if (!lightness) {
		xyz[0] = xyz[1] = xyz[2] = 0;
		return;
	}

	uint32 cube;
	if (lightness <= 0x147B) {
		cube = 565 * lightness;
	} else {
		const uint32 root = (28247 * (lightness + 10486)) >> 15;
		cube = root * ((root * root) >> 16);
	}

	const uint32 y = (uint16)(((cube >> 16) * (uint32)(uint16)profile.whitePoint[1]) >> 16);
	xyz[1] = (uint16)y;
	const int32 u = (int32)luv[1] - 0x8000;
	const int32 v = (int32)luv[2] - 0x8000;
	int32 uPrime;
	if (u >= 0)
		uPrime = ((int32)(1613 * fractionDivide16((uint32)u, lightness)) >> 12) + profile.whiteU;
	else
		uPrime = profile.whiteU - ((int32)(1613 * fractionDivide16((uint32)(0x8000 - (int32)luv[1]), lightness)) >> 12);

	uint32 vPrime;
	if (v >= 0)
		vPrime = (uint32)(((int32)(1613 * fractionDivide16((uint32)v, lightness)) >> 12) + profile.whiteV);
	else
		vPrime = (uint32)(profile.whiteV - ((int32)(1613 * fractionDivide16((uint32)(-v), lightness)) >> 12));

	const int32 ratio = (int32)fractionDivide16(y, vPrime);
	int32 x;
	if (ratio >= 0xFFFF)
		x = (uint16)profile.whitePoint[0];
	else
		x = (int32)((uint32)uPrime * (uint32)((9 * ratio) >> 4)) >> 14;

	xyz[0] = (uint16)x;
	if (ratio >= 0xFFFF)
		xyz[2] = (uint16)profile.whitePoint[2];
	else
		xyz[2] = (uint16)((uint32)(3 * ratio) - (uint32)((10922 * (int32)xyz[0]) >> 15) - 5 * y);
}

void labToXyz(const uint16 *lab, uint16 *xyz, const CieProfile &profile) {
	const uint16 lightness = lab[0];
	if (!lightness) {
		xyz[0] = xyz[1] = xyz[2] = 0;
		return;
	}

	int32 fy;
	uint32 y;
	if (lightness <= 0x147B) {
		y = (565 * (uint32)lightness) >> 16;
		fy = (int32)(((510329 * y) >> 16) + 9037);
	} else {
		fy = (int32)((28247 * ((uint32)lightness + 10486)) >> 15);
		y = ((uint32)fy * (((uint32)fy * (uint32)fy) >> 16)) >> 16;
	}

	xyz[1] = (uint16)((y * (uint32)(uint16)profile.whitePoint[1]) >> 16);
	const uint32 fx = (uint32)(((33554 * ((int32)lab[1] - 0x8000)) >> 16) + fy);
	const uint32 fz = (uint32)(fy - ((20971 * ((int32)lab[2] - 0x8000)) >> 14));
	const uint32 whiteX = (uint16)profile.whitePoint[0];
	const uint32 whiteZ = (uint16)profile.whitePoint[2];
	if (fx <= 0x34F7)
		xyz[0] = (uint16)((whiteX * ((510329 * fx - 316875877u) >> 16)) >> 16);
	else
		xyz[0] = (uint16)((fx * ((fx * ((fx * whiteX) >> 16)) >> 16)) >> 16);

	if (fz <= 0x34F7)
		xyz[2] = (uint16)((whiteZ * ((510329 * fz - 316875877u) >> 16)) >> 16);
	else
		xyz[2] = (uint16)((fz * ((fz * ((fz * whiteZ) >> 16)) >> 16)) >> 16);
}

void yiqToXyz(const uint16 *yiq, uint16 *xyz, const CieProfile &profile) {
	const int32 u = (int32)yiq[1] - 0x8000;
	const int32 v = (int32)yiq[2] - 0x8000;
	const int32 green = ((-8892 * u) >> 14) + ((-21254 * v) >> 14) + (int32)yiq[0];
	const int32 blue = (int32)yiq[0] + ((55788 * v) >> 14) + ((-36229 * u) >> 14);
	const int32 r = gammaCurve(((31329 * u) >> 14) + ((20345 * v) >> 14) + (int32)yiq[0], kGammaDecoded) >> 1;
	const int32 g = gammaCurve(green, kGammaDecoded) >> 1;
	const int32 b = gammaCurve(blue, kGammaDecoded) >> 1;
	xyz[0] = (uint16)(((uint32)profile.denormalizeScale[0] * (uint32)(((19270 * r) >> 15) + ((5870 * g) >> 15) + ((6003 * b) >> 15))) >> 16);
	xyz[1] = (uint16)(((uint32)profile.denormalizeScale[1] * (uint32)(((9491 * r) >> 15) + ((3430 * b) >> 15) + ((19847 * g) >> 15))) >> 16);
	xyz[2] = (uint16)(((uint32)profile.denormalizeScale[2] * (uint32)(((33445 * b) >> 15) + ((2236 * g) >> 15))) >> 16);
}

// The colour in one of the CIE spaces (Yxy 5, XYZ 6, Luv 7, Lab 8, YIQ 9) as XYZ; a space that is none of them gives black
void cieToXyz(uint32 space, const uint16 *components, uint16 *xyz) {
	switch (space) {
	case 5:
		yxyToXyz(components, xyz);
		break;
	case 6:
		xyz[0] = components[0];
		xyz[1] = components[1];
		xyz[2] = components[2];
		break;
	case 7:
		luvToXyz(components, xyz, kCieProfile);
		break;
	case 8:
		labToXyz(components, xyz, kCieProfile);
		break;
	case 9:
		yiqToXyz(components, xyz, kCieProfile);
		break;
	default:
		break;
	}

	xyz[3] = 0xFFFF;
}

void xyzToYxy(const uint16 *xyz, uint16 *yxy) {
	const uint32 x = xyz[0];
	uint32 y = xyz[1];
	const uint32 sum = y + xyz[2] + x;
	if (!sum) {
		yxy[0] = yxy[1] = yxy[2] = 0;
		return;
	}

	if (y > 0x7FFF)
		y = 0x7FFF;

	yxy[0] = (uint16)((y & 1) + 2 * y);
	yxy[1] = (uint16)fractionDivide16(x, sum);
	yxy[2] = (uint16)fractionDivide16(y, sum);
}

void xyzToLuv(const uint16 *xyz, uint16 *luv, const CieProfile &profile) {
	const uint32 x = xyz[0];
	const uint32 y = xyz[1];
	const int32 z = xyz[2];
	const uint32 relativeY = fractionDivide16(y, (uint32)(uint16)profile.whitePoint[1]);
	uint32 lightness;
	if (relativeY <= 0x244)
		lightness = 591978 * relativeY;
	else
		lightness = ((uint32)(38010 * (cubeRoot((int32)(relativeY << 14)) >> 14)) >> 15) - 10483;

	const uint32 denominator = (x + 3 * ((uint32)z + 5 * y)) >> 3;
	const uint32 uPrime = fractionDivide16(x >> 1, denominator);
	const uint32 vPrime = fractionDivide16(y + (y >> 3), denominator);
	const int32 du = (int32)(uPrime - (uint32)profile.whiteU);
	const int32 dv = (int32)(vPrime - (uint32)profile.whiteV);
	luv[0] = (uint16)lightness;

	int32 uResult;
	if (du < 0x10000 && du > -65536)
		uResult = (int32)((uint32)du * (uint32)((int32)(1300 * lightness) >> 11)) >> 14;
	else
		uResult = du < 0x10000 ? 0x8000 : 0x7FFF;

	int32 vResult;
	if (dv < 0x10000 && dv > -65536)
		vResult = (int32)((uint32)dv * (uint32)((int32)(1300 * lightness) >> 11)) >> 14;
	else
		vResult = dv < 0x10000 ? 0x8000 : 0x7FFF;

	luv[1] = (uint16)(uResult + 0x8000);
	luv[2] = (uint16)(vResult + 0x8000);
}

void xyzToLab(const uint16 *xyz, uint16 *lab, const CieProfile &profile) {
	if (!xyz[1]) {
		lab[0] = lab[1] = lab[2] = 0;
		return;
	}

	const uint32 x = 2 * fractionDivide16(xyz[0] >> 1, (uint16)profile.whitePoint[0]);
	const uint32 y = 2 * fractionDivide16(xyz[1] >> 1, (uint16)profile.whitePoint[1]);
	const uint32 z = 2 * fractionDivide16(xyz[2] >> 1, (uint16)profile.whitePoint[2]);
	int32 fx;
	int32 fy;
	int32 fz;
	if (x <= 0x244)
		fx = (int32)(510321 * x + 9039);
	else
		fx = cubeRoot((int32)(x << 14)) >> 14;

	if (y <= 0x244) {
		lab[0] = (uint16)(2154 * y);
		fy = (int32)((510321 * y) >> 16) - 9039;
	} else {
		fy = cubeRoot((int32)(y << 14)) >> 14;
		lab[0] = (uint16)(((38010 * fy) >> 15) - 10483);
	}

	if (z <= 0x244)
		fz = (int32)(510321 * z + 9039);
	else
		fz = cubeRoot((int32)(z << 14)) >> 14;

	const int32 a = fx - fy;
	const int32 b = fy - fz;
	if (a >= 16777)
		lab[1] = 0xFFFF;
	else if (a <= -16777)
		lab[1] = 0;
	else
		lab[1] = (uint16)(((500 * a) >> 8) + 0x8000);

	if (b >= 41943)
		lab[2] = 0xFFFF;
	else if (b <= -41943)
		lab[2] = 0;
	else
		lab[2] = (uint16)(((200 * b) >> 8) + 0x8000);
}

void xyzToYiq(const uint16 *xyz, uint16 *yiq, const CieProfile &profile) {
	const uint32 y = ((uint32)profile.normalizeScale[1] * (uint32)xyz[1]) >> 16;
	const uint32 z = ((uint32)profile.normalizeScale[2] * (uint32)xyz[2]) >> 16;
	const uint32 x = ((uint32)xyz[0] * (uint32)profile.normalizeScale[0]) >> 16;
	const int32 g = ((int32)((uint32)-899 * z) >> 14) + ((int32)((uint32)63446 * y) >> 14) + ((int32)((uint32)-31249 * x) >> 14);
	const int32 b = ((int32)((uint32)2089 * x) >> 14) + ((int32)((uint32)32163 * z) >> 14) + ((int32)((uint32)-4243 * y) >> 14);
	const int32 r = gammaCurve(((int32)((uint32)-9746 * z) >> 14) + ((int32)((uint32)-18006 * y) >> 14) + ((int32)((uint32)64588 * x) >> 14),
		kGammaEncoded) >> 1;
	const int32 gEncoded = gammaCurve(g, kGammaEncoded) >> 1;
	const int32 bEncoded = gammaCurve(b, kGammaEncoded) >> 1;
	yiq[0] = (uint16)(((9794 * r) >> 14) + ((3751 * bEncoded) >> 14) + ((19222 * gEncoded) >> 14));
	yiq[1] = (uint16)(((-10545 * bEncoded) >> 15) + ((19529 * r) >> 15) + ((-8984 * gEncoded) >> 15) + 0x8000);
	yiq[2] = (uint16)(((-17125 * gEncoded) >> 15) + ((6929 * r) >> 15) + ((10196 * bEncoded) >> 15) + 0x8000);
}

// XYZ into one of the CIE spaces
void xyzToCie(uint16 *xyz, uint32 space, uint16 *components) {
	xyz[3] = 0xFFFF;
	switch (space) {
	case 5:
		xyzToYxy(xyz, components);
		break;
	case 6:
		components[0] = xyz[0];
		components[1] = xyz[1];
		components[2] = xyz[2];
		components[3] = xyz[3];
		break;
	case 7:
		xyzToLuv(xyz, components, kCieProfile);
		break;
	case 8:
		xyzToLab(xyz, components, kCieProfile);
		break;
	case 9:
		xyzToYiq(xyz, components, kCieProfile);
		break;
	default:
		break;
	}
}

// A matrix of 5 rows and 4 columns, row by row: the identity is a matrix that changes nothing, the last row moves the colours
int32 matrixElement(const int32 *matrix, int index) {
	return index >= 0 && index < 20 ? matrix[index] : 0;
}

int classifyMatrix(const int32 *matrix, int count, int code) {
	for (int row = 0; row < count; row++) {
		for (int column = 0; column < count; column++) {
			if (matrixElement(matrix, 4 * row + column) != (column == row ? 0x10000 : 0))
				return code;
		}
	}

	for (int translation = 0; translation < count; translation++) {
		if (matrixElement(matrix, translation + 16))
			return code;
	}

	return 0;
}

// The column of a matrix times the five numbers of a vector, as a 16.16 number
int32 dotColumn(const int32 *vector, const int32 *matrix, int column) {
	int64 sum = 0;
	for (int i = 0; i < 5; i++)
		sum += (int64)vector[i] * matrixElement(matrix, column + 4 * i);

	return wideDivide(sum, 0x10000);
}

} // End of anonymous namespace

CurveTransfer::CurveTransfer(QuickTime::Version version) : _version(version), _space(kRgbSpace), _flags(0), _analysis(0), _operation(kRgbSpace),
		_supported(true) {
	for (int i = 0; i < 20; i++)
		_sourceMatrix[i] = _deviceMatrix[i] = _resultMatrix[i] = 0;

	for (int i = 0; i < 4; i++)
		_component[i] = Component();
}

int CurveTransfer::componentCount(uint32 space) {
	if ((space & 0xF00) != 0)
		return (space & 0xF00) == 1280 ? 1 : 2;

	const int32 index = (int32)(space & ~0x80u);
	int result = index >= 0 && index < 12 ? kComponentCount[index] : 0;
	if ((space & 0x80) != 0)
		++result;

	return result;
}

void CurveTransfer::setup(const byte *data, uint32 size) {
	byte record[320];
	memset(record, 0, sizeof(record));
	memcpy(record, data, MIN<uint32>(size, sizeof(record)));

	_space = READ_BE_UINT32(record);
	const bool hasProfile = READ_UINT32(record + 8) != 0;
	for (int i = 0; i < 20; i++) {
		_sourceMatrix[i] = (int32)READ_BE_UINT32(record + 12 + 4 * i);
		_deviceMatrix[i] = (int32)READ_BE_UINT32(record + 92 + 4 * i);
		_resultMatrix[i] = (int32)READ_BE_UINT32(record + 172 + 4 * i);
	}

	// The flags are in the order of the machine, not big endian like the rest
	_flags = READ_LE_UINT32(record + 252);
	for (int i = 0; i < 4; i++) {
		const byte *entry = record + 256 + 16 * i;
		Component &component = _component[i];
		component.mode = entry[0];
		component.flags = entry[1];
		component.sourceMinimum = READ_BE_UINT16(entry + 2);
		component.sourceMaximum = READ_BE_UINT16(entry + 4);
		component.deviceMinimum = READ_BE_UINT16(entry + 6);
		component.deviceMaximum = READ_BE_UINT16(entry + 8);
		component.clampMinimum = READ_BE_UINT16(entry + 10);
		component.clampMaximum = READ_BE_UINT16(entry + 12);
		component.operand = READ_BE_UINT16(entry + 14);
	}

	analyze();
	if (hasProfile)
		_analysis |= 0x20;

	_supported = _space != kIndexedSpace;
}

// What the mode does to a colour: a bit for each matrix that is not the identity, and for the modes that are plain copies or exclusive ors over
// the whole range of the numbers, which need no arithmetic
void CurveTransfer::analyze() {
	const int count = componentCount(_space);
	int checked = (_flags & 4) != 0 ? 1 : count;
	const byte firstMode = _component[0].mode;
	uint32 result = _space != kRgbSpace ? 0x20 : 0;
	result |= (uint32)(classifyMatrix(_resultMatrix, count, 8) | classifyMatrix(_deviceMatrix, count, 4) | classifyMatrix(_sourceMatrix, count, 2));

	bool allCopies = false;
	if (firstMode == 1) {
		allCopies = true;
		for (int i = 0; i < checked; i++) {
			const Component &component = _component[i];
			if (!(component.mode == 1 && (component.flags & 2) == 0 && component.sourceMinimum == 0 && component.sourceMaximum == 0xFFFF &&
					component.deviceMinimum == 0 && component.deviceMaximum == 0xFFFF)) {
				allCopies = false;
				break;
			}
		}
	}

	if (allCopies)
		result |= 0x10;

	bool plainRange = false;
	if ((result & 0xE) == 0) {
		plainRange = true;
		for (int i = 0; i < checked; i++) {
			const Component &component = _component[i];
			if (!(component.sourceMinimum == 0 && component.deviceMinimum == 0 && component.clampMinimum == 0 && component.sourceMaximum == 0xFFFF &&
					component.deviceMaximum == 0xFFFF && component.clampMaximum == 0xFFFF && (component.flags & 3) == 0)) {
				plainRange = false;
				break;
			}
		}
	}

	if (plainRange) {
		bool sameMode = true;
		for (int i = 1; i < checked; i++) {
			if (_component[i].mode != firstMode) {
				sameMode = false;
				break;
			}
		}

		if (sameMode && firstMode == 1) {
			_analysis = result;
			_operation = 1;
			return;
		}

		if (sameMode && firstMode == 10) {
			_analysis = result | 0x20;
			_operation = 10;
			return;
		}
	}

	_analysis = result | 0x21;
	_operation = 3;
}

// Bring a colour into another space: unpack it, go through the RGB or CMYK components that the spaces share, and pack it again. The CIE
// spaces and the colour sets are not made.
bool CurveTransfer::convert(Color &color, uint32 targetSpace) {
	uint32 workSpace = color.space;
	if (workSpace == kIndexedSpace || targetSpace == kIndexedSpace)
		return false;

	if (workSpace != targetSpace) {
		Color work = color;
		if ((workSpace & 0xFF00) != 0) {
			uint32 packed = (uint32)work.component[0] | ((uint32)work.component[1] << 16);
			if ((workSpace & 0x500) != 0)
				packed = work.component[0];

			work.space = unpackComponents(packed, work.component, workSpace);
			workSpace = work.space;
		}

		const int sourceClass = spaceClass(workSpace);
		const int targetClass = spaceClass(targetSpace);
		uint16 converted[4] = {0, 0, 0, 0};
		if (sourceClass == (int)workSpace) {
			for (int i = 0; i < 4; i++)
				converted[i] = work.component[i];

			if (sourceClass != kClassCmyk && (workSpace & kAlphaFlag) == 0)
				converted[3] = 0xFFFF;
		} else if (sourceClass != kClassRgb) {
			cieToXyz(workSpace, work.component, converted);
		} else {
			switch (workSpace) {
			case kRgbAlphaSpace:
				for (int i = 0; i < 4; i++)
					converted[i] = work.component[i];

				break;
			case kHsvSpace:
				hsvToRgb(work.component, converted);
				break;
			case kHlsSpace:
				hlsToRgb(work.component, converted);
				break;
			case kGraySpace:
				converted[0] = converted[1] = converted[2] = work.component[0];
				break;
			case kGrayAlphaSpace:
				converted[0] = converted[1] = converted[2] = work.component[0];
				converted[3] = work.component[1];
				break;
			default:
				break;
			}

			if (workSpace != kRgbAlphaSpace)
				converted[3] = 0xFFFF;
		}

		if (sourceClass != targetClass) {
			if (sourceClass == kClassRgb && targetClass == kClassCmyk)
				rgbToCmyk(converted);
			else if (sourceClass == kClassCmyk && targetClass == kClassRgb)
				cmykToRgb(converted);
		}

		if (targetClass == (int)targetSpace || targetClass == kClassCmyk) {
			for (int i = 0; i < 4; i++)
				work.component[i] = converted[i];
		} else {
			const uint32 direct = targetSpace & 0xFFFF00FFu;
			work.space = direct;
			if (targetClass == kClassCie)
				xyzToCie(converted, direct, work.component);

			switch (direct) {
			case kRgbSpace:
			case kRgbAlphaSpace:
				for (int i = 0; i < 4; i++)
					work.component[i] = converted[i];

				break;
			case kHsvSpace:
				rgbToHsv(converted, work.component);
				break;
			case kHlsSpace:
				rgbToHls(converted, work.component);
				break;
			case kGraySpace:
				work.component[0] = (uint16)rgbToGray(converted);
				break;
			case kGrayAlphaSpace: {
				const int32 gray = (converted[1] + converted[1] + converted[0] + ((converted[1] + converted[0] + 2 * converted[2]) >> 2)) >> 2;
				const uint32 packed = (uint32)gray + ((uint32)converted[3] << 16);
				work.component[0] = (uint16)packed;
				work.component[1] = (uint16)(packed >> 16);
				break;
			}
			default:
				break;
			}
		}

		if ((targetSpace & 0xFF00) != 0) {
			const uint32 packed = packComponents(work.component, targetSpace);
			work.component[0] = (uint16)packed;
			if ((targetSpace & 0x500) == 0)
				work.component[1] = (uint16)(packed >> 16);
		}

		color = work;
	}

	color.space = targetSpace;
	return true;
}

// The pixel that the mode makes of the pixel of the picture and the colour of the shape
uint32 CurveTransfer::match(uint32 destination, uint32 color) const {
	if (!_supported)
		return destination;

	Color source;
	source.space = kPixel32Space;
	source.component[0] = (uint16)color;
	source.component[1] = (uint16)(color >> 16);
	source.component[2] = source.component[3] = 0;

	Color target;
	target.space = kPixel32Space;
	target.component[0] = (uint16)destination;
	target.component[1] = (uint16)(destination >> 16);
	target.component[2] = source.component[2];
	target.component[3] = source.component[3];

	apply(source, target);
	return (uint32)target.component[0] | ((uint32)target.component[1] << 16);
}

// A pair of 16 bit pixels is made one pixel after the other
uint32 CurveTransfer::matchPair(uint32 destination, uint32 color) const {
	if (!_supported)
		return destination;

	Color source;
	source.space = kPixel16Space;
	source.component[0] = (uint16)color;
	source.component[1] = source.component[2] = source.component[3] = 0;

	Color target;
	target.space = kPixel16Space;
	target.component[0] = (uint16)destination;
	target.component[1] = source.component[1];
	target.component[2] = source.component[2];
	target.component[3] = source.component[3];
	apply(source, target);
	const uint16 low = target.component[0];

	source.component[0] = (uint16)(color >> 16);
	target.space = kPixel16Space;
	target.component[0] = (uint16)(destination >> 16);
	target.component[1] = source.component[1];
	target.component[2] = source.component[2];
	target.component[3] = source.component[3];
	apply(source, target);
	return ((uint32)target.component[0] << 16) | low;
}

void CurveTransfer::apply(const Color &sourceColor, Color &destination) const {
	if (_operation == 1) {
		destination = sourceColor;
		convert(destination, kRgbSpace);
		return;
	}

	if (_operation == 10) {
		destination.component[0] ^= sourceColor.component[0];
		destination.component[1] ^= sourceColor.component[1];
		return;
	}

	const Color destinationOriginal = destination;
	Color source = sourceColor;
	if (!convert(source, _space) || !convert(destination, _space)) {
		destination = destinationOriginal;
		return;
	}

	const Color destinationConverted = destination;
	const int count = componentCount(_space);
	const uint32 flags = _analysis & 0xFF;

	// A colour key replaces the colour of the shape that matches it
	if (_component[0].mode == 7) {
		const int last = MIN(count, 4) - 1;
		int16 mask = (int16)(0xFFFFFFFFu << (16 - ((destinationOriginal.space >> 8) & 0xF)));
		if (!mask)
			mask = -1;

		int cursor = last;
		while (cursor >= 0 && !((source.component[cursor] ^ destinationConverted.component[cursor]) & (uint16)mask))
			--cursor;

		if (cursor >= 0) {
			int probe = last;
			while (probe >= 0 && !((destinationConverted.component[probe] ^ _component[probe].operand) & (uint16)mask))
				--probe;

			if (probe < 0) {
				for (int i = 0; i <= last; i++)
					destination.component[i] = source.component[i];
			}
		} else {
			for (int position = last; position >= 0; position--)
				destination.component[position] = _component[position].operand;
		}

		convert(destination, destinationOriginal.space);
		return;
	}

	int32 vectorA[5] = {0, 0, 0, 0, 0};
	int32 vectorB[5] = {0, 0, 0, 0, 0};
	int32 result[5] = {0, 0, 0, 0, 0};
	bool sourceInRange = true;
	bool deviceInRange = true;

	// The alpha that the modes that mix by alpha use: the one of the colours when the space has it, else opaque
	int32 sourceAlpha = 0xFFFF;
	int32 destinationAlpha = 0xFFFF;
	if (_space == kRgbAlphaSpace) {
		sourceAlpha = source.component[3];
		destinationAlpha = destinationConverted.component[3];
	} else if (_space == kGrayAlphaSpace) {
		sourceAlpha = source.component[1];
		destinationAlpha = destinationConverted.component[1];
	}

	const bool sourceMatrix = (flags & 2) != 0;
	if (sourceMatrix) {
		for (int i = 0; i < count && i < 4; i++)
			vectorA[i] = source.component[i];

		vectorA[4] = 0x10000;
		sourceAlpha = dotColumn(vectorA, &_sourceMatrix[0], 3);
	}

	const bool deviceMatrix = (flags & 4) != 0;
	if (deviceMatrix && (flags & 0x10) == 0) {
		vectorB[0] = (int32)((uint32)destinationConverted.component[0] | ((uint32)destinationConverted.component[1] << 16));
		vectorB[4] = 0x10000;
		destinationAlpha = dotColumn(vectorB, &_deviceMatrix[0], 3);
	}

	// The number that a component starts from if its mode makes none: the count of components from 4.1.2, the first number of the device
	// colour before
	int32 accumulator = _version >= kVersion4_12 ? (int32)count : vectorB[0];
	for (int index = 0; index < count; index++) {
		const Component &component = _component[index < 4 ? index : 0];
		int32 sourceValue = index < 4 ? source.component[index] : 0;
		int32 deviceValue = index < 4 ? destinationConverted.component[index] : 0;

		if (component.sourceMinimum > component.sourceMaximum) {
			if (component.sourceMinimum > sourceValue && component.sourceMaximum < sourceValue)
				sourceInRange = false;
		} else if (component.sourceMinimum > sourceValue || component.sourceMaximum < sourceValue) {
			sourceInRange = false;
		}

		bool deviceInside;
		if (component.deviceMinimum > component.deviceMaximum)
			deviceInside = component.deviceMinimum <= deviceValue || component.deviceMaximum >= deviceValue;
		else
			deviceInside = component.deviceMinimum <= deviceValue && component.deviceMaximum >= deviceValue;

		if (!deviceInside)
			deviceInRange = false;

		if (sourceMatrix)
			sourceValue = dotColumn(vectorA, &_sourceMatrix[0], index);

		if (deviceMatrix)
			deviceValue = dotColumn(vectorB, &_deviceMatrix[0], index);

		int32 firstAlpha;
		int32 secondAlpha;
		if ((component.flags & 2) != 0) {
			accumulator = sourceValue;
			firstAlpha = destinationAlpha;
			sourceValue = deviceValue;
			secondAlpha = sourceAlpha;
			deviceValue = accumulator;
		} else {
			firstAlpha = sourceAlpha;
			secondAlpha = destinationAlpha;
		}

		const int32 operand = component.operand;
		switch (component.mode) {
		case 0:
			accumulator = index < 4 ? destinationConverted.component[index] : 0;
			break;
		case 1:
			accumulator = sourceValue;
			break;
		case 2:
			accumulator = sourceValue + deviceValue;
			break;
		case 3:
			accumulator = multiplyDivide(sourceValue, operand, 0xFFFF) + multiplyDivide(deviceValue, 0xFFFF - operand, 0xFFFF);
			break;
		case 4: {
			int32 step = (uint16)operand;
			int32 difference = sourceValue - deviceValue;
			if (difference < 0) {
				difference = deviceValue - sourceValue;
				step = -(int32)(uint16)operand;
			}

			accumulator = difference >= operand ? step + deviceValue : sourceValue;
			break;
		}
		case 5:
			accumulator = MIN(deviceValue, sourceValue);
			break;
		case 6:
			accumulator = deviceValue <= sourceValue ? sourceValue : deviceValue;
			break;
		case 8:
			accumulator = sourceValue & deviceValue;
			break;
		case 9:
			accumulator = sourceValue | deviceValue;
			break;
		case 0xA:
			accumulator = sourceValue ^ deviceValue;
			break;
		case 0xB:
			accumulator = multiplyDivide(sourceValue, deviceValue, 0xFFFF);
			break;
		case 0xC:
			accumulator = deviceValue - multiplyDivide(sourceValue, deviceValue, 0xFFFF) + sourceValue;
			break;
		case 0xD:
			accumulator = deviceValue - 2 * multiplyDivide(sourceValue, deviceValue, 0xFFFF) + sourceValue;
			break;
		case 0xE: {
			const int32 unionAlpha = firstAlpha + secondAlpha - multiplyDivide(firstAlpha, secondAlpha, 0xFFFF);
			if (unionAlpha) {
				const int32 weighted = multiplyDivide(deviceValue, secondAlpha, 0xFFFF);
				const int32 remainder = multiplyDivide(sourceValue - weighted, firstAlpha, 0xFFFF);
				accumulator = multiplyDivide(weighted + remainder, 0xFFFF, unionAlpha);
			} else {
				accumulator = deviceValue;
			}

			break;
		}
		case 0xF:
			accumulator = deviceValue + multiplyDivide(firstAlpha, sourceValue - deviceValue, 0xFFFF);
			break;
		case 0x10: {
			const int32 product = multiplyDivide(firstAlpha, secondAlpha, 0xFFFF);
			const int32 divisor = secondAlpha - 2 * product + firstAlpha;
			if (divisor) {
				accumulator = multiplyDivide(secondAlpha, deviceValue, divisor) + multiplyDivide(firstAlpha, sourceValue, divisor) -
					multiplyDivide(product, deviceValue + sourceValue, divisor);
			} else {
				accumulator = deviceValue;
			}

			break;
		}
		case 0x11: {
			const int32 total = firstAlpha + secondAlpha;
			if (total)
				accumulator = multiplyDivide(sourceValue, firstAlpha, total) + multiplyDivide(deviceValue, secondAlpha, total);
			else
				accumulator = (sourceValue + deviceValue) / 2;

			break;
		}
		default:
			break;
		}

		result[index] = accumulator;
	}

	// A colour that is out of the ranges is left as it was
	if ((int)(_flags & 1) == (int)sourceInRange || (int)((_flags & 2) >> 1) == (int)deviceInRange) {
		destination = destinationOriginal;
	} else {
		if ((flags & 8) != 0) {
			result[4] = 0x10000;
			int32 moved[4];
			for (int i = 0; i < 4; i++)
				moved[i] = dotColumn(result, &_resultMatrix[0], i);

			for (int i = 0; i < 4; i++)
				result[i] = moved[i];
		}

		// A component that is not changed does not move the place that the next one is written to
		uint16 *output = destination.component;
		for (int i = 0; i < count && i < 4; i++) {
			const Component &component = _component[i];
			int32 value = result[i];
			const int32 clampMinimum = component.clampMinimum;
			const int32 clampMaximum = component.clampMaximum;
			if ((component.flags & 1) != 0)
				value = (uint16)result[i];

			if (clampMaximum >= clampMinimum) {
				*output = (uint16)CLIP<int32>(value, clampMinimum, clampMaximum);
			} else {
				if (value >= clampMinimum || value <= clampMaximum)
					continue;

				*output = (uint16)(((clampMinimum + clampMaximum) >> 1) <= value ? clampMinimum : clampMaximum);
			}

			output++;
		}
	}

	convert(destination, destinationOriginal.space);
}

} // End of namespace QuickTimeModern
