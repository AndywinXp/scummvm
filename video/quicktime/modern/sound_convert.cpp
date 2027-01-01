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

#include "video/quicktime/modern/sound_convert.h"

#include "audio/audiostream.h"
#include "audio/decoders/adpcm.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/util.h"

#include "video/quicktime/modern/sound_mace.h"
#include "video/quicktime/modern/sound_mp3.h"
#include "video/quicktime/modern/sound_mp3_stream.h"
#include "video/quicktime/modern/sound_purevoice.h"
#include "video/quicktime/modern/sound_qdm2.h"
#include "video/quicktime/modern/sound_qdmc.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The IMA ADPCM step sizes and the change of the step index that a code makes
const int32 kImaStepSizes[89] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
	253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
	3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
	32767
};

const int32 kImaIndexAdjust[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

// The frames of a packet of IMA4 and its bytes for each channel
const uint32 kImaFramesPerPacket = 64;
const uint32 kImaBytesPerChannelPacket = 34;

int16 expandMuLaw(byte code) {
	const int32 inverted = ~code & 0xFF;
	const int32 exponent = (inverted >> 4) & 7;
	const int32 mantissa = inverted & 0x0F;
	const int32 magnitude = (((mantissa << 3) + 0x84) << exponent) - 0x84;
	return (int16)((inverted & 0x80) ? -magnitude : magnitude);
}

int16 expandALaw(byte code) {
	const int32 value = code ^ 0x55;
	const int32 exponent = (value >> 4) & 7;
	const int32 mantissa = value & 0x0F;
	const int32 magnitude = exponent == 0 ? (mantissa << 4) + 8 : ((mantissa << 4) + 0x108) << (exponent - 1);
	return (int16)((value & 0x80) ? magnitude : -magnitude);
}

// The samples of 32 and 64 bit floats are cut toward zero, as the original converts them
int16 floatToSample(double value) {
	if (value != value)
		return 0;

	const double scaled = value * 32767.0;
	if (scaled >= 9223372036854775807.0 || scaled <= -9223372036854775808.0)
		return 0;

	return (int16)(int32)(int64)scaled;
}

} // End of anonymous namespace

bool SoundLayout::setFromDescription(const SampleDescription &description) {
	const SoundFields &sound = description.sound;

	format = description.format ? description.format : (OSType)kSoundFormatRaw;
	channels = sound.channels;
	sampleBits = sound.sampleSize;

	// A description that says no compression is the plain format of its sample size
	if (format == MKTAG('N', 'O', 'N', 'E'))
		format = sampleBits != 8 ? (OSType)kSoundFormatTwos : (OSType)kSoundFormatRaw;

	rate16 = sound.sampleRate;
	framesPerPacket = 1;
	packetBytes = 0;
	variablePackets = false;
	grouped = isMace() && sound.compressionId == -2;
	extraData.clear();

	if (channels == 0 || channels > 2 || rate16 == 0)
		return false;

	if (isPlain()) {
		if (sampleBits != 8 && sampleBits != 16)
			return false;

		if (format == kSoundFormatRaw && sampleBits != 8)
			return false;

		packetBytes = channels * (sampleBits >> 3);
		return true;
	}

	switch (format) {
	case kSoundFormatIn24:
		packetBytes = 3 * channels;
		break;
	case kSoundFormatIn32:
	case kSoundFormatFl32:
		packetBytes = 4 * channels;
		break;
	case kSoundFormatFl64:
		packetBytes = 8 * channels;
		break;
	case kSoundFormatULaw:
	case kSoundFormatALaw:
		packetBytes = channels;
		break;
	case kSoundFormatIma4:
		framesPerPacket = kImaFramesPerPacket;
		packetBytes = kImaBytesPerChannelPacket * channels;
		break;
	case kSoundFormatMsAdpcm:
	case kSoundFormatImaWav:
		// the blocks are what the description states, and nothing else says how long they are
		framesPerPacket = 0;
		packetBytes = 0;
		break;
	case kSoundFormatQdm2: {
		// The numbers of the stream are in the extension. Its packets are the samples of the table, and the
		// decoder says how many frames each holds, unless the description gives the packet size itself
		extraData.clear();
		for (uint i = 0; i < description.extensions.size(); i++) {
			if (description.extensions[i].type == MKTAG('w', 'a', 'v', 'e'))
				extraData = description.extensions[i].data;
		}

		Qdm2Parameters parameters;
		uint32 frames, bytes;
		if (!qdm2ParametersFromExtension(extraData.data(), extraData.size(), parameters) || parameters.channels != channels ||
				!qdm2PacketSize(parameters, frames, bytes))
			return false;

		if (sound.compressionId == -2) {
			framesPerPacket = frames;
			variablePackets = true;
			return true;
		}

		// Packets of one size: the description has to say them
		if (sound.version < 1 || sound.samplesPerPacket == 0 || sound.bytesPerFrame == 0)
			return false;

		framesPerPacket = sound.samplesPerPacket;
		packetBytes = sound.bytesPerFrame;
		return true;
	}
	case kSoundFormatQdmc: {
		// The numbers of the stream are in the extension, and they say how long a packet is
		extraData.clear();
		for (uint i = 0; i < description.extensions.size(); i++) {
			if (description.extensions[i].type == MKTAG('w', 'a', 'v', 'e'))
				extraData = description.extensions[i].data;
		}

		QdmcParameters parameters;
		uint32 frames, bytes;
		if (!qdmcParametersFromExtension(extraData.data(), extraData.size(), parameters) || parameters.channels != channels ||
				!qdmcPacketSize(parameters, frames, bytes))
			return false;

		framesPerPacket = frames;
		packetBytes = bytes;
		return true;
	}
	case kSoundFormatMp3:
	case kSoundFormatMp3Dot: {
		// The stream is described by the extension. Its frames are the samples of the table, of the sizes that
		// the table gives, or packets of one size that the description states
		extraData.clear();
		for (uint i = 0; i < description.extensions.size(); i++) {
			if (description.extensions[i].type == MKTAG('w', 'a', 'v', 'e'))
				extraData = description.extensions[i].data;
		}

		Mp3WaveFormat wave;
		Mp3PacketInfo info;
		if (!mp3WaveFormatFromExtension(extraData.data(), extraData.size(), format, wave) || !mp3PacketInfo(wave, info))
			return false;

		if (sound.compressionId == -2) {
			framesPerPacket = wave.samplesPerFrame();
			variablePackets = true;
			return true;
		}

		if (sound.version < 1 || sound.samplesPerPacket == 0 || sound.bytesPerFrame == 0)
			return false;

		framesPerPacket = sound.samplesPerPacket;
		packetBytes = sound.bytesPerFrame;
		return true;
	}
	case kSoundFormatQclp:
		// A frame of 160 samples; the packet is 35 bytes at the full rate and less at the others,
		// which a description of version 1 tells
		if (channels != 1)
			return false;

		framesPerPacket = 160;
		packetBytes = 35;
		break;
	case kSoundFormatMace3:
		framesPerPacket = 6;
		packetBytes = 2 * channels;
		break;
	case kSoundFormatMace6:
		framesPerPacket = 6;
		packetBytes = channels;
		break;
	default:
		return false;
	}

	if (sound.version >= 1 && sound.samplesPerPacket && sound.bytesPerFrame) {
		framesPerPacket = sound.samplesPerPacket;
		packetBytes = sound.bytesPerFrame;
	}

	if (format == kSoundFormatQclp && (framesPerPacket != 160 || packetBytes > 35))
		return false;

	if (isMace() && (framesPerPacket != 6 || packetBytes != (format == kSoundFormatMace3 ? 2u : 1u) * channels))
		return false;

	return packetBytes != 0 && framesPerPacket != 0;
}

uint8 SoundLayout::decodedBits() const {
	return (isPlain() && sampleBits == 8) || isMace() ? 8 : 16;
}

uint32 SoundLayout::framesToBytes(uint32 frames) const {
	return (frames / framesPerPacket) * packetBytes;
}

uint32 SoundLayout::bytesToFrames(uint32 bytes) const {
	return (bytes / packetBytes) * framesPerPacket;
}

// The code that a byte of MACE data gets when the data is turned around: the sign of each code goes
// to the other end of its range
static const byte kMaceTurned[256] = {
	0x20, 0x00, 0x60, 0x40, 0xa0, 0x80, 0xe0, 0xc0, 0x28, 0x08, 0x68, 0x48, 0xa8, 0x88, 0xe8, 0xc8,
	0x30, 0x10, 0x70, 0x50, 0xb0, 0x90, 0xf0, 0xd0, 0x38, 0x18, 0x78, 0x58, 0xb8, 0x98, 0xf8, 0xd8,
	0x21, 0x01, 0x61, 0x41, 0xa1, 0x81, 0xe1, 0xc1, 0x29, 0x09, 0x69, 0x49, 0xa9, 0x89, 0xe9, 0xc9,
	0x31, 0x11, 0x71, 0x51, 0xb1, 0x91, 0xf1, 0xd1, 0x39, 0x19, 0x79, 0x59, 0xb9, 0x99, 0xf9, 0xd9,
	0x22, 0x02, 0x62, 0x42, 0xa2, 0x82, 0xe2, 0xc2, 0x2a, 0x0a, 0x6a, 0x4a, 0xaa, 0x8a, 0xea, 0xca,
	0x32, 0x12, 0x72, 0x52, 0xb2, 0x92, 0xf2, 0xd2, 0x3a, 0x1a, 0x7a, 0x5a, 0xba, 0x9a, 0xfa, 0xda,
	0x23, 0x03, 0x63, 0x43, 0xa3, 0x83, 0xe3, 0xc3, 0x2b, 0x0b, 0x6b, 0x4b, 0xab, 0x8b, 0xeb, 0xcb,
	0x33, 0x13, 0x73, 0x53, 0xb3, 0x93, 0xf3, 0xd3, 0x3b, 0x1b, 0x7b, 0x5b, 0xbb, 0x9b, 0xfb, 0xdb,
	0x24, 0x04, 0x64, 0x44, 0xa4, 0x84, 0xe4, 0xc4, 0x2c, 0x0c, 0x6c, 0x4c, 0xac, 0x8c, 0xec, 0xcc,
	0x34, 0x14, 0x74, 0x54, 0xb4, 0x94, 0xf4, 0xd4, 0x3c, 0x1c, 0x7c, 0x5c, 0xbc, 0x9c, 0xfc, 0xdc,
	0x25, 0x05, 0x65, 0x45, 0xa5, 0x85, 0xe5, 0xc5, 0x2d, 0x0d, 0x6d, 0x4d, 0xad, 0x8d, 0xed, 0xcd,
	0x35, 0x15, 0x75, 0x55, 0xb5, 0x95, 0xf5, 0xd5, 0x3d, 0x1d, 0x7d, 0x5d, 0xbd, 0x9d, 0xfd, 0xdd,
	0x26, 0x06, 0x66, 0x46, 0xa6, 0x86, 0xe6, 0xc6, 0x2e, 0x0e, 0x6e, 0x4e, 0xae, 0x8e, 0xee, 0xce,
	0x36, 0x16, 0x76, 0x56, 0xb6, 0x96, 0xf6, 0xd6, 0x3e, 0x1e, 0x7e, 0x5e, 0xbe, 0x9e, 0xfe, 0xde,
	0x27, 0x07, 0x67, 0x47, 0xa7, 0x87, 0xe7, 0xc7, 0x2f, 0x0f, 0x6f, 0x4f, 0xaf, 0x8f, 0xef, 0xcf,
	0x37, 0x17, 0x77, 0x57, 0xb7, 0x97, 0xf7, 0xd7, 0x3f, 0x1f, 0x7f, 0x5f, 0xbf, 0x9f, 0xff, 0xdf
};

void reverseChunk(Common::Array<byte> &bytes, const SoundLayout &layout) {
	const uint32 frameBytes = layout.packetBytes;
	if (layout.isMace()) {
		const uint32 count = bytes.size();
		for (uint32 i = 0; i < count / 2; i++) {
			const byte head = bytes[i];
			bytes[i] = kMaceTurned[bytes[count - 1 - i]];
			bytes[count - 1 - i] = kMaceTurned[head];
		}
	} else if (frameBytes == 1) {
		const uint32 count = bytes.size();
		for (uint32 i = 0; i < count / 2; i++)
			SWAP(bytes[i], bytes[count - 1 - i]);
	} else if (frameBytes == 2 || frameBytes == 4) {
		const uint32 units = bytes.size() / 2;
		for (uint32 i = 0; i < units / 2; i++) {
			SWAP(bytes[2 * i], bytes[2 * (units - 1 - i)]);
			SWAP(bytes[2 * i + 1], bytes[2 * (units - 1 - i) + 1]);
		}
	}
}

SoundDecoder::SoundDecoder(const SoundLayout &layout, uint32 callFrames) : _layout(layout), _callFrames(callFrames) {
	restart();
}

void SoundDecoder::restart() {
	for (uint i = 0; i < 2; i++) {
		_ima[i].predictor = 0;
		_ima[i].stepIndex = 0;
	}

	if (_mp3)
		_mp3->reset();

	if (_qdm2)
		_qdm2->restart();

	if (_qdmc)
		_qdmc->restart();

	if (_pureVoice)
		_pureVoice->restart();

	if (_mace)
		_mace->restart();
}

void SoundDecoder::decode(const byte *data, uint32 frames, Common::Array<int16> &out) {
	const uint32 samples = frames * _layout.channels;
	const uint32 first = out.size();
	out.resize(first + samples);
	int16 *destination = out.data() + first;

	switch (_layout.format) {
	case kSoundFormatRaw:
		for (uint32 i = 0; i < samples; i++)
			destination[i] = data[i];

		break;
	case kSoundFormatTwos:
	case kSoundFormatSowt:
		if (_layout.sampleBits == 8) {
			for (uint32 i = 0; i < samples; i++)
				destination[i] = data[i] ^ 0x80;
		} else if (_layout.format == kSoundFormatTwos) {
			for (uint32 i = 0; i < samples; i++)
				destination[i] = READ_BE_INT16(data + 2 * i);
		} else {
			for (uint32 i = 0; i < samples; i++)
				destination[i] = READ_LE_INT16(data + 2 * i);
		}

		break;
	case kSoundFormatIn24:
		// The two high bytes of each 24 bit number
		for (uint32 i = 0; i < samples; i++)
			destination[i] = READ_BE_INT16(data + 3 * i);

		break;
	case kSoundFormatIn32:
		for (uint32 i = 0; i < samples; i++)
			destination[i] = (int16)(READ_BE_UINT32(data + 4 * i) >> 16);

		break;
	case kSoundFormatFl32:
		for (uint32 i = 0; i < samples; i++) {
			const uint32 bits = READ_BE_UINT32(data + 4 * i);
			float value;
			memcpy(&value, &bits, sizeof(value));
			destination[i] = floatToSample((double)value);
		}

		break;
	case kSoundFormatFl64:
		for (uint32 i = 0; i < samples; i++) {
			const uint64 bits = READ_BE_UINT64(data + 8 * i);
			double value;
			memcpy(&value, &bits, sizeof(value));
			destination[i] = floatToSample(value);
		}

		break;
	case kSoundFormatULaw:
		for (uint32 i = 0; i < samples; i++)
			destination[i] = expandMuLaw(data[i]);

		break;
	case kSoundFormatALaw:
		for (uint32 i = 0; i < samples; i++)
			destination[i] = expandALaw(data[i]);

		break;
	case kSoundFormatIma4:
		out.resize(first);
		decodeIma4(data, frames / kImaFramesPerPacket, out);
		break;
	case kSoundFormatMsAdpcm:
	case kSoundFormatImaWav:
		out.resize(first);
		decodeBlocks(data, frames / _layout.framesPerPacket, out);
		break;
	case kSoundFormatQdmc:
		out.resize(first);
		decodeQdmc(data, frames / _layout.framesPerPacket, out);
		break;
	case kSoundFormatQdm2:
		out.resize(first);
		decodeQdm2(data, _layout.framesToBytes(frames), out);
		break;
	case kSoundFormatMp3:
	case kSoundFormatMp3Dot:
		out.resize(first);
		decodeMp3Packets(data, frames / _layout.framesPerPacket, out);
		break;
	case kSoundFormatQclp:
		out.resize(first);
		decodePureVoice(data, frames / _layout.framesPerPacket, out);
		break;
	case kSoundFormatMace3:
	case kSoundFormatMace6:
		out.resize(first);
		decodeMace(data, frames / _layout.framesPerPacket, out);
		break;
	default:
		for (uint32 i = 0; i < samples; i++)
			destination[i] = 0;

		break;
	}
}

// The blocks of the ADPCM of Windows: every block starts with the numbers that its decoding needs,
// so what comes before it does not matter
void SoundDecoder::decodeBlocks(const byte *data, uint32 packets, Common::Array<int16> &out) {
	const uint32 blockBytes = _layout.packetBytes;
	const uint32 blockFrames = _layout.framesPerPacket;
	const uint32 channels = _layout.channels;
	const uint32 frames = packets * blockFrames;
	const uint32 first = out.size();
	out.resize(first + frames * channels);
	if (packets == 0)
		return;

	int16 *destination = out.data() + first;
	if (_layout.format == kSoundFormatImaWav) {
		// The first frame of a block is the predictor of its header and the nibbles follow, the low
		// one first. The channels take turns in groups of four bytes, and a block of a sound with
		// two channels has the headers of both before them.
		for (uint32 block = 0; block < packets; block++) {
			const byte *source = data + block * blockBytes;
			int16 *target = destination + block * blockFrames * channels;
			for (uint32 channel = 0; channel < channels; channel++) {
				int32 predictor = READ_LE_INT16(source + 4 * channel);
				int32 stepIndex = source[4 * channel + 2] > 88 ? 88 : source[4 * channel + 2];
				const byte *cursor = source + 4 * channels + 4 * channel;
				target[channel] = (int16)predictor;

				for (uint32 frame = 1; frame < blockFrames; frame++) {
					const uint32 index = frame - 1;
					const byte codes = cursor[(index / 8) * 4 * channels + (index % 8) / 2];
					const uint32 nibble = (index & 1) ? codes >> 4 : codes & 0x0F;
					const int32 step = kImaStepSizes[stepIndex];

					int32 delta = step >> 3;
					if (nibble & 4)
						delta += step;

					if (nibble & 2)
						delta += step >> 1;

					if (nibble & 1)
						delta += step >> 2;

					if (nibble & 8)
						delta = -delta;

					predictor = CLIP<int32>(predictor + delta, -32768, 32767);
					target[frame * channels + channel] = (int16)predictor;
					stepIndex = CLIP<int32>(stepIndex + kImaIndexAdjust[nibble], 0, 88);
				}
			}
		}

		return;
	}

	Common::MemoryReadStream *stream = new Common::MemoryReadStream(data, packets * blockBytes);
	Common::ScopedPtr<Audio::SeekableAudioStream> decoder(Audio::makeADPCMStream(stream, DisposeAfterUse::YES, packets * blockBytes, Audio::kADPCMMS,
		(int)(_layout.rate16 >> 16), channels, blockBytes));
	const uint32 wanted = frames * channels;
	uint32 got = 0;
	while (decoder && got < wanted) {
		const int made = decoder->readBuffer(destination + got, (int)(wanted - got));
		if (made <= 0)
			break;

		got += (uint32)made;
	}

	for (; got < wanted; got++)
		destination[got] = 0;
}

// Whole packets are decoded in calls of a few at a time. A call looks at the header of its first
// packet only, to start again when the step index differs or the predictor is far from the one that
// the decoder reached; the packets after it go on from the state of the one before.
void SoundDecoder::decodeIma4(const byte *data, uint32 packets, Common::Array<int16> &out) {
	const uint32 channels = _layout.channels;
	const uint32 packetBytes = kImaBytesPerChannelPacket * channels;
	const uint32 first = out.size();
	out.resize(first + packets * kImaFramesPerPacket * channels);

	const uint32 packetsPerCall = MAX<uint32>(1, _callFrames / kImaFramesPerPacket);
	for (uint32 done = 0; done < packets; done += packetsPerCall) {
		const uint32 count = MIN(packetsPerCall, packets - done);
		const byte *call = data + done * packetBytes;

		for (uint32 channel = 0; channel < channels; channel++) {
			const byte *packet = call + kImaBytesPerChannelPacket * channel;
			ChannelState &state = _ima[channel];

			const uint32 header = READ_BE_UINT16(packet);
			const int32 headerIndex = header & 0x7F;
			const int32 headerPredictor = (int16)(header & 0xFF80);
			if (state.stepIndex != headerIndex || ABS(headerPredictor - state.predictor) > 127) {
				state.stepIndex = headerIndex;
				state.predictor = headerPredictor;
			}

			int32 predictor = state.predictor;
			int32 stepIndex = state.stepIndex;
			// An index above the table is a damaged header: its step is none
			int32 step = stepIndex < 89 ? kImaStepSizes[stepIndex] : 0;
			const byte *cursor = packet + 2;
			int16 *destination = out.data() + first + done * kImaFramesPerPacket * channels + channel;

			for (uint32 p = 0; p < count; p++) {
				byte codes = 0;
				for (uint32 i = 0; i < kImaFramesPerPacket; i++) {
					uint32 nibble;
					if (i & 1) {
						nibble = codes >> 4;
					} else {
						codes = *cursor++;
						nibble = codes & 0x0F;
					}

					int32 difference = 0;
					if (nibble & 4)
						difference += step;

					if (nibble & 2)
						difference += step >> 1;

					if (nibble & 1)
						difference += step >> 2;

					int32 delta = (step >> 3) + difference;
					if (nibble & 8)
						delta = -delta;

					predictor = CLIP<int32>(predictor + delta, -32768, 32767);
					*destination = (int16)predictor;
					destination += channels;

					stepIndex = CLIP<int32>(stepIndex + kImaIndexAdjust[nibble], 0, 88);
					step = kImaStepSizes[stepIndex];
				}

				// On to the data of the next packet of this channel, past its header
				cursor += 2 + (channels - 1) * kImaBytesPerChannelPacket;
			}

			state.predictor = predictor;
			state.stepIndex = stepIndex;
		}
	}
}

void SoundDecoder::decodePackets(const byte *data, uint32 size, Common::Array<int16> &out) {
	if (_layout.format == kSoundFormatQdm2) {
		decodeQdm2(data, size, out);
		return;
	}

	if (!_mp3)
		_mp3.reset(new Mp3Decoder());

	_mp3->decodeBytes(data, size, out);
}

// The packets of an MPEG audio stream of fixed packets. A stream that says variable bit rate has its
// bytes fed whole; any other has the decoder fed one packet at a time, in the blocks of its format.
void SoundDecoder::decodeMp3Packets(const byte *data, uint32 packets, Common::Array<int16> &out) {
	Mp3WaveFormat wave;
	Mp3PacketInfo info;
	if (!mp3WaveFormatFromExtension(_layout.extraData.data(), _layout.extraData.size(), _layout.format, wave) || !mp3PacketInfo(wave, info))
		return;

	if (!_mp3)
		_mp3.reset(new Mp3Decoder());

	if (info.variable) {
		_mp3->decodeBytes(data, packets * _layout.packetBytes, out);
		return;
	}

	Mp3Decoder::PacketFormat format;
	format.blockBytes = info.bytesPerPacket;
	format.framesPerBlock = wave.framesPerBlock;
	format.samplesPerPacket = info.samplesPerPacket;
	format.sampleRate = _layout.rate16 >> 16;
	format.channels = _layout.channels;
	for (uint32 i = 0; i < packets; i++)
		_mp3->decodePacket(data + i * _layout.packetBytes, _layout.packetBytes, format, out);
}

// The packets of a QDesign Music 2 stream, one after the other; the decoder carries the end of one into the start
// of the next
void SoundDecoder::decodeQdm2(const byte *data, uint32 size, Common::Array<int16> &out) {
	if (!_qdm2) {
		Qdm2Parameters parameters;
		_qdm2.reset(new Qdm2Codec());
		if (!qdm2ParametersFromExtension(_layout.extraData.data(), _layout.extraData.size(), parameters) || !_qdm2->configure(parameters))
			_qdm2.reset();
	}

	if (!_qdm2)
		return;

	// What a damaged packet reads past its end is zero
	Common::Array<byte> padded;
	padded.resize(size + Qdm2Codec::kPadding);
	memcpy(padded.data(), data, size);
	memset(padded.data() + size, 0, Qdm2Codec::kPadding);

	const uint32 packetBytes = _qdm2->packetBytes();
	const uint32 samplesPerPacket = _qdm2->framesPerPacket() * _layout.channels;
	for (uint32 at = 0; at + packetBytes <= size; at += packetBytes) {
		const uint32 first = out.size();
		out.resize(first + samplesPerPacket);
		_qdm2->decodePacket(padded.data() + at, out.data() + first);
	}
}

// The packets of a QDMC stream, one after the other; the decoder carries the end of one into the
// start of the next
void SoundDecoder::decodeQdmc(const byte *data, uint32 packets, Common::Array<int16> &out) {
	const uint32 samplesPerPacket = _layout.framesPerPacket * _layout.channels;
	const uint32 first = out.size();
	out.resize(first + packets * samplesPerPacket);
	int16 *destination = out.data() + first;

	if (!_qdmc) {
		QdmcParameters parameters;
		_qdmc.reset(new QdmcDecoder());
		if (!qdmcParametersFromExtension(_layout.extraData.data(), _layout.extraData.size(), parameters) || !_qdmc->configure(parameters))
			_qdmc.reset();
	}

	for (uint32 i = 0; i < packets; i++) {
		if (_qdmc && _qdmc->framesPerPacket() == _layout.framesPerPacket)
			_qdmc->decodePacket(data + i * _layout.packetBytes, _layout.packetBytes, destination + i * samplesPerPacket);
		else
			memset(destination + i * samplesPerPacket, 0, samplesPerPacket * sizeof(int16));
	}
}

// The packets of a PureVoice stream, one after the other; the decoder keeps its filters and the
// line spectrum from one frame to the next
void SoundDecoder::decodePureVoice(const byte *data, uint32 packets, Common::Array<int16> &out) {
	const uint32 first = out.size();
	out.resize(first + packets * PureVoiceDecoder::kFrameSamples);
	if (!_pureVoice)
		_pureVoice.reset(new PureVoiceDecoder());

	for (uint32 i = 0; i < packets; i++)
		_pureVoice->decodePacket(data + i * _layout.packetBytes, _layout.packetBytes, out.data() + first + i * PureVoiceDecoder::kFrameSamples);
}

// The packets of a MACE stream, one after the other; the state of the channels goes on from one
// call to the next
void SoundDecoder::decodeMace(const byte *data, uint32 packets, Common::Array<int16> &out) {
	const uint32 first = out.size();
	out.resize(first + packets * 6 * _layout.channels);
	if (!_mace) {
		_mace.reset(new MaceDecoder());
		_mace->configure(_layout.format == kSoundFormatMace6, _layout.channels);
	}

	_mace->decode(data, packets, out.data() + first);
}

} // End of namespace QuickTimeModern
