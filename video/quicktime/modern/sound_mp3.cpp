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

#include "video/quicktime/modern/sound_mp3.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeModern {

Mp3Decoder::Mp3Decoder() : _frameBits(0) {
	memset(_input, 0, sizeof(_input));
	_sync.setup(_input, kInputSize);
	reset();
}

void Mp3Decoder::reset() {
	_sync.resetSync();
	_layer.reset();
}

uint32 Mp3Decoder::decode(int16 *out, int capacity, int &produced) {
	produced = 0;

	uint32 status = _sync.findNextFrame();
	const uint32 severity = status & kMp3SeverityMask;
	if (severity != 0 && severity != kMp3SeverityWarning) {
		if (status == kMp3LostSync)
			_layer.reset();

		return status;
	}

	status = _layer.decodeFrame(_sync, out, capacity, produced);
	_frameBits = _sync.header().frameBits;
	return status;
}

void Mp3Decoder::decodeBytes(const byte *bytes, uint32 size, Common::Array<int16> &out) {
	// A frame of 1152 samples of two channels
	int16 frame[2 * 1152];
	uint32 position = 0;
	bool progressed = true;

	while (progressed) {
		progressed = false;

		while (position < size && freeBytes() > 0) {
			const uint32 count = MIN<uint32>(size - position, (uint32)freeBytes());
			position += (uint32)addInput(bytes + position, (int)count);
			progressed = true;
		}

		for (;;) {
			int produced = 0;
			const uint32 status = decode(frame, (int)sizeof(frame), produced);
			const uint32 severity = status & kMp3SeverityMask;
			if (severity == 0 || severity == kMp3SeverityWarning) {
				for (int i = 0; i < produced / 2; i++)
					out.push_back(frame[i]);

				progressed = true;
				continue;
			}

			// A stream that lost its place looks for it again at once
			if (status == kMp3LostSync)
				continue;

			break;
		}
	}
}

namespace {

// The empty frame that the filler block of a sample rate stands for: its bytes, the bits of the header
// for the version of MPEG and for the rate. A rate that has none leaves all three as they were.
void fillerFrameFormat(uint32 sampleRate, uint32 &frameBytes, uint32 &versionBits, uint32 &rateBits) {
	switch (sampleRate) {
	case 8000:
		frameBytes = 72;
		versionBits = 0;
		rateBits = 0x800;
		break;
	case 11025:
		frameBytes = 52;
		versionBits = 0;
		rateBits = 0;
		break;
	case 12000:
		frameBytes = 48;
		versionBits = 0;
		rateBits = 0x400;
		break;
	case 16000:
		frameBytes = 36;
		versionBits = 0x100000;
		rateBits = 0x800;
		break;
	case 22050:
		frameBytes = 26;
		versionBits = 0x100000;
		rateBits = 0;
		break;
	case 24000:
		frameBytes = 24;
		versionBits = 0x100000;
		rateBits = 0x400;
		break;
	case 32000:
		frameBytes = 144;
		versionBits = 0x180000;
		rateBits = 0x800;
		break;
	case 44100:
		frameBytes = 104;
		versionBits = 0x180000;
		rateBits = 0;
		break;
	case 48000:
		frameBytes = 96;
		versionBits = 0x180000;
		rateBits = 0x400;
		break;
	default:
		break;
	}
}

} // End of anonymous namespace

// Hand the decoder the blocks of a packet while it has room for them. Returns how many bytes of the
// packet it has taken in all.
uint32 Mp3Decoder::feedBlocks(const byte *bytes, uint32 size, uint32 consumed, const PacketFormat &format) {
	const uint32 blockBytes = format.blockBytes;
	uint32 frameBytes = blockBytes;
	uint32 versionBits = blockBytes;
	uint32 rateBits = 0;

	while (size - consumed >= blockBytes) {
		if ((uint32)freeBytes() < blockBytes)
			break;

		const byte *block = bytes + consumed;
		if (READ_BE_UINT32(block) == MKTAG('A', 'C', 'M', 0) && READ_BE_UINT32(block + 4) == MKTAG('c', 'r', 'c', 0)) {
			fillerFrameFormat(format.sampleRate, frameBytes, versionBits, rateBits);
			const uint32 header = (((format.channels != 2 ? 3u : 0u) | 0xFFFF8840u) << 6) | rateBits | versionBits;

			Common::Array<byte> frame;
			frame.resize(frameBytes < 6 ? 6 : frameBytes);
			memset(frame.data(), 0, frame.size());
			WRITE_BE_UINT32(frame.data(), header);
			frame[4] = 0xFE;
			frame[5] = 0xCA;
			for (uint32 i = 0; i < format.framesPerBlock; i++)
				addInput(frame.data(), (int)frameBytes);

			consumed += blockBytes;
		} else {
			consumed += (uint32)addInput(block, (int)blockBytes);
		}
	}

	return consumed;
}

void Mp3Decoder::decodePacket(const byte *bytes, uint32 size, const PacketFormat &format, Common::Array<int16> &out) {
	const uint32 outputBytes = 0x9000;
	const uint32 packetReserve = 2 * format.samplesPerPacket;
	if (packetReserve >= outputBytes || format.blockBytes == 0)
		return;

	int16 frame[2 * 1152];
	uint32 consumed = feedBlocks(bytes, size, 0, format);
	uint32 pcmBytes = 0;
	do {
		int produced = 0;
		const uint32 status = decode(frame, (int)MIN<uint32>(sizeof(frame), outputBytes - pcmBytes), produced);
		const bool pending = consumed < size;
		const uint32 severity = status & kMp3SeverityMask;
		if (severity != 0 && severity != kMp3SeverityWarning) {
			if (severity == kMp3SeverityError)
				return;

			if (!pending && (status == kMp3WaitingForFrame || status == kMp3Searching))
				return;

			consumed = feedBlocks(bytes, size, consumed, format);
		} else {
			for (int i = 0; i < produced / 2; i++)
				out.push_back(frame[i]);

			pcmBytes += (uint32)produced;
			if (pending && bufferedBytes() < (frameBits() >> 3))
				consumed = feedBlocks(bytes, size, consumed, format);
		}
	} while (outputBytes - pcmBytes > packetReserve);
}

} // End of namespace QuickTimeModern
