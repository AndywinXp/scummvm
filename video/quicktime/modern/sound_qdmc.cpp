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

#include "common/endian.h"
#include "common/scummsys.h"
#include "common/util.h"

#include "video/quicktime/modern/sound_qdmc.h"


namespace QuickTimeModern {

namespace {

const float kSineStep = 0.012271846644580364f;

// The nearest whole number, the even one when two are as near, in the range of a sample
int16 toSample(float value) {
	const double wide = (double)value;
	if (wide >= 2147483648.0 || wide < -2147483648.0 || wide != wide)
		return -32768;

	const double below = floor(wide);
	int32 whole = (int32)below;
	const double rest = wide - below;
	if (rest > 0.5 || (rest == 0.5 && (whole & 1)))
		whole++;

	return (int16)CLIP<int32>(whole, -32768, 32767);
}

} // End of anonymous namespace

QdmcDecoder::QdmcDecoder() : _channels(0), _frameSamples(0), _frameOrder(0), _blockSamples(0), _blockOrder(0), _maxBin(0), _layout(0), _bandCount(0),
		_packetBytes(0), _spectrumOffset(0), _ringPosition(0), _cursor(0), _blockIndex(0), _savedValid(false), _savedUsed(false), _packetError(false),
		_noiseSeed(0) {
	for (int tree = 0; tree < kQdmcHuffmanTrees; tree++)
		_huffman[tree].build(kQdmcHuffmanWeights[tree].weights, kQdmcHuffmanWeights[tree].count);

	for (int i = 0; i < 512; i++)
		_sines[i] = (float)sin((double)i * (double)kSineStep);

	// The weight of a tone over the blocks that it lasts: half a wave of the sine
	for (int group = 0; group < kGroups; group++) {
		const int length = (1 << (5 - group)) - 1;
		for (int step = 1; step <= length; step++)
			_toneWindows[group][step - 1] = _sines[(step << (group + 3)) & 0x1ff];
	}

	memset(_saved, 0, sizeof(_saved));
	memset(_bandGains, 0, sizeof(_bandGains));
	_groupNext[0] = _groupNext[1] = _groupNext[2] = _groupNext[3] = _groupNext[4] = -1;
	_groupEnd[0] = _groupEnd[1] = _groupEnd[2] = _groupEnd[3] = _groupEnd[4] = 0;
}

bool qdmcParametersFromExtension(const byte *data, uint32 size, QdmcParameters &parameters) {
	if (size < 20 || READ_BE_UINT32(data) != 12 || READ_BE_UINT32(data + 4) != MKTAG('f', 'r', 'm', 'a') ||
			READ_BE_UINT32(data + 8) != MKTAG('Q', 'D', 'M', 'C'))
		return false;

	for (uint32 position = 12; position + 8 <= size;) {
		const uint32 atomSize = READ_BE_UINT32(data + position);
		if (atomSize < 8)
			return false;

		if (READ_BE_UINT32(data + position + 4) == MKTAG('Q', 'D', 'C', 'A')) {
			if (atomSize < 8 + 7 * 4 || position + atomSize > size)
				return false;

			parameters.version = READ_BE_UINT32(data + position + 8);
			parameters.channels = READ_BE_UINT32(data + position + 12);
			parameters.sampleRate = READ_BE_UINT32(data + position + 16);
			parameters.bitRate = READ_BE_UINT32(data + position + 20);
			return true;
		}

		position += atomSize;
	}

	return false;
}

bool qdmcPacketSize(const QdmcParameters &parameters, uint32 &frames, uint32 &bytes) {
	if (parameters.channels < 1 || parameters.channels > 2 || parameters.sampleRate <= 0 || parameters.bitRate <= 0)
		return false;

	frames = parameters.sampleRate >= 32000 ? 8192 : (parameters.sampleRate >= 16000 ? 4096 : 2048);
	const int bits = (int)((double)frames * (double)parameters.bitRate / (double)parameters.sampleRate);
	bytes = (bits >> 3) - (bits >> 3) % 2;
	return bytes >= 8;
}

bool QdmcDecoder::configure(const QdmcParameters &parameters) {
	uint32 frames, bytes;
	if (!qdmcPacketSize(parameters, frames, bytes))
		return false;

	// The sample rate says how long a frame is, and with the bit rate how the bands are laid out
	int rateClass;
	int limit;
	if (parameters.sampleRate >= 32000) {
		rateClass = 2;
		limit = 28000;
	} else if (parameters.sampleRate >= 16000) {
		rateClass = 1;
		limit = 20000;
	} else {
		rateClass = 0;
		limit = 16000;
	}

	if (parameters.channels == 2)
		limit = 3 * limit / 2;

	const int bitRateClass = MIN<int>((int)(0.5 + (double)parameters.bitRate * 3.0 / (double)limit), 6);

	_channels = parameters.channels;
	_layout = kQdmcLayoutOfBitRateClass[bitRateClass];
	_bandCount = kQdmcBandCounts[_layout];
	_frameOrder = rateClass + 11;
	_frameSamples = 1 << _frameOrder;
	_blockOrder = rateClass + 7;
	_blockSamples = 1 << (_blockOrder - 1);
	_maxBin = _blockSamples - 1;

	_packetBytes = bytes;

	// A band is a window over the bins that rises up to its middle edge and falls to the last one
	_bandWindows.resize(kQdmcMaxBands * kQdmcMaxBlockBins);
	memset(_bandWindows.data(), 0, _bandWindows.size() * sizeof(float));
	for (int band = 0; band < _bandCount; band++) {
		const int first = kQdmcBandEdges[_layout][band];
		const int middle = kQdmcBandEdges[_layout][band + 1];
		const int last = kQdmcBandEdges[_layout][band + 2];
		float *window = &_bandWindows[band * kQdmcMaxBlockBins];
		for (int bin = first; bin < middle; bin++)
			*window++ = (float)((double)(bin - first) / (double)(middle - first));

		for (int left = last - middle; left > 0; left--)
			*window++ = (float)((double)left / (double)(last - middle));
	}

	_envelope.resize(_blockSamples);
	_transform.setOrder(_blockOrder);
	_transformed.resize(2 * _blockSamples + 8);
	_packet.resize(_packetBytes + 8);
	restart();
	return true;
}

void QdmcDecoder::restart() {
	for (int channel = 0; channel < 2; channel++) {
		const uint size = channel < _channels ? 2 * kBlocksPerFrame * _blockSamples : 0;
		_real[channel].resize(size);
		_imag[channel].resize(size);
		if (size) {
			memset(_real[channel].data(), 0, size * sizeof(float));
			memset(_imag[channel].data(), 0, size * sizeof(float));
		}
	}

	_ring.resize(4 * _frameSamples * _channels);
	memset(_ring.data(), 0, _ring.size() * sizeof(float));
	_spectrumOffset = 0;
	_ringPosition = 0;
	_cursor = 0;
	_blockIndex = 0;
	_savedValid = false;
	_savedUsed = false;
	_packetError = false;
}

void QdmcDecoder::decodePacket(const byte *packet, uint32 size, int16 *out) {
	if (!_frameSamples)
		return;

	const int samples = _blockSamples * _channels;
	for (int block = 0; block < kBlocksPerFrame; block++) {
		if (_blockIndex == 0)
			startFrame(packet, size);

		const float *decoded = decodeBlock();
		for (int i = 0; i < samples; i++)
			out[i] = toSample(decoded[i]);

		out += samples;
	}
}

// Read the head of a packet and what it says about the frame. A packet whose sum is not the one it
// states is replaced by the last good packet, once; the tones of that one are only the long ones.
void QdmcDecoder::startFrame(const byte *packet, uint32 size) {
	_spectrumOffset = kBlocksPerFrame * _blockSamples - _spectrumOffset;
	_cursor = _channels * _ringPosition;

	memset(_packet.data(), 0, _packet.size());
	memcpy(_packet.data(), packet, MIN(size, _packetBytes));
	_bits.start(_packet.data(), _packetBytes);
	_bits.read(16);
	_bits.read(8);
	_bits.read(8);
	const uint32 checksum = _bits.read(16);

	uint16 sum = 0;
	for (uint32 i = 0; i < _packetBytes; i++)
		sum = (uint16)(sum + _packet[i]);

	_packetError = (uint16)(sum - _packet[4] - _packet[5]) != checksum;
	if (_packetError) {
		if (_savedValid && !_savedUsed) {
			memcpy(_packet.data(), _saved, _packetBytes);
			_packetError = false;
			_savedUsed = true;
		}
	} else if (_packetBytes < kSavedPacketLimit) {
		memcpy(_saved, _packet.data(), _packetBytes);
		_savedValid = true;
		_savedUsed = false;
	}

	if (!_packetError) {
		readBandGains();
		readEvents();
	}
}

// Make the samples of the next block; they are at the start of the part of the ring that belongs to
// the block
const float *QdmcDecoder::decodeBlock() {
	const int block = _blockIndex;
	const float *result = &_ring[_cursor + _channels * block * _blockSamples];

	if (!_packetError) {
		for (int channel = 0; channel < _channels; channel++)
			synthesizeNoise(channel, block);

		applyEvents(block);
	}

	for (int channel = 0; channel < _channels; channel++)
		transformBlock(channel, block);

	// The block is used up; its row of the spectrum starts over, and so does the part of the ring
	// that the next frame adds to
	const int row = _spectrumOffset + block * _blockSamples;
	for (int channel = 0; channel < _channels; channel++) {
		memset(&_real[channel][row], 0, _blockSamples * sizeof(float));
		memset(&_imag[channel][row], 0, _blockSamples * sizeof(float));
	}

	memset(&_ring[_channels * (_ringPosition + _frameSamples + block * _blockSamples)], 0, _blockSamples * _channels * sizeof(float));

	if (++_blockIndex == kBlocksPerFrame) {
		_blockIndex = 0;
		_ringPosition += _frameSamples;
		if (_ringPosition >= 3 * _frameSamples) {
			memmove(&_ring[0], &_ring[_channels * _ringPosition], _frameSamples * _channels * sizeof(float));
			_ringPosition = 0;
		}
	}

	return result;
}

} // End of namespace QuickTimeModern
