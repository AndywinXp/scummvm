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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_QDMC_H
#define VIDEO_QUICKTIME_MODERN_SOUND_QDMC_H

#include "common/array.h"

#include "video/quicktime/modern/sound_qdmc_bits.h"
#include "video/quicktime/modern/sound_qdmc_fft.h"
#include "video/quicktime/modern/sound_qdmc_tables.h"

namespace QuickTimeModern {

/** What the description of a QDMC sound says about the stream. */
struct QdmcParameters {
	int version;
	int channels;
	int sampleRate;
	int bitRate;

	QdmcParameters() : version(1), channels(0), sampleRate(0), bitRate(0) {}
};

/**
 * Read the stream parameters from the 'wave' extension of a sound description: a 'frma' atom with
 * the format and then a 'QDCA' atom with the version, the channels, the sample rate and the bit
 * rate, and numbers that the decoder works out again.
 *
 * @return false when the extension is not one of a QDMC stream
 */
bool qdmcParametersFromExtension(const byte *data, uint32 size, QdmcParameters &parameters);

/**
 * The size of a packet of a stream: the frames of every channel that it holds, and its bytes.
 *
 * @return false for numbers that no packet can have been made with
 */
bool qdmcPacketSize(const QdmcParameters &parameters, uint32 &frames, uint32 &bytes);

/**
 * Decoder of the QDesign Music format (QDMC, the first one).
 *
 * A packet holds the sound of a frame of 2048, 4096 or 8192 samples for every
 * channel, by the sample rate (below 16000 Hz, below 32000, and above). It
 * says how loud every band of the spectrum is, as noise, and a list of tones
 * that start in the 32 blocks of the frame, in five groups from a few strong
 * ones that last through most of the frame to many that last one block. The
 * decoder builds the spectrum of every block of 64, 128 or 256 bins from
 * them, turns it into samples, and adds the blocks over each other by half.
 *
 * The noise comes from a generator that goes on from one stream to the next,
 * as it is in the original, so the same packets give the same sound only from
 * the start of the first stream.
 */
class QdmcDecoder {
public:
	QdmcDecoder();

	/**
	 * Prepare for the packets of a stream, the first one next.
	 *
	 * @return false for numbers that no packet can have been made with
	 */
	bool configure(const QdmcParameters &parameters);

	/** Start the stream over: the next packet is the first one. */
	void restart();

	/** The samples of a channel that a packet holds. */
	uint32 framesPerPacket() const { return _frameSamples; }

	/** The bytes of a packet, of all the channels. */
	uint32 packetBytes() const { return _packetBytes; }

	/**
	 * Decode a packet.
	 *
	 * @param packet  Its bytes; what is missing from its end reads as zero.
	 * @param out     Receives framesPerPacket() frames, a sample of every channel one after the
	 *                other.
	 */
	void decodePacket(const byte *packet, uint32 size, int16 *out);

private:
	enum {
		kBlocksPerFrame = 32,
		kRowsPerFrame = 16,       // Rows of the gains of the bands: one for two blocks
		kGroups = 5,
		kMaxEvents = 10000,
		kSavedPacketLimit = 4096
	};

	struct Event {
		int16 start;
		int16 index;
		int16 amplitude;
		uint8 channel;
		uint8 phase;
	};

	int _channels;
	int _frameSamples;
	int _frameOrder;
	int _blockSamples;        // The bins of a block, and the samples that a block adds to the sound
	int _blockOrder;
	int _maxBin;
	int _layout;
	int _bandCount;
	uint32 _packetBytes;

	QdmcHuffman _huffman[kQdmcHuffmanTrees];
	QdmcTransform _transform;
	float _sines[512];
	float _toneWindows[kGroups][31];
	Common::Array<float> _bandWindows;
	Common::Array<float> _envelope;
	Common::Array<float> _real[2];            // The spectrum of the blocks of this frame and of the next one, a row of bins for every block
	Common::Array<float> _imag[2];
	Common::Array<float> _transformed;
	Common::Array<float> _ring;               // The sound, with room for the blocks that are not complete yet
	int _spectrumOffset;
	int _ringPosition;
	int _cursor;
	int _blockIndex;

	Common::Array<byte> _packet;
	byte _saved[kSavedPacketLimit];
	bool _savedValid;
	bool _savedUsed;
	bool _packetError;
	QdmcBitReader _bits;

	uint8 _bandGains[2][kRowsPerFrame][kQdmcMaxBands];
	Common::Array<Event> _events;
	int _groupNext[kGroups];                   // The event that comes next in every group, -1 for a group without
	int _groupEnd[kGroups];
	int32 _noiseSeed;

	void startFrame(const byte *packet, uint32 size);
	const float *decodeBlock();

	void readBandGains();
	void readEvents();
	void readEventGroup(int group);
	void applyEvents(int block);

	void synthesizeNoise(int channel, int block);
	void addBandEnvelope(float gain, int first, int last, int band);
	void addTone(const Event &event, int group);
	void addSingleTone(const Event &event);
	void transformBlock(int channel, int block);
};

} // End of namespace QuickTimeModern

#endif
