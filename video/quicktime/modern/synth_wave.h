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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_WAVE_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_WAVE_H

#include "common/array.h"
#include "common/endian.h"

#include "video/quicktime/modern/bank_ssai.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * A sample of an instrument as the mixers play it: mono, signed, 8 or 16 bit (16 bit
 * ones little endian), with the frames that the mixers read past a loop end or the end of
 * the sample.
 */
class SynthWave {
public:
	enum {
		kHeaderSize = 0x2E,   // the size of the description that a sample file starts with
		kFormatRaw = MKTAG('r', 'a', 'w', ' '),
		kFormatTwos = MKTAG('t', 'w', 'o', 's'),
		kFormatSowt = MKTAG('s', 'o', 'w', 't')
	};

	// The fields of the description of the sample
	uint32 dataFormat;
	int16 channelCount;
	int16 sampleSize;      // 8 or 16
	uint32 sampleRate;     // 16.16
	uint16 sampleID;
	uint32 frameCount;
	uint32 loopMode;
	uint32 loopStart;
	uint32 loopEnd;
	int32 rootKey;
	int32 lowKey;
	int32 highKey;

	SynthWave();

	/**
	 * Make the wave from a sample of the bank.
	 *
	 * @param sample      The sample as the bank has it.
	 * @param outputRate  The rate of the synthesizer, 16.16; a sample that would be played too
	 *                    slowly at it is doubled.
	 * @return false when the sample cannot be played
	 */
	bool build(const SynthSample &sample, uint32 outputRate);

	/** The sample at a frame, of an 8 or a 16 bit sample. */
	int32 at8(uint32 frame) const { return (int8)_data[frame]; }
	int32 at16(uint32 frame) const { return (int16)(uint16)(_data[frame * 2] | (_data[frame * 2 + 1] << 8)); }

	uint32 dataSize() const { return _data.size(); }

private:
	Common::Array<byte> _data;   // What follows the description, with the bytes that the mixers read past the end.

	bool normalize();
	void mirrorLoop();
	void extend(uint32 extra, bool setFrameCount);
	void upsample();
	void finalize();
	void setHandleSize(uint32 size);
	uint32 handleSize() const { return kHeaderSize + _data.size(); }
};

} // End of namespace QuickTimeModern

#endif
