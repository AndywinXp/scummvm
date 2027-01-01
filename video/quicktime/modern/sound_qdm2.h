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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_QDM2_H
#define VIDEO_QUICKTIME_MODERN_SOUND_QDM2_H

#include "common/scummsys.h"

namespace QuickTimeModern {

struct Qdm2Decoder;

/** What the description of a QDesign Music 2 sound says about the stream. */
struct Qdm2Parameters {
	int version;
	int channels;
	int sampleRate;
	int bitRate;
	int samplesPerFrame;
	int samplesPerBlock;
	int packetSize;

	Qdm2Parameters() : version(1), channels(0), sampleRate(0), bitRate(0), samplesPerFrame(0), samplesPerBlock(0), packetSize(0) {}
};

/**
 * Read the stream parameters from the 'wave' extension of a sound description: a 'frma' atom with
 * the format, a 'QDCA' atom with seven numbers, and an atom of no type at the end.
 *
 * @return false when the extension is not one of a QDesign Music 2 stream
 */
bool qdm2ParametersFromExtension(const byte *data, uint32 size, Qdm2Parameters &parameters);

/**
 * The frames of a packet and its bytes, which the decoder works out from the sample rate and the
 * bit rate: the numbers of the description are replaced by them.
 *
 * @return false for numbers that no packet can have been made with
 */
bool qdm2PacketSize(const Qdm2Parameters &parameters, uint32 &frames, uint32 &bytes);

/**
 * The decoder of the QDesign Music 2 format.
 *
 * A packet holds the sound of a frame of 1024, 2048 or 4096 samples for every channel, by the sample
 * rate (below 16000 Hz, below 32000, and above). The decoder makes it in blocks of 64, 128 or 256 samples,
 * from the tones, the noise of every band, the harmonic partials and the sub bands that the packet
 * holds; the blocks overlap, and the decoder keeps the end of one for the next, so packets have to
 * come one after the other.
 */
class Qdm2Codec {
public:
	Qdm2Codec();
	~Qdm2Codec();

	/**
	 * Prepare for the packets of a stream, the first one next.
	 *
	 * @return false for numbers that no packet can have been made with
	 */
	bool configure(const Qdm2Parameters &parameters);

	/** Start the stream over: the next packet is the first one. */
	void restart();

	uint32 framesPerPacket() const { return (uint32)_parameters.samplesPerFrame; }

	uint32 packetBytes() const { return (uint32)_parameters.packetSize; }

	/** The bytes that have to be readable after the end of a packet. */
	enum {
		kPadding = 65536
	};

	/**
	 * Decode a packet.
	 *
	 * @param packet  Its bytes; a damaged packet makes the decoder read past its end, so kPadding
	 *                bytes that are zero have to follow the last one.
	 * @param out     Receives framesPerPacket() frames, a sample of every channel one after the other.
	 */
	void decodePacket(const byte *packet, int16 *out);

private:
	Qdm2Decoder *_state;
	Qdm2Parameters _parameters;
	bool _configured;
};

} // End of namespace QuickTimeModern

#endif
