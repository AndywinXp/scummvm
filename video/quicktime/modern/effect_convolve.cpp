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
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/effect_convolve_cache.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagKernelSize = MKTAG('k', 's', 'i', 'z');
const OSType kTagAmount = MKTAG('k', 's', 'u', 'm');
const OSType kTagColor = MKTAG('c', 'o', 'l', 'z');
const OSType kTagCell = MKTAG('c', 'e', 'l', 'l');
const OSType kTagFirstCell = MKTAG('c', 'e', 'l', '1');
const OSType kTagGeneralSize = MKTAG('s', 'i', 'z', 'e');
const OSType kTagTransfer = MKTAG('M', 'T', 'F', ' ');
const OSType kTagAcutance = MKTAG('a', 'c', 'u', 't');

const OSType kKindGeneral = MKTAG('g', 'e', 'n', 'k');
const OSType kKindBlur = MKTAG('b', 'l', 'u', 'r');
const OSType kKindSharpen = MKTAG('s', 'h', 'r', 'p');
const OSType kKindEdge = MKTAG('e', 'd', 'g', 'e');
const OSType kKindEmboss = MKTAG('e', 'm', 'b', 's');

const int kMaxKernel = 15;
const int32 kOne = 0x10000;

// The formats that the effects write, and the ones that they ask for when the destination is none of them. The releases from 4.1.2 on
// ask for the 32 bit formats first
const OSType kWrittenFormats[] = {kPixel32ARGB, kPixel16BE555, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32ARGB, kPixel16BE555, 0};
const OSType kFallbackFormats3[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// The convolution of a picture with a square kernel ('genk', and 'blur', 'shrp', 'edge' and 'embs', which are
// kernels that the effect makes up from the size that the sample gives). A kernel is up to 15 x 15 weights, 16.16 numbers; a tap outside
// the picture reads the pixel at the centre of the kernel. The sums are 16.16 numbers too: the integer part of a sum is
// the value of the channel, cut to the range of the channel.
class ConvolveEffect : public EffectCodec {
public:
	ConvolveEffect(const char *name, Version version, OSType kind) : EffectCodec(name, version, 1), _kind(kind), _size(3), _luminance(false), _bias(0) {
		memset(_weights, 0, sizeof(_weights));
	}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;

private:
	OSType _kind;
	int _size;           // Weights along each side of the kernel.
	bool _luminance;     // The kernel works on the luminance of the pixels, which becomes the three channels.
	int32 _bias;         // 16.16 number added to the sums, times 255.
	int32 _weights[kMaxKernel][kMaxKernel];

	void clearKernel();
	void buildSharpenKernel(int32 size, int32 amount);
	void buildEdgeKernel(int32 size);
	void buildEmbossKernel(int32 size);
	void buildBlurKernel(int32 size, int32 amount);
	void readGeneralKernel(const EffectFrame &frame);
	void borderedPixels(bool *bordered, int width, int y, int height) const;
	void convolve(const Graphics::Surface &source, Graphics::Surface &out, int width, int height) const;
	void convolve16(const Graphics::Surface &source, Graphics::Surface &out, int width, int height) const;
	void renderCached(const EffectFrame &frame, const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 size) const;
};

// A parameter that is a 32 bit number in an atom of its own: the data is exactly four bytes or the parameter is as good as missing
uint32 readNumber(const AtomContainer &parameters, OSType type, int32 id, uint32 missing) {
	uint32 value;
	const AtomContainer::Atom atom = parameters.findChildById(0, type, id);
	if (!atom || parameters.copyData(atom, &value, 4) != 4)
		return missing;

	return FROM_BE_32(value);
}

bool readDouble(const AtomContainer &parameters, OSType type, double &value) {
	byte data[8];
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (!atom || parameters.copyData(atom, data, 8) != 8)
		return false;

	const uint64 bits = ((uint64)READ_BE_UINT32(data) << 32) | READ_BE_UINT32(data + 4);
	memcpy(&value, &bits, sizeof(value));
	return true;
}

// The sum of the weights of one side, 1 + 2 + ... + radius
int32 sumToRadius(int32 radius) {
	int32 sum = 0;
	for (int32 i = 1; i <= radius; i++)
		sum += i;

	return sum;
}

void ConvolveEffect::clearKernel() {
	memset(_weights, 0, sizeof(_weights));
}

// The weights are the ones of an edge kernel with the centre weight 2 * amount. Each ring has the weight i / (1 + 2 + ... + radius) of its
// distance i. The arms upwards and downwards stay on the neighbours of the centre: the weight of the last ring is the one that remains.
void ConvolveEffect::buildSharpenKernel(int32 size, int32 amount) {
	const int32 radius = (size - 1) / 2;
	clearKernel();

	_weights[radius][radius] = (int32)((uint32)amount * 2u);
	const Fixed scaled = fixDiv(amount, 0x40000);
	const Fixed negative = fixMul(-kOne, scaled);
	const int32 product = sumToRadius(radius) << 16;

	int32 numerator = kOne;
	for (int32 distance = 1; distance <= radius; distance++) {
		const Fixed weight = fixMul(fixDiv(numerator, product), negative);
		_weights[radius][radius - distance] = weight;
		_weights[radius + 1][radius] = weight;
		_weights[radius - 1][radius] = weight;
		_weights[radius][radius + distance] = weight;
		numerator += kOne;
	}
}

// As the sharpen kernel with the centre weight 4 and an amount of 1.
void ConvolveEffect::buildEdgeKernel(int32 size) {
	const int32 radius = (size - 1) / 2;
	clearKernel();

	_weights[radius][radius] = 0x40000;
	const Fixed scaled = fixDiv(0x40000, 0x40000);
	const Fixed negative = fixMul(-kOne, scaled);
	const int32 product = sumToRadius(radius) << 16;

	int32 numerator = kOne;
	for (int32 distance = 1; distance <= radius; distance++) {
		const Fixed weight = fixMul(fixDiv(numerator, product), negative);
		_weights[radius][radius - distance] = weight;
		_weights[radius + 1][radius] = weight;
		_weights[radius - 1][radius] = weight;
		_weights[radius][radius + distance] = weight;
		numerator += kOne;
	}
}

// The diagonal from the top left to the bottom right, with the weights of the edge kernel going from negative to positive; the sums
// are lifted by a fifth of the range.
void ConvolveEffect::buildEmbossKernel(int32 size) {
	_luminance = true;
	_bias = 26214;
	const int32 radius = (size - 1) / 2;
	clearKernel();

	const int32 product = sumToRadius(radius) << 16;
	int32 step = kOne;
	for (int32 distance = 1; distance <= radius; distance++) {
		const Fixed weight = fixMul(fixDiv(step, product), -kOne);
		step += kOne;
		_weights[radius - distance][radius - distance] = weight;
		_weights[radius + distance][radius + distance] = (int32)(0u - (uint32)weight);
	}
}

// Rings of equal weights that fall off towards the border, four times the first weight at the centre. The four arms of each ring start at
// the four neighbours of the centre and run along the diagonals of the kernel.
void ConvolveEffect::buildBlurKernel(int32 size, int32 amount) {
	const int32 radius = (size - 1) / 2;
	const int32 armLength = radius + 1;
	const Fixed scaledSize = fixMul(0x40000, size);
	const int32 centerWeight = fixDiv(amount, scaledSize + 0x80000);
	clearKernel();

	const int32 outerWeight = fixDiv(amount, 0x40000) - centerWeight;
	int32 sum = 0;
	for (int32 ring = 0; ring < radius; ring++) {
		for (int32 j = 0; j < armLength; j++)
			sum += radius + (armLength - j) - ring - 1;
	}

	// Index of the weights as a row and a column of the kernel; the centre is at (radius, radius)
	int32 topRight = 16 * radius + 15;
	int32 topLeft = 16 * radius - 1;
	int32 bottomLeft = 16 * radius - 15;
	int32 bottomRight = 16 * radius + 1;
	int32 scaledRing = radius << 17;
	int32 *weights = &_weights[0][0];

	for (int32 ring = 0; ring < radius; ring++) {
		int32 a = topRight;
		int32 b = topLeft;
		int32 c = bottomLeft;
		int32 d = bottomRight;
		int32 step = scaledRing;
		for (int32 arm = 0; arm < armLength; arm++) {
			const Fixed value = fixMul(outerWeight, fixDiv(step, sum << 16));
			step -= kOne;
			weights[c] = value;
			c -= 1;
			weights[b] = value;
			b += 15;
			weights[a] = value;
			a += 1;
			weights[d] = value;
			d -= 15;
		}

		scaledRing -= kOne;
		bottomLeft -= 15;
		topLeft -= 1;
		topRight += 15;
		bottomRight += 1;
	}

	_weights[radius][radius] = (int32)((uint32)centerWeight * 4u);
}

// A missing weight is 0, the one at the centre of the matrix 1.0. QuickTime 3 has a 3 x 3 kernel of the atoms 1 to 9, which go down the columns
// (the first is of a type that has a digit in it, so the atoms that the sample has for it are never found). QuickTime 4 has the size
// in an atom of its own and the weights row by row.
void ConvolveEffect::readGeneralKernel(const EffectFrame &frame) {
	clearKernel();
	if (frame.version >= kVersion4_12) {
		const int32 size = (int32)readNumber(frame.parameters, kTagGeneralSize, 1, 3);
		_size = CLIP<int32>(size, 0, kMaxKernel);
		int32 id = 1;
		for (int row = 0; row < _size; row++) {
			for (int column = 0; column < _size; column++, id++) {
				const bool centre = row == _size / 2 && column == _size / 2;
				_weights[row][column] = (int32)readNumber(frame.parameters, kTagCell, id, centre ? (uint32)kOne : 0u);
			}
		}

		return;
	}

	_size = 3;
	for (int32 id = 1; id <= 9; id++) {
		const int column = (id - 1) / 3;
		const int row = (id - 1) % 3;
		const OSType type = id == 1 ? kTagFirstCell : kTagCell;
		_weights[row][column] = (int32)readNumber(frame.parameters, type, id, id == 5 ? (uint32)kOne : 0u);
	}
}

// The weight of a channel value in a sum is a 16.16 number times the value; the sum is cut to the range of the channel after the bias is added.
int32 channelOfSum(int32 sum, int32 biasTimes255) {
	return CLIP<int32>((int16)((int32)((uint32)sum + (uint32)biasTimes255) >> 16), 0, 255);
}

// The luminance of a pixel as the sums of the kernels count it, each channel weight cut to whole numbers apart
int32 luminanceOfPixel(uint32 pixel) {
	return (int32)(((7497u * (pixel & 0xFF)) >> 16) + ((38443u * ((pixel >> 8) & 0xFF)) >> 16) + ((19589u * ((pixel >> 16) & 0xFF)) >> 16));
}

// The pixel that a kernel on the luminance makes: the unused byte is kept and the luminance fills the three others.
uint32 luminancePixel(uint32 centre, int32 luminance) {
	return (centre & 0xFF000000u) | ((uint32)luminance * 0x00010101u);
}

// A 16 bit pixel as the 555 pixel that the kernels work on: a 565 pixel loses the lowest bit of its green
uint32 narrowed(uint32 word, bool green6) {
	return green6 ? ((word & 0x1F) | ((word & 0xFFC0) >> 1)) : word;
}

// The pixels of a row whose taps are checked against the picture. The kernel reads the others without a check, which is safe for
// the interior of the row: the pixels at the ends and all the pixels of the rows at the top and the bottom are checked. The spans are
// laid out from the size of the kernel as the original does it; for a kernel of two or one weights the span at the right end comes first,
// so the last pixels of the row are read without a check and a tap to the right of the last column reads the first pixel of the next row.
void ConvolveEffect::borderedPixels(bool *bordered, int width, int y, int height) const {
	const int first = (_size - 1) / -2;
	int leading;
	int trailing;
	int interior;
	if (first + y < 0 || _size + first + y >= height) {
		leading = width;
		interior = 0;
		trailing = 0;
	} else {
		leading = (_size - 1) / 2;
		trailing = _size - first;
		interior = width - (_size - first) + first;
	}

	int x = 0;
	do {
		int span;
		if (leading <= 0) {
			span = trailing;
			trailing = 0;
		} else {
			span = leading;
			leading = 0;
		}

		for (int n = 0; n < span && x < width; n++)
			bordered[x++] = true;

		for (int n = 0; n < interior && x < width; n++)
			bordered[x++] = false;

		interior = 0;
	} while (trailing > 0);

	for (; x < width; x++)
		bordered[x] = true;
}

void ConvolveEffect::convolve(const Graphics::Surface &source, Graphics::Surface &out, int width, int height) const {
	const int first = (_size - 1) / -2;
	const int32 biasTimes255 = 255 * _bias;
	Common::Array<bool> bordered(width);

	for (int y = 0; y < height; y++) {
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		borderedPixels(bordered.data(), width, y, height);

		for (int x = 0; x < width; x++) {
			const uint32 centre = READ_LE_UINT32(static_cast<const byte *>(source.getBasePtr(x, y)));
			uint32 luminanceSum = 0;
			uint32 channelSum[4] = {0, 0, 0, 0};

			for (int tapY = 0; tapY < _size; tapY++) {
				for (int tapX = 0; tapX < _size; tapX++) {
					const int32 weight = _weights[tapY][tapX];
					if (!weight)
						continue;

					const int sampleX = x + tapX + first;
					const int sampleY = y + tapY + first;
					uint32 sample;
					if (bordered[x] && (sampleX < 0 || sampleY < 0 || sampleX >= width || sampleY >= height))
						sample = centre;
					else
						sample = READ_LE_UINT32(static_cast<const byte *>(source.getBasePtr(0, sampleY)) + sampleX * 4);

					if (_luminance) {
						luminanceSum += (uint32)weight * (uint32)luminanceOfPixel(sample);
					} else {
						for (int c = 0; c < 4; c++)
							channelSum[c] += (uint32)weight * ((sample >> (8 * c)) & 0xFF);
					}
				}
			}

			uint32 pixel;
			if (_luminance) {
				pixel = luminancePixel(centre, channelOfSum((int32)luminanceSum, biasTimes255));
			} else {
				pixel = 0;
				for (int c = 0; c < 4; c++)
					pixel |= (uint32)channelOfSum((int32)channelSum[c], biasTimes255) << (8 * c);
			}

			WRITE_LE_UINT32(to + x * 4, pixel);
		}
	}
}

// The same for pixels of 16 bits: the channels have 5 bits and a pixel of 565 is taken as a 555 one. A kernel on the luminance of a 555 pixel keeps
// the top bit of the pixel at the centre, which a kernel on the channels does as well; a 565 pixel has none
void ConvolveEffect::convolve16(const Graphics::Surface &source, Graphics::Surface &out, int width, int height) const {
	const int first = (_size - 1) / -2;
	const int32 biasOffset = 31 * _bias;
	const bool green6 = out.format.gBits() == 6;
	Common::Array<bool> bordered(width);

	for (int y = 0; y < height; y++) {
		uint16 *to = static_cast<uint16 *>(out.getBasePtr(0, y));
		borderedPixels(bordered.data(), width, y, height);

		for (int x = 0; x < width; x++) {
			const uint32 centre = narrowed(READ_UINT16(static_cast<const byte *>(source.getBasePtr(x, y))), green6);
			const uint32 alphaBit = green6 ? 0 : (centre & 0x8000);
			uint32 luminanceSum = 0;
			uint32 channelSum[3] = {0, 0, 0};

			for (int tapY = 0; tapY < _size; tapY++) {
				for (int tapX = 0; tapX < _size; tapX++) {
					const int32 weight = _weights[tapY][tapX];
					if (!weight)
						continue;

					const int sampleX = x + tapX + first;
					const int sampleY = y + tapY + first;
					uint32 sample;
					if (bordered[x] && (sampleX < 0 || sampleY < 0 || sampleX >= width || sampleY >= height))
						sample = centre;
					else
						sample = narrowed(READ_UINT16(static_cast<const byte *>(source.getBasePtr(0, sampleY)) + sampleX * 2), green6);

					if (_luminance) {
						luminanceSum += (uint32)weight * (((7497 * (sample & 0x1F)) >> 16) + ((38443 * ((sample & 0x3E0) >> 5)) >> 16) +
							((19589 * ((sample & 0x7C00) >> 10)) >> 16));
					} else {
						channelSum[0] += (uint32)weight * ((sample & 0x7C00) >> 10);
						channelSum[1] += (uint32)weight * ((sample & 0x3E0) >> 5);
						channelSum[2] += (uint32)weight * (sample & 0x1F);
					}
				}
			}

			uint32 pixel;
			if (_luminance) {
				const uint32 luminance = (uint32)CLIP<int32>((int16)((int32)((uint32)biasOffset + (uint32)luminanceSum) >> 16), 0, 31);
				pixel = alphaBit | luminance | (luminance << 10) | (luminance << 5);
			} else {
				const uint32 red = (uint32)CLIP<int32>((int16)((int32)((uint32)biasOffset + (uint32)channelSum[0]) >> 16), 0, 31);
				const uint32 green = (uint32)CLIP<int32>((int16)((int32)((uint32)biasOffset + (uint32)channelSum[1]) >> 16), 0, 31);
				const uint32 blue = (uint32)CLIP<int32>((int16)((int32)((uint32)biasOffset + (uint32)channelSum[2]) >> 16), 0, 31);
				pixel = blue | alphaBit | (green << 5) | (red << 10);
			}

			to[x] = green6 ? (uint16)((pixel & 0x3F) | ((pixel & 0xFFE0) << 1)) : (uint16)pixel;
		}
	}
}

// Blur and sharpen of QuickTime 4 do not use a kernel: the sample gives a transfer value and an acutance, and when it has no acutance
// the size gives one (a bigger size blurs more, and the sharpen effect goes the other way).
void ConvolveEffect::renderCached(const EffectFrame &frame, const Graphics::Surface &source, Graphics::Surface &out, int width, int height,
		int32 size) const {
	double transfer;
	if (!readDouble(frame.parameters, kTagTransfer, transfer))
		transfer = 10.0;

	double acutance;
	if (!readDouble(frame.parameters, kTagAcutance, acutance)) {
		acutance = (double)((int32)(4u * (5u * (uint32)size - 15u)) / 12 + 1);
		if (_kind != kKindSharpen)
			acutance = -acutance;
	}

	ConvolveFilter filter(acutance, transfer);
	filter.apply(source, out, width, height, frame.version);
}

void ConvolveEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, version() >= kVersion4_12 ? kFallbackFormats : kFallbackFormats3, list);
}

ComponentResult ConvolveEffect::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(source.w, out.w);
	const int height = MIN(source.h, out.h);

	_luminance = false;
	_bias = 0;

	int32 size = (int32)readNumber(frame.parameters, kTagKernelSize, 1, 3);
	if (size > kMaxKernel)
		size = kMaxKernel;

	_size = CLIP<int32>(size, 0, kMaxKernel);

	const bool cached = frame.version >= kVersion4_12 && _kind != kKindEdge && _kind != kKindEmboss && _kind != kKindGeneral;
	if (cached) {
		renderCached(frame, source, out, width, height, size);
		return kNoErr;
	}

	// The amount is a 16.16 number that only the first releases read
	const int32 amount = frame.version >= kVersion4_12 ? 0 : (int32)readNumber(frame.parameters, kTagAmount, 1, kOne);
	if (_kind == kKindEdge) {
		_luminance = readNumber(frame.parameters, kTagColor, 1, 0) == 0;
		buildEdgeKernel(_size);
	} else if (_kind == kKindEmboss) {
		buildEmbossKernel(_size);
	} else if (_kind == kKindGeneral) {
		readGeneralKernel(frame);
	} else if (_kind == kKindSharpen) {
		buildSharpenKernel(_size, amount);
	} else {
		buildBlurKernel(_size, amount);
	}

	if (out.format.bytesPerPixel == 2)
		convolve16(source, out, width, height);
	else
		convolve(source, out, width, height);

	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createGeneralConvolutionEffect(Version version) {
	return new ConvolveEffect("General Convolution", version, kKindGeneral);
}

EffectCodec *createBlurEffect(Version version) {
	return new ConvolveEffect("Blur", version, kKindBlur);
}

EffectCodec *createSharpenEffect(Version version) {
	return new ConvolveEffect("Sharpen", version, kKindSharpen);
}

EffectCodec *createEdgeDetectionEffect(Version version) {
	return new ConvolveEffect("Edge Detection", version, kKindEdge);
}

EffectCodec *createEmbossEffect(Version version) {
	return new ConvolveEffect("Emboss", version, kKindEmboss);
}

} // End of namespace QuickTimeModern
