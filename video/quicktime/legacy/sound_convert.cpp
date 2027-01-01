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

#include "video/quicktime/legacy/sound_convert.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

const int32 kUnity = 0x1000000;            // 1.0 as an 8.24 number
const uint32 kFrameBeforePiece = 0x10;     // left 16, right 0

void swapUnits(byte *a, byte *b, uint count) {
	for (uint i = 0; i < count; i++)
		SWAP(a[i], b[i]);
}

/**
 * The frames of a piece are swapped end for end, one unit at a time, until the
 * two ends meet.
 */
void reverseUnits(byte *data, uint32 size, uint unit) {
	byte *start = data;
	byte *end = data + size - unit;
	do {
		swapUnits(start, end, unit);
		start += unit;
		end -= unit;
	} while (start < end);
}

} // End of anonymous namespace

SampleLayout layoutOf(uint bits, uint channels) {
	if (bits == 8)
		return channels == 1 ? kLayoutMono8 : kLayoutStereo8;
	return channels == 1 ? kLayoutMono16 : kLayoutStereo16;
}

uint frameBytesOf(SampleLayout layout) {
	switch (layout) {
	case kLayoutMono8:
		return 1;
	case kLayoutMono16:
	case kLayoutStereo8:
		return 2;
	default:
		return 4;
	}
}

uint32 convertLayout(byte *data, uint32 size, SampleLayout from, SampleLayout to, const ConvertFlags &flags) {
	if (from != to)
		return size;

	if (from == kLayoutMono8 || from == kLayoutStereo8) {
		if (flags.signedToUnsigned) {
			for (uint32 i = 0; i < size; i++)
				data[i] ^= 0x80;
		}
		return size;
	}

	if (flags.swapBytes) {
		for (uint32 i = 0; i + 1 < size; i += 2)
			SWAP(data[i], data[i + 1]);
	}
	return size;
}

void reverseFrames(byte *data, uint32 size, uint frameBytes) {
	switch (frameBytes) {
	case 1:
		if (size < 2)
			return;
		// 16 bits at a time, bytes swapped inside each unit as the original does
		{
			byte *start = data;
			byte *end = data + size - 2;
			do {
				byte first[2] = {start[0], start[1]};
				byte last[2] = {end[0], end[1]};
				start[0] = last[1];
				start[1] = last[0];
				end[0] = first[1];
				end[1] = first[0];
				start += 2;
				end -= 2;
			} while (start < end);
		}
		break;
	case 2:
		if (size >= 4)
			reverseUnits(data, size, 2);
		break;
	case 4:
		if (size >= 8)
			reverseUnits(data, size, 4);
		break;
	default:
		break;
	}
}

void fillSilence(byte *data, uint32 size, SampleLayout layout) {
	const byte value = (layout == kLayoutMono8 || layout == kLayoutStereo8) ? 0x80 : 0;
	for (uint32 i = 0; i < size; i++)
		data[i] = value;
}

uint32 dropFrames(ResampleState &state, byte *data, uint32 size, SampleLayout layout, int32 ratio, int32 &frames) {
	const uint frameBytes = frameBytesOf(layout);
	const int32 growth = kUnity - ratio;
	int32 accumulator = state.accumulator;
	int32 remaining = (int32)size;
	const byte *source = data;
	byte *destination = data;
	bool done = false;

	while (!done && remaining > 0) {
		while (accumulator < ratio) {
			for (uint i = 0; i < frameBytes; i++)
				destination[i] = source[i];
			destination += frameBytes;
			source += frameBytes;
			accumulator += growth;
			remaining -= (int32)frameBytes;
			if (remaining <= 0) {
				done = true;
				break;
			}
		}
		if (done)
			break;

		source += frameBytes;
		accumulator -= ratio;
		remaining -= (int32)frameBytes;
	}

	state.accumulator = accumulator;
	const uint32 kept = (uint32)(destination - data);
	frames = (int32)(kept / frameBytes);
	return kept;
}

bool keepFirstFrameAfterEmptyDrop(ResampleState &state, int32 ratio) {
	if (state.accumulator < ratio) {
		state.accumulator += kUnity - ratio;
		return true;
	}

	state.accumulator -= ratio;
	return false;
}

namespace {

/**
 * The frames of 8 bit stereo and 16 bit mono and stereo, as unsigned numbers of
 * the layout's width.
 */
uint32 readFrame(const byte *in, SampleLayout layout) {
	switch (layout) {
	case kLayoutMono8:
		return in[0];
	case kLayoutMono16:
	case kLayoutStereo8:
		return READ_LE_UINT16(in);
	default:
		return READ_LE_UINT32(in);
	}
}

void writeFrame(Common::Array<byte> &out, uint32 frame, SampleLayout layout) {
	const uint frameBytes = frameBytesOf(layout);
	for (uint i = 0; i < frameBytes; i++)
		out.push_back((byte)(frame >> (8 * i)));
}

/**
 * The frame between the last one and the next, as the converter of the original
 * makes it.
 */
uint32 averageFrame(uint32 last, uint32 next, SampleLayout layout) {
	switch (layout) {
	case kLayoutMono8:
		return ((last & 0xFF) + (next & 0xFF)) >> 1;
	case kLayoutStereo8: {
		uint32 left = ((last & 0xFF) + (next & 0xFF)) >> 1;
		uint32 right = (((last >> 8) & 0xFF) + ((next >> 8) & 0xFF)) >> 1;
		return left | (right << 8);
	}
	case kLayoutMono16:
		return (uint16)(((int16)last >> 1) + ((int16)next >> 1));
	default: {
		uint32 left = (uint16)(((int16)last >> 1) + ((int16)next >> 1));
		uint32 right = (uint16)(((int16)(last >> 16) >> 1) + ((int16)(next >> 16) >> 1));
		return left | (right << 16);
	}
	}
}

} // End of anonymous namespace

int32 addFrames(ResampleState &state, const byte *in, int32 frames, SampleLayout layout, int32 ratio, Common::Array<byte> &out) {
	if (frames <= 0)
		return 0;

	const uint frameBytes = frameBytesOf(layout);
	const int32 growth = ratio - kUnity;
	int32 accumulator = state.accumulator;
	if (accumulator == -1)
		accumulator = growth;

	// 16 bit stereo averages with the frame read before; the other layouts smooth over the frames
	// they added. Before the first frame of a piece is read, the first added frame uses the last
	// frame of the piece before and the next ones the two words that precede the data in the block
	// of the original (16 and 0).
	uint32 last = state.last;
	uint32 previousInput = state.last;
	uint extrasBeforeInput = 0;
	bool inputRead = false;
	const uint32 before = out.size();

	for (;;) {
		if (accumulator < ratio) {
			last = readFrame(in, layout);
			previousInput = last;
			inputRead = true;
			writeFrame(out, last, layout);
			in += frameBytes;
			accumulator += growth;
			if (--frames == 0)
				break;
		} else {
			uint32 extra = last;
			if (state.interpolate) {
				uint32 previous = last;
				if (layout == kLayoutStereo16) {
					previous = previousInput;
					if (!inputRead && extrasBeforeInput++ > 0)
						previous = kFrameBeforePiece;
				}
				extra = averageFrame(previous, readFrame(in, layout), layout);
				if (layout != kLayoutStereo16)
					last = extra;
			}
			writeFrame(out, extra, layout);
			accumulator += growth - ratio;
		}
	}

	state.accumulator = accumulator;
	state.last = last;
	return (int32)((out.size() - before) / frameBytes);
}

} // End of namespace QuickTimeLegacy
