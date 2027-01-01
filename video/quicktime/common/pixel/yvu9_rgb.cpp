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

#include "video/quicktime/common/pixel/yvu9_rgb.h"

#include "common/util.h"

namespace QuickTime {

namespace {

// A table of levels has an entry for each step of the luma of 1.164 or 1.169 (in 16.16 fixed
// point), and each channel starts at its own offset.
const int32 kLumaStep32 = 76284;
const int32 kLumaStepShared = 76608;

struct Channel {
	int count;
	int32 offset;
};

const Channel kChannels32[3] = {{607, 14646528}, {521, 11366316}, {699, 18155592}};
const Channel kChannelsShared[3] = {{613, 14938560}, {533, 11874240}, {705, 18462528}};

// The terms that a chroma sample gives, as numbers of 16.16 fixed point: the multiplier and the
// base of the sample
const int32 kRedFromV[2] = {89858, -11501824};
const int32 kGreenFromV[2] = {-45774, 5859072};
const int32 kGreenFromU[2] = {-22015, 2817920};
const int32 kBlueFromU[2] = {113562, -14535936};

// The bias of a component for each place in a 4x4 block, in the converter of 32 bits: red, green
// and blue.
const int8 kBias32[4][4][3] = {
	{{-1, -1, 0}, {2, 3, 1}, {0, -1, -1}, {1, 3, 2}},
	{{1, 0, -1}, {0, 2, 2}, {2, 2, 0}, {-1, 0, 1}},
	{{2, 3, 1}, {-1, -1, 0}, {1, 3, 2}, {0, -1, -1}},
	{{0, 2, 2}, {1, 0, -1}, {-1, 0, 1}, {2, 2, 0}}
};

// The converter of 24 bits uses the same pattern two columns further on.
const int kColumnShift24 = 2;

// The bias of the converters of 15 and 16 bits: it has a pattern for each component.
const int8 kBiasRed16[4][4] = {{-2, 4, 0, 2}, {2, 0, 4, -2}, {4, -2, 2, 0}, {0, 2, -2, 4}};
const int8 kBiasGreen16[4][4] = {{-2, 5, -1, 4}, {1, 2, 4, -1}, {5, -2, 4, -1}, {2, 1, -1, 4}};
const int8 kBiasBlue16[4][4] = {{-1, 3, -1, 3}, {0, 2, 2, 0}, {3, -1, 3, -1}, {2, 0, 0, 2}};

// The offset that a chroma sample gives: its term as a 16.16 number, its integer part (a term below
// zero wraps around in the nine bits) and the bias that centres the table, kept to nine bits.
uint16 chromaOffset(int sample, const int32 *term, uint32 bias) {
	return (uint16)((((uint32)(sample * term[0] + term[1]) >> 16) + bias) & 0x1FF);
}

// Entry i of a table of levels is the level of the luma position i steps in, less the offset of the
// channel, cut to the range of a byte. A sum that falls outside the table reads a zero, as the
// arrays of the module do: only the extremes of the converter of 32 bits get there.
void buildLevels(byte *table, int guard, int size, const Channel &channel, int32 step, int bits, int shift) {
	memset(table, 0, guard + size);
	for (int i = 0; i < channel.count; i++) {
		const int32 level = CLIP<int32>((i * step - channel.offset) >> 16, 0, 255);
		table[guard + i] = (byte)((level >> (8 - bits)) << shift);
	}
}

} // End of anonymous namespace

Yvu9ToRgb::Yvu9ToRgb(Output output) : _output(output) {
	memset(_redFromV, 0, sizeof(_redFromV));
	memset(_greenFromV, 0, sizeof(_greenFromV));
	memset(_greenFromU, 0, sizeof(_greenFromU));
	memset(_blueFromU, 0, sizeof(_blueFromU));
	memset(_packedV, 0, sizeof(_packedV));
	memset(_packedU, 0, sizeof(_packedU));
	memset(_red, 0, sizeof(_red));
	memset(_green, 0, sizeof(_green));
	memset(_blue, 0, sizeof(_blue));

	switch (output) {
	case kOutput32:
		build32();
		break;
	case kOutput24:
		buildShared(8, 8, 0);
		break;
	case kOutput555:
		buildShared(5, 5, 2);
		break;
	case kOutput565:
		buildShared(5, 6, 3);
		break;
	}
}

void Yvu9ToRgb::build32() {
	for (int sample = 0; sample < 256; sample++) {
		_redFromV[sample] = chromaOffset(sample, kRedFromV, 176);
		_greenFromV[sample] = chromaOffset(sample, kGreenFromV, 90);
		_blueFromU[sample] = chromaOffset(sample, kBlueFromU, 222);
		_greenFromU[sample] = chromaOffset(sample, kGreenFromU, 43);
	}

	buildLevels(_red, kGuard, kTableSize, kChannels32[0], kLumaStep32, 8, 0);
	buildLevels(_green, kGuard, kTableSize, kChannels32[1], kLumaStep32, 8, 0);
	buildLevels(_blue, kGuard, kTableSize, kChannels32[2], kLumaStep32, 8, 0);
}

// The converters of 24, 15 and 16 bits: the red and blue levels have as many bits as the pixel
// keeps and are moved to where the pixel has them (the red shift is the one of the pixel less the
// eight that the converter shifts it by), and the green one is moved by one place in the 15 and 16
// bit words and not at all in 24 bits.
void Yvu9ToRgb::buildShared(int redBits, int greenBits, int redShift) {
	const int greenShift = _output == kOutput24 ? 0 : 1;
	for (int sample = 0; sample < 256; sample++) {
		const uint32 redFromV = chromaOffset(sample, kRedFromV, 179);
		const uint32 greenFromV = chromaOffset(sample, kGreenFromV, 93);
		const uint32 greenFromU = chromaOffset(sample, kGreenFromU, 46);
		const uint32 blueFromU = chromaOffset(sample, kBlueFromU, 225);

		// each number keeps the term of its channel in nine bits and a part of the green one in the
		// nine above
		_packedV[sample] = redFromV | (greenFromV << 9);
		_packedU[sample] = blueFromU | (greenFromU << 9);
	}

	buildLevels(_red, kGuard, kTableSize, kChannelsShared[0], kLumaStepShared, redBits, redShift);
	buildLevels(_green, kGuard, kTableSize, kChannelsShared[1], kLumaStepShared, greenBits, greenShift);
	buildLevels(_blue, kGuard, kTableSize, kChannelsShared[2], kLumaStepShared, _output == kOutput24 ? 8 : 5, 0);
}

void Yvu9ToRgb::convert(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const {
	switch (_output) {
	case kOutput32:
		convert32(luma, lumaPitch, v, u, chromaPitch, width, height, destination);
		break;
	case kOutput24:
		convert24(luma, lumaPitch, v, u, chromaPitch, width, height, destination);
		break;
	default:
		convert16(luma, lumaPitch, v, u, chromaPitch, width, height, destination);
		break;
	}
}

void Yvu9ToRgb::convert32(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const {
	const Graphics::PixelFormat &format = destination.format;
	for (int y = 0; y < height; y++) {
		const byte *lumaRow = luma + y * lumaPitch;
		const byte *vRow = v + (y >> 2) * chromaPitch;
		const byte *uRow = u + (y >> 2) * chromaPitch;
		uint32 *out = (uint32 *)destination.getBasePtr(0, y);
		for (int x = 0; x < width; x++) {
			const int redBase = kGuard + _redFromV[vRow[x >> 2]];
			const int greenBase = kGuard + _greenFromU[uRow[x >> 2]] + _greenFromV[vRow[x >> 2]];
			const int blueBase = kGuard + _blueFromU[uRow[x >> 2]];
			const int8 *bias = kBias32[y & 3][x & 3];
			const int sample = lumaRow[x];
			out[x] = format.RGBToColor(_red[redBase + bias[0] + sample], _green[greenBase + bias[1] + sample], _blue[blueBase + bias[2] + sample]);
		}
	}
}

void Yvu9ToRgb::convert24(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const {
	for (int y = 0; y < (height & ~3); y++) {
		const byte *lumaRow = luma + y * lumaPitch;
		const byte *vRow = v + (y >> 2) * chromaPitch;
		const byte *uRow = u + (y >> 2) * chromaPitch;
		byte *out = (byte *)destination.getBasePtr(0, y);
		for (int x = 0; x < (width & ~3); x++) {
			const uint32 fromV = _packedV[vRow[x >> 2]];
			const uint32 fromU = _packedU[uRow[x >> 2]];
			// the green term is the sum of the two numbers shifted down: the sum of the low fields
			// carries into it
			const int redBase = kGuard + (int)(fromV & 0x1FF);
			const int greenBase = kGuard + (int)((fromV + fromU) >> 9);
			const int blueBase = kGuard + (int)(fromU & 0x1FF);
			const int8 *bias = kBias32[y & 3][(x + kColumnShift24) & 3];
			const int sample = lumaRow[x];
			out[3 * x] = _blue[blueBase + bias[2] + sample];
			out[3 * x + 1] = _green[greenBase + bias[1] + sample];
			out[3 * x + 2] = _red[redBase + bias[0] + sample];
		}
	}
}

void Yvu9ToRgb::convert16(const byte *luma, int lumaPitch, const byte *v, const byte *u, int chromaPitch, int width, int height,
		Graphics::Surface &destination) const {
	for (int y = 0; y < (height & ~3); y++) {
		const byte *lumaRow = luma + y * lumaPitch;
		const byte *vRow = v + (y >> 2) * chromaPitch;
		const byte *uRow = u + (y >> 2) * chromaPitch;
		uint16 *out = (uint16 *)destination.getBasePtr(0, y);
		for (int x = 0; x < (width & ~3); x++) {
			const uint32 fromV = _packedV[vRow[x >> 2]];
			const uint32 fromU = _packedU[uRow[x >> 2]];
			const int redBase = kGuard + (int)(fromV & 0x1FF);
			const int greenBase = kGuard + (int)((fromV + fromU) >> 9);
			const int blueBase = kGuard + (int)(fromU & 0x1FF);
			const int sample = lumaRow[x];
			const uint32 red = _red[redBase + kBiasRed16[y & 3][x & 3] + sample];
			const uint32 green = _green[greenBase + kBiasGreen16[y & 3][x & 3] + sample];
			const uint32 blue = _blue[blueBase + kBiasBlue16[y & 3][x & 3] + sample];
			out[x] = (uint16)(blue | (green << 4) | (red << 8));
		}
	}
}

} // End of namespace QuickTime
