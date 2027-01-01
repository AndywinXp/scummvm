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

#include "video/quicktime/modern/effect_convolve_cache.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const int kProfileCount = 24;
const int kProfileWeights = 9;

// A filter of the table: how far it blurs (the scale), how many taps it has and the half of its kernel (the centre first, then
// the taps outwards)
struct Profile {
	int scale;
	int tapCount;
	double weights[kProfileWeights];
};

const Profile kProfiles[kProfileCount] = {
	{1, 3, {0.927947, 0.046292, -0.010266, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{2, 3, {0.86351, 0.084621, -0.016376, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{5, 3, {0.709951, 0.163083, -0.018058, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{10, 3, {0.549109, 0.221605, 0.003841, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{15, 3, {0.456657, 0.240525, 0.031146, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{20, 3, {0.399725, 0.245012, 0.055126, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{25, 3, {0.362202, 0.244322, 0.074576, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{30, 3, {0.336, 0.241897, 0.090102, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{40, 4, {0.283671, 0.221641, 0.105732, 0.030791, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{50, 4, {0.257185, 0.211101, 0.116785, 0.043522, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{60, 4, {0.238807, 0.202564, 0.123695, 0.054338, 0.0, 0.0, 0.0, 0.0, 0.0}},
	{80, 5, {0.203005, 0.179459, 0.123936, 0.066898, 0.028204, 0.0, 0.0, 0.0, 0.0}},
	{100, 5, {0.185341, 0.167947, 0.124891, 0.076274, 0.038218, 0.0, 0.0, 0.0, 0.0}},
	{120, 5, {0.173222, 0.159578, 0.124665, 0.08267, 0.046476, 0.0, 0.0, 0.0, 0.0}},
	{135, 6, {0.15797, 0.146819, 0.117923, 0.081809, 0.04906, 0.025405, 0.0, 0.0, 0.0}},
	{150, 6, {0.151509, 0.141843, 0.116457, 0.083798, 0.052894, 0.029252, 0.0, 0.0, 0.0}},
	{165, 7, {0.141342, 0.133147, 0.111267, 0.082517, 0.054283, 0.0317, 0.016415, 0.0, 0.0}},
	{180, 7, {0.136262, 0.129005, 0.109428, 0.083204, 0.056678, 0.034618, 0.018937, 0.0, 0.0}},
	{210, 7, {0.128108, 0.122244, 0.106156, 0.083945, 0.060403, 0.039592, 0.023606, 0.0, 0.0}},
	{240, 7, {0.121869, 0.11698, 0.103387, 0.084197, 0.063127, 0.043627, 0.027747, 0.0, 0.0}},
	{280, 7, {0.115536, 0.111561, 0.100347, 0.084163, 0.065748, 0.047909, 0.032504, 0.0, 0.0}},
	{320, 7, {0.110736, 0.107404, 0.097889, 0.083935, 0.067621, 0.051271, 0.036512, 0.0, 0.0}},
	{360, 7, {0.106978, 0.10412, 0.095873, 0.083632, 0.069011, 0.053967, 0.039907, 0.0, 0.0}},
	{400, 7, {0.103961, 0.101465, 0.094197, 0.083308, 0.070074, 0.056169, 0.042807, 0.0, 0.0}}
};

const int kMaxGroups = 3;

// The coefficients of the filter and what the unsharp mask needs.
struct Selection {
	float coefficients[kProfileWeights];
	int32 tapCount;
	int32 fraction;
};

// A negative acutance blends two profiles of neighbouring scales so that the response at the acutance is the wanted one; a positive one
// takes the finest profile that reaches it and gives the weight of the unsharp mask. When nothing fits the filter does nothing.
Selection selectProfile(double acutance, double mtf) {
	Selection selection;
	memset(&selection, 0, sizeof(selection));

	double largestScale = 0.0;
	for (int i = 0; i < kProfileCount; i++) {
		if (largestScale < (double)kProfiles[i].scale)
			largestScale = (double)kProfiles[i].scale;
	}

	const double factor = pow(10.0, acutance * 0.025);
	double weight = 0.0;
	int outerIndex = 0;
	int innerIndex = 0;
	bool found = false;

	if (!(acutance >= 0.0)) {
		double bestSum = largestScale + largestScale;
		for (int i = 0; i < kProfileCount; i++) {
			const double outerScale = (double)kProfiles[i].scale;
			for (int j = 0; j < kProfileCount; j++) {
				const double innerScale = (double)kProfiles[j].scale;
				if (outerScale == innerScale || !(innerScale > outerScale) || !(outerScale * 10.0 > innerScale))
					continue;

				const double outerRoot = sqrt(outerScale + mtf);
				const double innerRoot = sqrt(innerScale + mtf);
				const double candidate = (innerRoot * outerRoot * factor / sqrt(mtf) - innerRoot) / (outerRoot - innerRoot);
				if (candidate <= 1.0 && candidate >= 0.0 && bestSum > innerScale + outerScale) {
					bestSum = innerScale + outerScale;
					weight = candidate;
					outerIndex = i;
					innerIndex = j;
					found = true;
				}
			}
		}
	} else {
		double smallestScale = largestScale;
		const double rootOfMtf = sqrt(mtf);
		const double numerator = factor - 1.0;
		for (int i = 0; i < kProfileCount; i++) {
			const double scale = (double)kProfiles[i].scale;
			const double candidate = numerator / (1.0 - rootOfMtf / sqrt(scale + mtf));
			if (candidate <= 5.0 && candidate >= 0.0 && smallestScale >= scale) {
				smallestScale = scale;
				outerIndex = i;
				weight = candidate;
				found = true;
			}
		}
	}

	if (!found) {
		selection.coefficients[0] = 1.0f;
		selection.coefficients[1] = 0.0f;
		selection.tapCount = 2;
		return selection;
	}

	const Profile &outer = kProfiles[outerIndex];
	if (!(acutance >= 0.0)) {
		const Profile &inner = kProfiles[innerIndex];
		for (int k = 0; k < kProfileWeights; k++)
			selection.coefficients[k] = (float)(weight * inner.weights[k] + (1.0 - weight) * outer.weights[k]);

		selection.tapCount = MAX(inner.tapCount, outer.tapCount);
		return selection;
	}

	for (int k = 0; k < kProfileWeights; k++)
		selection.coefficients[k] = (float)outer.weights[k];

	selection.tapCount = outer.tapCount;
	selection.fraction = (int32)(weight * 65536.0);
	return selection;
}

int32 clampChannel(int32 value, int32 maximum) {
	return CLIP<int32>(value, 0, maximum);
}

// A pixel of a 32 bit picture as it is, of a 16 bit one as a 555 pixel (a 565 pixel loses the lowest bit of its green)
uint32 pixelOf(const byte *pixel, bool wide, bool green6) {
	if (wide)
		return READ_LE_UINT32(pixel);

	const uint32 word = READ_UINT16(pixel);
	return green6 ? ((word & 0x1F) | ((word >> 1) & 0x7FE0)) : word;
}

} // End of anonymous namespace

ConvolveFilter::ConvolveFilter(double acutance, double mtf) : _sharpen(acutance > 0.0), _fraction(0) {
	const Selection selection = selectProfile(acutance, mtf);
	if (_sharpen)
		_fraction = selection.fraction;

	buildTables(selection.coefficients, selection.tapCount);
}

// The taps go three at a time (the missing ones count 0) and the first one of the first group is halved, because the centre is counted
// from both sides. A group's table has, for every value of a channel, three fields of ten bits: the value times each of its taps. The
// negative taps are made positive with a bias, summed in negativeWeightSum, so that the fields never borrow from each other.
void ConvolveFilter::buildTables(const float *coefficients, int32 tapCount) {
	_tables.negativeWeightSum = 0;
	_tables.groupCount = 0;
	memset(_tables.lookup, 0, sizeof(_tables.lookup));

	int32 consumed = 0;
	int32 group = 0;
	while (consumed < tapCount && group < kMaxGroups) {
		double taps[3];
		for (int i = 0; i < 3; i++) {
			taps[i] = consumed < tapCount ? coefficients[consumed++] : 0.0;
		}

		if (consumed <= 3)
			taps[0] *= 0.5;

		int32 negative[3] = {0, 0, 0};
		for (int i = 0; i < 3; i++) {
			if (taps[i] < 0.0)
				negative[i] = (int32)(taps[i] * -1024.0);
		}

		_tables.negativeWeightSum += 2 * (negative[0] + negative[1] + negative[2]);
		const int32 bias = ((negative[2] << 10) + negative[1] + 1) << 6;
		for (int k = 0; k < 256; k++) {
			const int32 term0 = (int32)((double)k * taps[0] * 262144.0 + 32768.0);
			const int32 term1 = (int32)((double)k * taps[1] * 262144.0 + 32768.0);
			const int32 term2 = (int32)((double)k * taps[2] * 262144.0 + 32768.0);
			const uint32 high = (((uint32)term2 & 0xFFFF0000u) + (uint32)bias) << 4;
			const uint32 middle = ((uint32)(term1 >> 6) & 0xFFFFFC00u) + (uint32)negative[0];
			_tables.lookup[group][k] = (int32)(high + middle + (uint32)(term0 >> 16));
		}

		group++;
	}

	_tables.groupCount = group;
}

// The line is copied to the scratch buffer with the first and the last pixel repeated groupCount * 3 - 1 times on both sides. Each group of
// three taps makes its sums from two running accumulators per channel: the taps left of the centre shift down by ten bits at every step,
// those on its right shift up. The unused byte of the output pixel j is the one of the pixel at the far right of its window.
void ConvolveFilter::filterLine(const byte *source, int count, int sourceStep, byte *destination, int destinationStep, Common::Array<uint32> &scratch,
		int pixelBytes, bool green6) const {
	const int32 groups = _tables.groupCount;
	if (groups < 1 || groups > kMaxGroups || count <= 0)
		return;

	const int32 taps = 3 * groups - 1;
	scratch.resize(count + 2 * taps);
	int32 filled = 0;
	const bool wide = pixelBytes == 4;
	for (int32 i = 0; i < taps; i++)
		scratch[filled++] = pixelOf(source, wide, green6);

	for (int i = 0; i < count; i++)
		scratch[filled++] = pixelOf(source + i * sourceStep, wide, green6);

	const uint32 last = pixelOf(source + (count - 1) * sourceStep, wide, green6);
	for (int32 i = 0; i < taps; i++)
		scratch[filled++] = last;

	// The channels are the bytes 2, 1 and 0 of a 32 bit pixel, the fields of 5 bits of a 16 bit one
	static const int kShift32[3] = {16, 8, 0};
	static const int kShift16[3] = {10, 5, 0};
	const int *kShift = wide ? kShift32 : kShift16;
	const uint32 mask = wide ? 0xFF : 0x1F;
	int32 lowSum[kMaxGroups][3];
	uint32 highSum[kMaxGroups][3];

	for (int32 group = 0; group < groups; group++) {
		const int32 leftStart = taps - 3 * group - 2;
		const int32 rightStart = taps + 3 * group;
		const int32 *table = _tables.lookup[group];
		for (int channel = 0; channel < 3; channel++) {
			const int shift = kShift[channel];
			const int32 leftSecond = table[(scratch[leftStart + 1] >> shift) & mask];
			const int32 leftFirst = table[(scratch[leftStart] >> shift) & mask];
			const int32 rightSecond = table[(scratch[rightStart + 1] >> shift) & mask];
			const int32 rightFirst = table[(scratch[rightStart] >> shift) & mask];
			lowSum[group][channel] = (int32)((uint32)leftSecond + (uint32)(leftFirst >> 10));
			highSum[group][channel] = (uint32)rightSecond + ((uint32)rightFirst << 10);
		}
	}

	for (int position = 0; position < count; position++) {
		uint32 farPixel = 0;
		for (int32 group = 0; group < groups; group++) {
			const uint32 leftPixel = scratch[position + taps - 3 * group];
			const uint32 rightPixel = scratch[position + taps + 3 * group + 2];
			const int32 *table = _tables.lookup[group];

			farPixel = rightPixel;
			for (int channel = 0; channel < 3; channel++) {
				const int shift = kShift[channel];
				lowSum[group][channel] = (int32)((uint32)table[(leftPixel >> shift) & mask] + (uint32)(lowSum[group][channel] >> 10));
				highSum[group][channel] = (uint32)table[(rightPixel >> shift) & mask] + (highSum[group][channel] << 10);
			}
		}

		int32 value[3];
		for (int channel = 0; channel < 3; channel++) {
			int32 sum = 0;
			for (int32 group = 0; group < groups; group++)
				sum += (lowSum[group][channel] & 0x3FF) + (int32)((highSum[group][channel] >> 20) & 0x3FF);

			value[channel] = clampChannel((sum - _tables.negativeWeightSum) >> 2, wide ? 255 : 31);
		}

		if (wide) {
			const uint32 pixel = (farPixel & 0xFF000000u) | ((uint32)value[0] << 16) | ((uint32)value[1] << 8) | (uint32)value[2];
			WRITE_LE_UINT32(destination + position * destinationStep, pixel);
		} else {
			// A 565 pixel has no top bit to keep (the pixels were made 555 ones above)
			const uint32 pixel = (farPixel & 0x8000u) | ((uint32)value[0] << 10) | ((uint32)value[1] << 5) | (uint32)value[2];
			WRITE_UINT16(destination + position * destinationStep, (uint16)(green6 ? ((pixel & 0x3F) | ((pixel & 0xFFE0) << 1)) : pixel));
		}
	}
}

// The picture is sharpened along its rows only: the mask is the difference between a pixel and its row filtered
void ConvolveFilter::sharpen(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, Version version) const {
	Common::Array<uint32> scratch;
	const int pixelBytes = source.format.bytesPerPixel;
	const bool wide = pixelBytes == 4;
	const bool green6 = source.format.gBits() == 6;

	int16 mask[511];
	uint32 entry = 2u - 1020u * (uint32)_fraction;
	for (int i = 0; i < 511; i++) {
		mask[i] = (int16)((int32)entry >> 18);
		entry += 4u * (uint32)_fraction;
	}

	Common::Array<byte> filtered(width * pixelBytes);

	// The unused byte, or the top bit, of a pixel is the one of the pixel that was made before it
	uint32 previous = wide ? (version >= kVersion5_02 ? 0xFF000000u : 0) : (version >= kVersion5_02 ? 0x8000u : 0);
	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(source.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		filterLine(from, width, pixelBytes, filtered.data(), pixelBytes, scratch, pixelBytes, green6);

		for (int x = 0; x < width; x++) {
			if (wide) {
				const uint32 sourceValue = READ_LE_UINT32(from + x * pixelBytes);
				const uint32 filteredValue = READ_LE_UINT32(filtered.data() + x * pixelBytes);
				int32 channel[3];
				for (int c = 0; c < 3; c++) {
					const int shift = 16 - 8 * c;
					const int32 original = (int32)((sourceValue >> shift) & 0xFF);
					const int32 smooth = (int32)((filteredValue >> shift) & 0xFF);
					channel[c] = clampChannel((int16)(original + mask[original - smooth + 255]), 255);
				}

				previous = (previous & 0xFF000000u) | ((uint32)channel[0] << 16) | ((uint32)channel[1] << 8) | (uint32)channel[2];
				WRITE_LE_UINT32(to + x * pixelBytes, previous);
				continue;
			}

			const uint32 sourceValue = pixelOf(from + x * pixelBytes, false, green6);
			const uint32 filteredValue = pixelOf(filtered.data() + x * pixelBytes, false, green6);
			int32 channel[3];
			for (int c = 0; c < 3; c++) {
				const int shift = 10 - 5 * c;
				const int32 original = (int32)((sourceValue >> shift) & 0x1F);
				const int32 smooth = (int32)((filteredValue >> shift) & 0x1F);
				channel[c] = clampChannel((int16)(original + mask[original - smooth + 255]), 31);
			}

			const uint32 composed = (uint32)channel[2] | (previous & 0x8000) | ((uint32)channel[1] << 5) | ((uint32)channel[0] << 10);
			if (green6) {
				// The pixel goes back to 565, where the bit above the red is lost, and the bit above the green is the next one's top bit
				previous = (2 * (composed & 0xFFE0)) | (composed & 0x3F);
				WRITE_UINT16(to + x * pixelBytes, (uint16)previous);
			} else {
				previous = composed;
				WRITE_UINT16(to + x * pixelBytes, (uint16)previous);
			}
		}
	}
}

void ConvolveFilter::apply(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, Version version) {
	if (width <= 0 || height <= 0)
		return;

	if (_sharpen) {
		sharpen(source, out, width, height, version);
		return;
	}

	// The columns go first, into a picture of the size of the effect, then its rows into the destination
	Common::Array<uint32> scratch;
	const int pixelBytes = source.format.bytesPerPixel;
	const bool green6 = source.format.gBits() == 6;
	Common::Array<byte> columns(width * height * pixelBytes);
	const int rowBytes = width * pixelBytes;
	for (int x = 0; x < width; x++)
		filterLine(static_cast<const byte *>(source.getBasePtr(x, 0)), height, source.pitch, columns.data() + x * pixelBytes, rowBytes, scratch, pixelBytes,
			green6);

	for (int y = 0; y < height; y++)
		filterLine(columns.data() + y * rowBytes, width, pixelBytes, static_cast<byte *>(out.getBasePtr(0, y)), pixelBytes, scratch, pixelBytes, green6);
}

} // End of namespace QuickTimeModern
