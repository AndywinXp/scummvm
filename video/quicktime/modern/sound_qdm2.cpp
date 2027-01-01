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

#include "video/quicktime/modern/sound_qdm2.h"
#include "video/quicktime/modern/sound_qdm2_internal.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTimeModern {

namespace {

// One block of the packet as 16 bit samples
void decodeToPcm16(Qdm2Decoder *decoder, const Qdm2BlockDesc *input, Qdm2BlockDesc *output) {
	decoder->inputData = static_cast<const uint8 *>(input->data);
	decoder->inputSize = input->size;
	decoder->inputEnd = decoder->inputData + input->size + Qdm2Codec::kPadding;
	const float *samples = qdm2DecodeBlock(decoder);
	const int32 maxSize = 2 * decoder->groupSize * decoder->outputChannels;
	if (output->size > maxSize)
		output->size = maxSize;

	qdm2ConvertFloatsToPcm16(samples, static_cast<int16 *>(output->data), output->size / 2);
}

} // End of anonymous namespace

bool qdm2ParametersFromExtension(const byte *data, uint32 size, Qdm2Parameters &parameters) {
	bool found = false;

	for (uint32 position = 0; position + 8 <= size;) {
		const uint32 atomSize = READ_BE_UINT32(data + position);
		if (atomSize < 8)
			return false;

		const uint32 atomType = READ_BE_UINT32(data + position + 4);
		if (atomType == 0)
			break;

		if (atomType == MKTAG('f', 'r', 'm', 'a')) {
			if (position + 12 > size || READ_BE_UINT32(data + position + 8) != MKTAG('Q', 'D', 'M', '2'))
				return false;
		} else if (atomType == MKTAG('Q', 'D', 'C', 'A')) {
			if (atomSize < 8 + 7 * 4 || position + atomSize > size)
				return false;

			parameters.version = (int)READ_BE_UINT32(data + position + 8);
			parameters.channels = (int)READ_BE_UINT32(data + position + 12);
			parameters.sampleRate = (int)READ_BE_UINT32(data + position + 16);
			parameters.bitRate = (int)READ_BE_UINT32(data + position + 20);
			parameters.samplesPerFrame = (int)READ_BE_UINT32(data + position + 24);
			parameters.samplesPerBlock = (int)READ_BE_UINT32(data + position + 28);
			parameters.packetSize = (int)READ_BE_UINT32(data + position + 32);
			found = true;
		}

		position += atomSize;
	}

	return found;
}

bool qdm2PacketSize(const Qdm2Parameters &parameters, uint32 &frames, uint32 &bytes) {
	if (parameters.channels < 1 || parameters.channels > 2 || parameters.sampleRate <= 0 || parameters.bitRate <= 0)
		return false;

	// The sub sampling of the transform: 0 below 16000 Hz, 1 below 32000, 2 above
	const int subSampling = parameters.sampleRate >= 16000 ? (parameters.sampleRate >= 32000) + 1 : 0;
	frames = 1u << (subSampling + 10);
	int packetBytes = (int)(int64)((double)parameters.bitRate * (double)frames / (double)parameters.sampleRate) >> 3;
	packetBytes -= packetBytes % 2;
	bytes = (uint32)packetBytes;
	return packetBytes > 0;
}

Qdm2Codec::Qdm2Codec() : _state(nullptr), _configured(false) {
}

Qdm2Codec::~Qdm2Codec() {
	if (_state)
		qdm2Destroy(&_state);
}

bool Qdm2Codec::configure(const Qdm2Parameters &parameters) {
	uint32 frames, bytes;
	if (!qdm2PacketSize(parameters, frames, bytes))
		return false;

	if (!_state && qdm2Create(&_state))
		return false;

	Qdm2StreamParams stream;
	stream.version = parameters.version;
	stream.channels = parameters.channels;
	stream.sampleRate = parameters.sampleRate;
	stream.bitRate = parameters.bitRate;
	stream.samplesPerFrame = parameters.samplesPerFrame;
	stream.samplesPerBlock = parameters.samplesPerBlock;
	stream.packetSize = parameters.packetSize;

	Qdm2DecoderOptions options;
	options.singleChannel = 0;

	qdm2SelectBitRateIndex(_state, (uint32)stream.sampleRate, stream.bitRate, stream.channels);
	if (qdm2Configure(_state, &stream, &options))
		return false;

	_parameters = parameters;
	_parameters.samplesPerFrame = stream.samplesPerFrame;
	_parameters.samplesPerBlock = stream.samplesPerBlock;
	_parameters.packetSize = stream.packetSize;
	_configured = true;
	return true;
}

void Qdm2Codec::restart() {
	if (_configured)
		configure(_parameters);
}

void Qdm2Codec::decodePacket(const byte *packet, int16 *out) {
	const int blocks = _parameters.samplesPerFrame / _parameters.samplesPerBlock;
	const int blockBytes = _parameters.samplesPerBlock * _parameters.channels * 2;

	for (int block = 0; block < blocks; block++) {
		Qdm2BlockDesc input;
		input.size = _parameters.packetSize;
		input.data = const_cast<byte *>(packet);

		Qdm2BlockDesc output;
		output.size = blockBytes;
		output.data = out + block * blockBytes / 2;
		decodeToPcm16(_state, &input, &output);
	}
}

} // End of namespace QuickTimeModern
