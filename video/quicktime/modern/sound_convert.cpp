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
#include "audio/decoders/codec.h"
#include "audio/decoders/qdm2.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/util.h"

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
	case kSoundFormatQdm2:
		// the decoder is made from the extension of the description, which has to start with the format of the sound
		framesPerPacket = 0;
		packetBytes = 0;
		extraData.clear();
		for (uint i = 0; i < description.extensions.size(); i++) {
			if (description.extensions[i].type == MKTAG('w', 'a', 'v', 'e'))
				extraData = description.extensions[i].data;
		}

		if (extraData.size() < 20 || READ_BE_UINT32(extraData.data()) != 12 || READ_BE_UINT32(extraData.data() + 4) != MKTAG('f', 'r', 'm', 'a') ||
				READ_BE_UINT32(extraData.data() + 8) != kSoundFormatQdm2)
			return false;

		break;
	default:
		return false;
	}

	if (sound.version >= 1 && sound.samplesPerPacket && sound.bytesPerFrame) {
		framesPerPacket = sound.samplesPerPacket;
		packetBytes = sound.bytesPerFrame;
	}

	return packetBytes != 0 && framesPerPacket != 0;
}

uint8 SoundLayout::decodedBits() const {
	return isPlain() && sampleBits == 8 ? 8 : 16;
}

uint32 SoundLayout::framesToBytes(uint32 frames) const {
	return (frames / framesPerPacket) * packetBytes;
}

uint32 SoundLayout::bytesToFrames(uint32 bytes) const {
	return (bytes / packetBytes) * framesPerPacket;
}

SoundDecoder::SoundDecoder(const SoundLayout &layout, uint32 callFrames) : _layout(layout), _callFrames(callFrames) {
	restart();
}

void SoundDecoder::restart() {
	for (uint i = 0; i < 2; i++) {
		_ima[i].predictor = 0;
		_ima[i].stepIndex = 0;
	}

	_codec.reset();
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
	case kSoundFormatQdm2:
		out.resize(first);
		decodeCodec(data, frames / _layout.framesPerPacket, out);
		break;
	default:
		for (uint32 i = 0; i < samples; i++)
			destination[i] = 0;

		break;
	}
}

// The blocks of the ADPCM of Windows: every block starts with the numbers that its decoding needs, so what comes before it does not matter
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
		// The first frame of a block is the predictor of its header and the nibbles follow, the low one first. The channels take turns
		// in groups of four bytes, and a block of a sound with two channels has the headers of both before them.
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

void SoundDecoder::decodeCodec(const byte *data, uint32 packets, Common::Array<int16> &out) {
	const uint32 wanted = packets * _layout.framesPerPacket * _layout.channels;
	const uint32 first = out.size();
	out.resize(first + wanted);
	int16 *destination = out.data() + first;
	uint32 got = 0;

#ifdef USE_QDM2
	if (!_codec && _layout.format == kSoundFormatQdm2) {
		Common::MemoryReadStream extra(_layout.extraData.data(), _layout.extraData.size());
		_codec.reset(Audio::makeQDM2Decoder(&extra));
	}

	if (_codec && packets) {
		Common::MemoryReadStream stream(data, packets * _layout.packetBytes);
		Common::ScopedPtr<Audio::AudioStream> decoded(_codec->decodeFrame(stream));
		while (decoded && got < wanted) {
			const int made = decoded->readBuffer(destination + got, (int)(wanted - got));
			if (made <= 0)
				break;

			got += (uint32)made;
		}
	}
#endif

	for (; got < wanted; got++)
		destination[got] = 0;
}

// Whole packets are decoded in calls of a few at a time. A call looks at the header of its first packet only, to
// start again when the step index differs or the predictor is far from the one that the decoder reached; the packets
// after it go on from the state of the one before.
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

} // End of namespace QuickTimeModern
