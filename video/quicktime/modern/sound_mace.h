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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MACE_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MACE_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The expanders of Macintosh Audio Compression and Expansion, 3:1 and 6:1.
 *
 * A packet of six frames takes two bytes of each channel for 3:1 and one for 6:1, and becomes
 * unsigned 8 bit samples. Every channel has a state that goes on from one call to the next, so that
 * the packets of a track are expanded as one stream.
 */
class MaceDecoder {
public:
	MaceDecoder();

	/**
	 * Set the ratio and the number of channels, and start over.
	 *
	 * @param sixToOne  Whether it is 6:1; else 3:1.
	 * @param channels  1 or 2.
	 */
	void configure(bool sixToOne, uint32 channels);

	void restart();

	/**
	 * Expand packets.
	 *
	 * @param packets  The packets, the bytes of every channel one after the other in each.
	 * @param out      Receives 6 frames for every packet, the channels interleaved: one sample, 0
	 *                 to 255, in each element.
	 */
	void decode(const byte *packets, uint32 count, int16 *out);

private:
	struct Channel {
		int32 stepSize;
		int32 runningValue;
		int32 lastValue;      // 6:1 only: the last value and the gain that follows its sign
		int32 gain;
		int32 carry[3];       // 6:1 only: the last three values, which the six samples of a byte reach back to
	};

	bool _sixToOne;
	uint32 _channels;
	Channel _state[2];

	static int32 level(int32 stepSize, int32 code, bool twoBit);
	static int32 nextStep(int32 stepSize, int32 code, bool twoBit);
	static byte sampleByte(int32 value);

	int32 expandThreeToOne(Channel &channel, int32 code, bool twoBit);
	int32 expandSixToOne(Channel &channel, int32 code, bool twoBit);
	void expandPacketThree(Channel &channel, const byte *bytes, byte *samples);
	void expandPacketSix(Channel &channel, byte code, byte *samples);
};

} // End of namespace QuickTimeModern

#endif
