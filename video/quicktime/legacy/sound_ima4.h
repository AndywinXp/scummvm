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

#ifndef VIDEO_QUICKTIME_LEGACY_SOUND_IMA4_H
#define VIDEO_QUICKTIME_LEGACY_SOUND_IMA4_H

#include "common/scummsys.h"

namespace QuickTimeLegacy {

/**
 * The 'ima4' decoder of a legacy sound track.
 *
 * Audio::makeADPCMStream() with the Apple flavour is not used: it takes the
 * predictor of every packet from its header and rounds the steps differently,
 * so its samples are not the ones of the original. This decoder keeps the
 * state from one packet to the next, as the original does, and follows the
 * header of the first packet of a piece only when it does not continue the
 * state.
 *
 * A packet holds 64 frames of one channel in 34 bytes: a 2 byte header (the
 * high 9 bits of the predictor and a 7 bit step index) and 32 bytes of 4 bit
 * codes, low nibble first. In stereo the packets of the two channels alternate.
 */
class Ima4Decoder {
public:
	/**
	 * @param modern  The decoder of 2.12: little endian samples,
	 *                8 or 16 bit, and the channels the other way round for
	 *                stereo. Otherwise the decoder of 2.01: 16 bit samples as
	 *                big endian words whose second byte is 0xFF for a
	 *                negative sample.
	 */
	explicit Ima4Decoder(bool modern);

	/**
	 * Starts again from silence: the predictor and the step index of both
	 * channels go back to 0.
	 */
	void reset();

	/**
	 * Decodes whole packets.
	 *
	 * The 8 bit samples of the modern decoder are signed. A stereo piece holds
	 * 68 bytes for 64 frames.
	 *
	 * @param dst         Receives 64 frames per packet, interleaved for stereo.
	 * @param packets     Packets of 64 frames, 1 or more.
	 * @param sixteenBit  16 bit samples, else 8 bit (the 2.01 decoder always
	 *                    writes 16 bit).
	 */
	void decode(const byte *src, byte *dst, uint32 packets, bool stereo, bool sixteenBit);

private:
	struct Channel {
		int32 predictor;
		int32 stepIndex;
	};

	void decodeChannel(Channel &channel, const byte *src, byte *dst, uint32 packets, bool stereo, bool sixteenBit);
	void takeHeader(Channel &channel, const byte *packet) const;
	void store(byte *dst, int32 sample, bool sixteenBit) const;

	bool _modern;
	Channel _channels[2];
};

} // End of namespace QuickTimeLegacy

#endif
