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

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagPercent = MKTAG('p', 'c', 'n', 't');
const OSType kTagCenterX = MKTAG('x', 'c', 'n', 't');
const OSType kTagCenterY = MKTAG('y', 'c', 'n', 't');

// The formats that the effect writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel16BE555, kPixel32ARGB, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// The effect that draws its first source as if it were sucked into a point, or blown away from it ('mplo', and 'xplo' for the
// reverse), over its second source. The point is the centre of the picture moved by the fractions 'xcnt' and 'ycnt' of its size and
// the way goes with 'pcnt', from nothing to everything over the effect unless the sample gives it. Every pixel of the picture takes
// the pixel that is on the same line from the point, further out by the percent of the largest distance from the point to a corner
// (nearer in when the percent is negative, as in the reverse effect); a place that is not inside the first source shows the second
// one. With an accuracy above the normal one the four pixels around the place are mixed.
class ImplodeEffect : public EffectCodec {
public:
	ImplodeEffect(const char *name, Version version, bool reverse) : EffectCodec(name, version, 2), _reverse(reverse) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;

private:
	bool _reverse;
};

// How the polynomial that finds a root is made: the coefficients from the highest power
struct RootPolynomial {
	int count;
	double coefficient[7];
};

// One polynomial for every value of the top four bits of a number brought into the range 0.25 to 1 by a power of four, from 4 to 15
const RootPolynomial kRootPolynomials[12] = {
	{7, {-0.010928339744258985, 0.09007882204314203, -0.3250891353781684, 0.6805992356875007,
		-0.9531246636984823, 1.2799840729400123, 0.2384800081502547}},
	{7, {-0.0036023420313191436, 0.036302048947025115, -0.1602303651993466, 0.41041638147923665,
		-0.7034468028032136, 1.1566241445339338, 0.26393914023620985}},
	{7, {-0.0014323181048767235, 0.01706120113971307, -0.08903011953517206, 0.26966246591774534,
		-0.5466646263918349, 1.063325476682897, 0.2871127256819554}},
	{7, {-0.0006505401573178196, 0.00894207622568882, -0.05385376964908255, 0.18828096525187676,
		-0.440625998274682, 0.9895440410080819, 0.3085301966722644}},
	{7, {-0.0003263421918586132, 0.005084235596479734, -0.0347079669730303, 0.1375570642054688,
		-0.3649620525606085, 0.9292906263583479, 0.3285418390151674}},
	{7, {-0.00017682808272465563, 0.003079145324349185, -0.02349559935096939, 0.10409250104832404,
		-0.30873782055422616, 0.8788720670018485, 0.3473946948636346}},
	{7, {-0.00010189916204796072, 0.0019612370716677375, -0.01654192910972322, 0.08100988189726134,
		-0.26561129617194346, 0.8358719552956518, 0.36526991145287474}},
	{6, {0.00023658787256850523, -0.004371954919590136, 0.03518150194475435, -0.1684828503054063,
		0.7260247284481076, 0.41705921791749784}},
	{6, {0.00016251121490589077, -0.0032642943650862634, 0.028553827343136235, -0.1486467812015372,
		0.6963292318953405, 0.43484842278186825}},
	{6, {0.00011490932023333548, -0.002492833641059435, 0.023551089828900917, -0.13242059366998027,
		0.6700059171588514, 0.4519355980993017}},
	{6, {8.329210417060758e-05, -0.001940809223379902, 0.019694730472152214, -0.11894674468342,
		0.6464607842867067, 0.46839811100795614}},
	{6, {6.168623432867932e-05, -0.0015365135741524582, 0.016667852222240393, -0.10761309633002263,
		0.6252369593260274, 0.4842999327833289}}
};

// The square root of a number as a 17.15 number. The number is brought into the range 0.25 to 1 by a power of four, a polynomial gives
// the root there, and the result is read from the low bits of the double that is the sum of the polynomial and a power of two.
int32 fractionalRoot(uint32 value) {
	if (!value)
		return 0;

	double scale = 4194304.0;
	uint32 shifted = value;
	while ((shifted & 0xC0000000u) == 0) {
		scale = scale * 2.0;
		shifted <<= 2;
	}

	const double normalized = (double)shifted * 9.313225746154785e-10;
	const RootPolynomial &polynomial = kRootPolynomials[(shifted >> 28) - 4];

	// The operations are done one at a time and rounded to a double each
	volatile double accumulator = normalized;
	accumulator = accumulator * polynomial.coefficient[0];
	accumulator = accumulator + polynomial.coefficient[1];
	for (int i = 2; i < polynomial.count; i++) {
		accumulator = accumulator * normalized;
		accumulator = accumulator + polynomial.coefficient[i];
	}

	volatile double sum = accumulator;
	sum = sum + scale;
	const double stored = sum;
	uint64 bits;
	memcpy(&bits, &stored, sizeof(bits));
	return (int32)(uint32)bits;
}

int32 square(int32 value) {
	return (int32)((uint32)value * (uint32)value);
}

int32 product(int32 first, int32 second) {
	return (int32)((uint32)first * (uint32)second);
}

// The distance from the point to a corner as a 16.16 number
int32 cornerDistance(int32 deltaX, int32 deltaY) {
	return 2 * fractionalRoot((uint32)(square(deltaX) + square(deltaY)));
}

// One channel of a place between four pixels: the fractions are 16 bit
uint32 interpolate(uint32 c00, uint32 c10, uint32 c01, uint32 c11, uint32 fractionX, uint32 fractionY) {
	const uint32 top = ((0x10000u - fractionX) * c00 + fractionX * c10) >> 16;
	const uint32 bottom = ((0x10000u - fractionX) * c01 + fractionX * c11) >> 16;
	return ((0x10000u - fractionY) * top + fractionY * bottom) >> 16;
}

uint32 pixelAt(const Graphics::Surface &surface, int x, int y) {
	const byte *pixel = static_cast<const byte *>(surface.getBasePtr(x, y));
	return surface.format.bytesPerPixel == 2 ? READ_UINT16(pixel) : READ_LE_UINT32(pixel);
}

void putPixel(Graphics::Surface &surface, int x, int y, uint32 value) {
	byte *pixel = static_cast<byte *>(surface.getBasePtr(x, y));
	if (surface.format.bytesPerPixel == 2)
		WRITE_UINT16(pixel, (uint16)value);
	else
		WRITE_LE_UINT32(pixel, value);
}

// The four pixels around the place (x, y) with the fractions of the position inside them, mixed channel by channel
uint32 mixedPixel(const Graphics::Surface &source, int x, int y, uint32 fractionX, uint32 fractionY) {
	const bool hasRight = x + 1 < source.w;
	const bool hasBelow = y + 1 < source.h;
	const uint32 c00 = pixelAt(source, x, y);
	const uint32 c10 = hasRight ? pixelAt(source, x + 1, y) : c00;
	const uint32 c01 = hasBelow ? pixelAt(source, x, y + 1) : c00;
	const uint32 c11 = hasBelow ? (hasRight ? pixelAt(source, x + 1, y + 1) : c01) : c10;

	if (source.format.bytesPerPixel == 2) {
		// The channels of a pixel of 16 bits have 5 bits, the green one 6 in the 565 pixels; the top bit of a 555 pixel is lost
		const bool green6 = source.format.gBits() == 6;
		const int greenBits = green6 ? 6 : 5;
		const int redShift = 5 + greenBits;
		const uint32 greenMask = (1u << greenBits) - 1;
		const uint32 blue = interpolate(c00 & 0x1F, c10 & 0x1F, c01 & 0x1F, c11 & 0x1F, fractionX, fractionY);
		const uint32 green = interpolate((c00 >> 5) & greenMask, (c10 >> 5) & greenMask, (c01 >> 5) & greenMask, (c11 >> 5) & greenMask, fractionX,
			fractionY);
		const uint32 red = interpolate((c00 >> redShift) & 0x1F, (c10 >> redShift) & 0x1F, (c01 >> redShift) & 0x1F, (c11 >> redShift) & 0x1F,
			fractionX, fractionY);
		return blue | (green << 5) | (red << redShift);
	}

	uint32 mixed = 0;
	for (int shift = 0; shift < 32; shift += 8) {
		const uint32 channel = interpolate((c00 >> shift) & 0xFF, (c10 >> shift) & 0xFF, (c01 >> shift) & 0xFF, (c11 >> shift) & 0xFF, fractionX,
			fractionY);
		mixed |= channel << shift;
	}

	return mixed;
}

struct ImplodeView {
	const Graphics::Surface *source;
	const Graphics::Surface *background;
	int centerX;
	int centerY;
	Fixed percent;
	bool mixed;
};

// How far a pixel takes its colour from, as a 16.16 number: the percent of the largest distance from the point to a corner
Fixed travel(const ImplodeView &view, int width, int height) {
	const int32 farX = width - view.centerX;
	const int32 farY = height - view.centerY;
	int32 radius = cornerDistance(view.centerX, view.centerY);
	radius = MAX(radius, cornerDistance(view.centerX, farY));
	radius = MAX(radius, cornerDistance(farX, view.centerY));
	radius = MAX(radius, cornerDistance(farX, farY));
	return fixMul(view.percent, radius);
}

// One row of the picture. The factor that turns the offset of a pixel from the point into the distance it travels, the percent of the
// largest distance over the distance of the pixel, is found for the next pixel from the one before it (a step of the iteration for the
// inverse root) and found again from the root where the pixel is near the point.
void implodeRow(const ImplodeView &view, int y, Fixed left, Graphics::Surface &out, int width) {
	const int height = view.source->h;
	const bool endOfEffect = view.percent == 0x10000;
	int32 lowerBound = 0;
	if (left < 0)
		lowerBound = fixMul(left >> 8, left >> 8);

	int32 dx = -view.centerX;
	const int32 dy = y - view.centerY;
	int32 radiusSquared = square(dx) + square(dy);
	int32 scale = fixDiv(0x8000, fractionalRoot((uint32)radiusSquared));
	uint32 fractionX = 0;
	uint32 fractionY = 0;
	for (int x = 0; x < width; x++) {
		int32 sourceX = -1;
		int32 sourceY = 0;
		if (radiusSquared >= lowerBound) {
			const int32 factor = fixMul(left, scale);
			const int32 productX = product(factor, dx);
			const int32 productY = product(dy, factor);
			fractionX = (uint16)productX;
			fractionY = (uint16)productY;
			sourceX = (productX >> 16) + x;
			sourceY = (productY >> 16) + y;
		}

		uint32 pixel;
		if (sourceX < 0 || sourceY < 0 || width <= sourceX || height <= sourceY || endOfEffect)
			pixel = pixelAt(*view.background, x, y);
		else if (view.mixed)
			pixel = mixedPixel(*view.source, sourceX, sourceY, fractionX, fractionY);
		else
			pixel = pixelAt(*view.source, sourceX, sourceY);

		putPixel(out, x, y, pixel);

		const int32 previousDx = dx++;
		const bool nearPoint = radiusSquared < 5;
		radiusSquared += 2 * previousDx + 1;
		if (nearPoint) {
			scale = fixDiv(0x8000, fractionalRoot((uint32)radiusSquared));
		} else {
			const Fixed squared = fixMul(scale, product(radiusSquared, scale));
			scale = fixMul(196608 - squared, scale >> 1);
		}
	}
}

void ImplodeEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult ImplodeEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	const Graphics::Surface &background = *frame.sources[1];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(MIN(source.w, background.w), out.w);
	const int height = MIN(MIN(source.h, background.h), out.h);

	// A parameter that is not a number stops the frame
	if (!effectNumberParameterIsValid(frame, kTagPercent) || !effectNumberParameterIsValid(frame, kTagCenterX) ||
		!effectNumberParameterIsValid(frame, kTagCenterY))
		return kParamErr;

	ImplodeView view;
	view.source = &source;
	view.background = &background;
	view.percent = effectFixedParameter(frame, kTagPercent, 0, 0x10000);
	if (_reverse)
		view.percent = -view.percent;

	const Fixed centerX = effectFixedParameter(frame, kTagCenterX, 0, 0);
	const Fixed centerY = effectFixedParameter(frame, kTagCenterY, 0, 0);
	view.centerX = (int16)((width >> 1) + (fixMul((int32)((uint32)width << 16), centerX) >> 16));
	view.centerY = (int16)((height >> 1) + (fixMul((int32)((uint32)height << 16), centerY) >> 16));
	view.mixed = frame.accuracy > 0x200;

	const Fixed left = travel(view, width, height);
	for (int y = 0; y < height; y++)
		implodeRow(view, y, left, out, width);

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createImplodeEffect(Version version) {
	return new ImplodeEffect("Implode", version, false);
}

EffectCodec *createExplodeEffect(Version version) {
	return new ImplodeEffect("Explode", version, true);
}

} // End of namespace QuickTimeModern
