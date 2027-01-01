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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_TONE_H
#define VIDEO_QUICKTIME_MODERN_SOUND_TONE_H

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The tone controls of a sound channel in 4.1.2 and 5.02: a bass shelf and a treble shelf, two
 * second order filters that run side by side on every channel of the sound and are added, in 14
 * bit fixed point with 15 bit coefficients.
 *
 * The bass shelf turns at 165 Hz; the treble shelf turns at 0.325 times the rate of the sound,
 * at most 6000 Hz. Each gain is between -8 and 8 dB (the controls count in steps of 1/32 dB
 * between -256 and 256), a negative gain cuts. The coefficients are worked out from the rate that
 * the sound that plays was handed over with, when a sound starts and whenever a gain changes. The
 * filter keeps the last inputs and outputs of each channel from one block to the next, also
 * across sounds; switching the controls off forgets them.
 *
 * The filter sits in the sound chain in front of the rate conversion, so it works on the samples
 * as the description of the track gives them: 16 bit numbers, or unsigned bytes for an 8 bit
 * sound, one or two channels. A block is at most blockFrames() frames.
 */
class SoundToneFilter {
public:
	SoundToneFilter();

	/** The release: 5.02 differs from 4.1.2 in the 16 bit mono path. */
	void setVersion(QuickTime::Version version);

	/**
	 * The controls of the track, as the sound handler hands them to the channel. Both at 0
	 * switches the filter off; otherwise it is switched on (with clear histories, when it was
	 * off) and the gains are set if both are within -256..256.
	 */
	void setControls(int16 bass, int16 treble);

	bool isOn() const { return _on; }

	/**
	 * A sound starts: the coefficients are worked out again, for its frame rate (16.16), at the
	 * next block.
	 */
	void startSound(uint32 rate16);

	/** The frames of the largest block that the filter works on, for a sound at a rate (16.16). */
	uint32 blockFrames(uint32 rate16) const;

	/**
	 * Filter a block.
	 *
	 * @param source       The frames, interleaved; unsigned bytes in the elements for 8 bit.
	 * @param destination  Receives as many elements; may be the source.
	 * @param bits         8 or 16.
	 * @param channels     1 or 2.
	 * @param filtered     Receives the same frames as 16 bit numbers, whatever the size of the sound; 0 for none.
	 */
	void process(const int16 *source, int16 *destination, uint32 frames, uint8 bits, uint16 channels, int16 *filtered = nullptr);

	float bassGain() const { return _bassGain; }
	float trebleGain() const { return _trebleGain; }

private:
	// The last two inputs and outputs of one shelf of one channel
	struct ShelfHistory {
		int16 in1, in2, out1, out2;
	};

	struct ChannelHistory {
		ShelfHistory bass;
		ShelfHistory treble;
	};

	QuickTime::Version _version;
	bool _on;
	bool _changed;                      // The coefficients must be worked out before the next block.
	uint32 _rate16;
	float _bassGain;                    // dB
	float _trebleGain;
	int16 _bass[5];                     // c0 to c4 of each shelf
	int16 _treble[5];
	ChannelHistory _channel[2];

	void updateCoefficients();
	void processBytes(const int16 *source, int16 *destination, uint32 frames, uint16 channels, int16 *filtered);
	void processWords(const int16 *source, int16 *destination, uint32 frames, uint16 channels, int16 *filtered);
};

} // End of namespace QuickTimeModern

#endif
