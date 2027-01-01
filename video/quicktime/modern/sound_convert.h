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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_CONVERT_H
#define VIDEO_QUICKTIME_MODERN_SOUND_CONVERT_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

class Mp3Decoder;
class Qdm2Codec;
class QdmcDecoder;
class PureVoiceDecoder;
class MaceDecoder;

/** The sample formats of a sound description that the sound handler plays. */
enum SoundFormat : uint32 {
	kSoundFormatRaw = MKTAG('r', 'a', 'w', ' '),   // Unsigned 8 bit.
	kSoundFormatTwos = MKTAG('t', 'w', 'o', 's'),  // Signed, big endian.
	kSoundFormatSowt = MKTAG('s', 'o', 'w', 't'),  // Signed, little endian.
	kSoundFormatIn24 = MKTAG('i', 'n', '2', '4'),  // 24 bit integers, big endian.
	kSoundFormatIn32 = MKTAG('i', 'n', '3', '2'),  // 32 bit integers, big endian.
	kSoundFormatFl32 = MKTAG('f', 'l', '3', '2'),  // 32 bit floats, big endian.
	kSoundFormatFl64 = MKTAG('f', 'l', '6', '4'),  // 64 bit floats, big endian.
	kSoundFormatULaw = MKTAG('u', 'l', 'a', 'w'),
	kSoundFormatALaw = MKTAG('a', 'l', 'a', 'w'),
	kSoundFormatIma4 = MKTAG('i', 'm', 'a', '4'),  // Apple IMA 4:1 ADPCM.
	kSoundFormatMace3 = MKTAG('M', 'A', 'C', '3'),
	kSoundFormatMace6 = MKTAG('M', 'A', 'C', '6'),
	kSoundFormatQdm2 = MKTAG('Q', 'D', 'M', '2'),   // QDesign Music 2.
	kSoundFormatQdmc = MKTAG('Q', 'D', 'M', 'C'),   // QDesign Music, the first version.
	kSoundFormatQclp = MKTAG('Q', 'c', 'l', 'p'),   // Qualcomm PureVoice.
	kSoundFormatMp3 = MKTAG('m', 's', 0, 0x55),     // MPEG audio Layer III, the Windows format 0x55.
	kSoundFormatMp3Dot = MKTAG('.', 'm', 'p', '3'), // The same, as the files of other makers call it.
	kSoundFormatMsAdpcm = MKTAG('m', 's', 0, 0x02),  // Microsoft ADPCM, the blocks of a Windows sound.
	kSoundFormatImaWav = MKTAG('m', 's', 0, 0x11)    // IMA ADPCM in the blocks of a Windows sound.
};

/**
 * How the samples of a sound description are laid out in the data: the unit
 * of reading is a packet of one or more frames, and a frame holds one sample
 * of every channel.
 *
 * The plain formats have a packet of one frame. IMA4 has packets of 64 frames
 * that take 34 bytes of each channel, MACE packets of 6 frames, the ADPCM of
 * Windows a block of the size that its format states. A description of
 * version 1 gives the numbers; a description of version 0 gets those that the
 * format has.
 */
struct SoundLayout {
	QuickTime::OSType format;
	uint16 channels;
	uint16 sampleBits;         // The size of a sample in the description.
	uint32 rate16;             // The sample rate, 16.16.
	uint32 framesPerPacket;
	uint32 packetBytes;        // The bytes of a packet of every channel.
	bool variablePackets;      // The samples of the tables are packets of any size, each of framesPerPacket frames.
	bool grouped;              // A sample of the tables is a group of packets, with a duration in frames.
	Common::Array<byte> extraData;  // What the description keeps for the decoder of the format (the 'wave' extension), if it needs it.

	SoundLayout() : format(0), channels(0), sampleBits(0), rate16(0), framesPerPacket(1), packetBytes(0), variablePackets(false), grouped(false) {}

	/**
	 * Read the layout of a sound description.
	 *
	 * @return false for a format that is not played or a description that is
	 *         not usable (no channel, no rate, more than two channels)
	 */
	bool setFromDescription(const QuickTime::SampleDescription &description);

	/**
	 * Whether the format is one of the plain integer formats of a frame per
	 * packet.
	 */
	bool isPlain() const { return format == kSoundFormatRaw || format == kSoundFormatTwos || format == kSoundFormatSowt; }

	/**
	 * Whether the format is MACE, 3:1 or 6:1, which expands to 8 bit samples.
	 */
	bool isMace() const { return format == kSoundFormatMace3 || format == kSoundFormatMace6; }

	/** Whether the format is MPEG audio. */
	bool isMp3() const { return format == kSoundFormatMp3 || format == kSoundFormatMp3Dot; }

	/**
	 * The size of the samples that decoding gives: 8 for the 8 bit formats,
	 * else 16.
	 */
	uint8 decodedBits() const;

	/**
	 * The bytes that hold a number of frames, a multiple of the packet size.
	 */
	uint32 framesToBytes(uint32 frames) const;

	uint32 bytesToFrames(uint32 bytes) const;
};

/**
 * Turn a chunk around in place for a sound that plays backward: the bytes of one packet of every
 * channel change places, 1 swaps bytes, 2 or 4 swap 16 bit units (so a stereo 16 bit sound has its
 * sides exchanged), other sizes (compressed packets) stay as they are. The bytes of MACE are all
 * turned around and changed, a code at the other end of its range for each.
 */
void reverseChunk(Common::Array<byte> &bytes, const SoundLayout &layout);

/**
 * Turns the data of a sound track into samples.
 *
 * The samples come out interleaved: 16 bit signed numbers, or for the 8 bit
 * formats unsigned bytes in the elements of the array. Compressed formats keep
 * a state between calls (the predictor of IMA4), which restart() drops.
 */
class SoundDecoder {
public:
	/**
	 * @param callFrames   How many frames the decoder is asked for at a time,
	 *                     which is the block of the mixer: the headers of the
	 *                     packets are looked at where a block starts.
	 */
	SoundDecoder(const SoundLayout &layout, uint32 callFrames = 704);

	const SoundLayout &layout() const { return _layout; }

	void restart();

	/**
	 * Decode frames that start at a packet.
	 *
	 * @param frames  How many frames; a multiple of the packet size for the packet formats.
	 * @param out     Receives frames * channels samples after what it holds.
	 */
	void decode(const byte *data, uint32 frames, Common::Array<int16> &out);

	/**
	 * Decode samples that are packets of any size, one after the other (the layout says
	 * variablePackets).
	 *
	 * @param size  The bytes of the packets.
	 * @param out   Receives the frames that the bytes complete after what it holds.
	 */
	void decodePackets(const byte *data, uint32 size, Common::Array<int16> &out);

private:
	struct ChannelState {
		int32 predictor;
		int32 stepIndex;
	};

	SoundLayout _layout;
	uint32 _callFrames;
	ChannelState _ima[2];
	Common::SharedPtr<Qdm2Codec> _qdm2;
	Common::SharedPtr<Mp3Decoder> _mp3;
	Common::SharedPtr<QdmcDecoder> _qdmc;
	Common::SharedPtr<PureVoiceDecoder> _pureVoice;
	Common::SharedPtr<MaceDecoder> _mace;

	void decodeIma4(const byte *data, uint32 packets, Common::Array<int16> &out);
	void decodeBlocks(const byte *data, uint32 packets, Common::Array<int16> &out);
	void decodeQdm2(const byte *data, uint32 size, Common::Array<int16> &out);
	void decodeMp3Packets(const byte *data, uint32 packets, Common::Array<int16> &out);
	void decodeQdmc(const byte *data, uint32 packets, Common::Array<int16> &out);
	void decodePureVoice(const byte *data, uint32 packets, Common::Array<int16> &out);
	void decodeMace(const byte *data, uint32 packets, Common::Array<int16> &out);
};

} // End of namespace QuickTimeModern

#endif
