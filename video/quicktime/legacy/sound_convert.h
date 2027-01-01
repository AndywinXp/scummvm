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

#ifndef VIDEO_QUICKTIME_LEGACY_SOUND_CONVERT_H
#define VIDEO_QUICKTIME_LEGACY_SOUND_CONVERT_H

#include "common/array.h"
#include "common/scummsys.h"

namespace QuickTimeLegacy {

/**
 * The sample layouts of the conversion code of the legacy engine, numbered
 * the way it numbers them. 8 bit samples are unsigned, 16 bit samples are
 * signed, stereo frames are interleaved.
 */
enum SampleLayout {
	kLayoutMono8 = 0,
	kLayoutMono16 = 1,
	kLayoutStereo8 = 2,
	kLayoutStereo16 = 3
};

SampleLayout layoutOf(uint bits, uint channels);

uint frameBytesOf(SampleLayout layout);

/** What a conversion does besides keeping the layout. */
struct ConvertFlags {
	bool signedToUnsigned;  // 8 bit samples: signed to unsigned
	bool swapBytes;         // 16 bit samples: big endian to little endian

	ConvertFlags() : signedToUnsigned(false), swapBytes(false) {}
};

/**
 * Converts a piece of sound data in place.
 *
 * Only the conversions that keep the layout exist: 8 bit samples get the
 * sign flipped, 16 bit samples get their bytes swapped. For any other pair of
 * layouts the data stays as it is, as in the original.
 *
 * @param size    Bytes of data.
 * @return        Bytes of data after the conversion.
 */
uint32 convertLayout(byte *data, uint32 size, SampleLayout from, SampleLayout to, const ConvertFlags &flags);

/**
 * Reverses the frames of a piece in place, for a track that plays backwards.
 *
 * The original moves 16 bits at a time for 8 bit mono: a piece whose size is
 * 2 more than a multiple of 4 keeps its two middle bytes in place.
 *
 * @param size        Bytes of data.
 * @param frameBytes  Bytes of one frame: 1, 2 or 4.
 */
void reverseFrames(byte *data, uint32 size, uint frameBytes);

/**
 * Fills a piece with silence: 0x80 for 8 bit samples, 0 for 16 bit ones.
 */
void fillSilence(byte *data, uint32 size, SampleLayout layout);

/**
 * What a track keeps between its pieces when it changes their rate.
 */
struct ResampleState {
	int32 accumulator;  // fractional position of the converter, -1 when not started
	uint32 last;        // the frame the converter has read last
	bool interpolate;   // average the frames it adds, else repeat the last one

	ResampleState() : accumulator(-1), last(0), interpolate(true) {}
};

/**
 * Drops frames of a piece in place, for a track whose output rate is below
 * the rate of its data.
 *
 * @param size     Bytes of data.
 * @param ratio    Output frames per input frame, 8.24, below 1.0.
 * @param frames   Receives the frames that are left.
 * @return         Bytes that are left.
 */
uint32 dropFrames(ResampleState &state, byte *data, uint32 size, SampleLayout layout, int32 ratio, int32 &frames);

/**
 * What the original does with a piece that dropping left without a frame: it
 * still queues the piece and drops again over the empty piece when it writes
 * it. That loop runs once and keeps the first frame of the piece when the
 * state of the track allows it. Call it when dropFrames() left nothing.
 *
 * @param ratio  Output frames per input frame, 8.24, below 1.0.
 * @return       True when the first frame of the piece is kept.
 */
bool keepFirstFrameAfterEmptyDrop(ResampleState &state, int32 ratio);

/**
 * Adds frames to a piece, for a track whose output rate is above the rate of
 * its data.
 *
 * @param frames   Frames of the data.
 * @param ratio    Output frames per input frame, 8.24, above 1.0.
 * @param out      Receives the new samples, after the ones it holds.
 * @return         Frames written.
 */
int32 addFrames(ResampleState &state, const byte *in, int32 frames, SampleLayout layout, int32 ratio, Common::Array<byte> &out);

} // End of namespace QuickTimeLegacy

#endif
