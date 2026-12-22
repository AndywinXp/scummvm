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
#include "common/memstream.h"
#include "common/textconsole.h"

#include "audio/audiostream.h"
#include "audio/decoders/mp3.h"
#include "audio/timestamp.h"

#include "gk3/gk3.h"
#include "gk3/sound/x_audio_decompresser.h"

namespace Gk3 {

static const uint32 kMadGuardBytes = 8;
static const int32 kMpeg1Layer3Bitrates[15] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 };
static const int32 kMpeg1SampleRates[3] = { 44100, 48000, 32000 };

XAudioDecompresser::XAudioDecompresser() : _stream(nullptr), _inputSize(0), _inputPos(0), _frameIndex(0), _durationSeconds(0), _frameSamples(1152), _pendingBytes(0), _pendingValid(false), _readPos(0), _decodedBytes(0), _frameBytes(0), _decompressionRatio(1.0f), _trimTrailingSilence(true) {
	memset(_pending, 0, sizeof(_pending));
	memset(_pcm, 0, sizeof(_pcm));
	memset(&_format, 0, sizeof(_format));
}

XAudioDecompresser::~XAudioDecompresser() {
	destroy();
}

void XAudioDecompresser::destroy() {
	delete _stream;
	_stream = nullptr;
}

byte XAudioDecompresser::touchMemory(const byte *address) {
	return *address;
}

bool XAudioDecompresser::scanFrames(const byte *data, uint32 size) {
	uint32 position = 0;
	int32 firstBitrate = 0;

	_frameOffsets.clear();

	while (position + 4 <= size) {
		uint32 header = READ_BE_UINT32(data + position);
		if ((header & 0xFFE00000) != 0xFFE00000)
			break;

		uint32 version = (header >> 19) & 3;
		uint32 layer = (header >> 17) & 3;
		uint32 bitrateIndex = (header >> 12) & 15;
		uint32 sampleRateIndex = (header >> 10) & 3;
		uint32 padding = (header >> 9) & 1;

		if (version != 3 || layer != 1 || bitrateIndex == 0 || bitrateIndex == 15 || sampleRateIndex == 3) {
			warning("XAudioDecompresser::scanFrames(): unsupported frame header %08X at offset %u", header, position);
			break;
		}

		int32 bitrate = kMpeg1Layer3Bitrates[bitrateIndex];
		uint32 frameLength = 144000 * bitrate / kMpeg1SampleRates[sampleRateIndex] + padding;
		if (position + frameLength > size)
			break;

		if (!firstBitrate)
			firstBitrate = bitrate;

		_frameOffsets.push_back(position);
		position += frameLength;
	}

	if (_frameOffsets.empty())
		return false;

	_durationSeconds = size / (1000 * firstBitrate / 8);
	return true;
}

bool XAudioDecompresser::open(const byte *data, uint32 size) {
	if (data && size)
		touchMemory(data);

	_inputSize = size;

	if (!scanFrames(data, size))
		return false;

	byte *guarded = (byte *)malloc(size + kMadGuardBytes);

	memcpy(guarded, data, size);
	memset(guarded + size, 0, kMadGuardBytes);

	_stream = Audio::makeMP3Stream(new Common::MemoryReadStream(guarded, size + kMadGuardBytes, DisposeAfterUse::YES), DisposeAfterUse::YES);
	if (!_stream)
		return false;

	_frameSamples = _stream->isStereo() ? 2304 : 1152;

	reset();

	uint32 previousPosition = _inputPos;

	if (!decodeFrame()) {
		_format.formatTag = 1;

		if (_inputPos != previousPosition)
			_decompressionRatio = (float)((double)_frameBytes / (double)(_inputPos - previousPosition));
		else
			warning("XAudioDecompresser::open(): the second frame has no length");

		_format.channels = _stream->isStereo() ? 2 : 1;
		_format.samplesPerSec = (uint32)_stream->getRate();
		_format.cbSize = 0;
		_format.bitsPerSample = 16;
		_format.blockAlign = (uint16)(_format.bitsPerSample * _format.channels / 8);
		_format.avgBytesPerSec = _format.samplesPerSec * _format.blockAlign;
	}

	return true;
}

void XAudioDecompresser::reset() {
	seekToByte(0);
	_decodedBytes = 0;
	_readPos = 0;
	decodeFrame();
	_decodedBytes = 0;
	_readPos = 0;
}

int32 XAudioDecompresser::estimateDecodedSize() {
	return (int32)(int64)((double)(uint32)(_format.avgBytesPerSec * (_durationSeconds + 1)) * g_engine->getDecodeSizeSafetyFactor() + 0.5);
}

void XAudioDecompresser::skipLeadingSilence() {
	int32 offset = 0;

	if (_format.blockAlign == 2) {
		if (!READ_LE_UINT16(_pcm)) {
			do {
				_readPos += 2;
				offset += 2;
			} while (_readPos < _decodedBytes && !READ_LE_UINT16(_pcm + offset));
		}
	} else if (!READ_LE_UINT32(_pcm)) {
		do {
			_readPos += 4;
			offset += 4;
		} while (_readPos < _decodedBytes && !READ_LE_UINT32(_pcm + offset));
	}
}

void XAudioDecompresser::trimTrailingSilence() {
	int32 offset = _decodedBytes - 1;

	if (_format.blockAlign == 2) {
		do {
			if (READ_LE_UINT16(_pcm + offset))
				break;

			_decodedBytes -= 2;
			offset -= 2;
		} while (_decodedBytes > 0);
	} else {
		do {
			if (READ_LE_UINT32(_pcm + offset))
				break;

			_decodedBytes -= 4;
			offset -= 4;
		} while (_decodedBytes > 0);
	}
}

void XAudioDecompresser::seekToByte(uint32 position) {
	if (position > _inputSize)
		position = _inputSize;

	_inputPos = position;
	_pendingValid = false;

	uint32 frame = 0;
	while (frame < _frameOffsets.size() && _frameOffsets[frame] < position)
		frame++;

	_frameIndex = frame;

	if (frame >= _frameOffsets.size()) {
		_pendingBytes = 0;
		_pendingValid = true;
		return;
	}

	if (!_stream->seek(Audio::Timestamp(0, frame * 1152, _stream->getRate()))) {
		warning("XAudioDecompresser::seekToByte(): cannot seek to frame %u", frame);
		_frameIndex = _frameOffsets.size();
		_pendingBytes = 0;
		_pendingValid = true;
	}
}

bool XAudioDecompresser::seekTime(int32 milliseconds) {
	int64 delta = (int64)((double)_format.avgBytesPerSec * (double)milliseconds * (double)0.001f / _decompressionRatio + 0.5);
	uint32 target = (uint32)(_inputPos + delta);
	if (target > _inputSize)
		target = _inputSize;

	seekToByte(target);
	_decodedBytes = 0;
	return (float)((double)target / (double)_inputSize) >= 1.0f;
}

void XAudioDecompresser::fetchFrame() {
	int16 samples[2304];
	int count = _stream->readBuffer(samples, _frameSamples);

	_pendingBytes = 0;

	if (count > 0) {
		for (int i = 0; i < count; i++)
			WRITE_LE_INT16(_pending + 2 * i, samples[i]);

		_pendingBytes = count * 2;
	}

	_pendingValid = true;
}

bool XAudioDecompresser::decodeNextFrame() {
	if (!_stream)
		return false;

	if (!_pendingValid)
		fetchFrame();

	if (_pendingBytes <= 0)
		return false;

	memcpy(_pcm, _pending, _pendingBytes);
	_decodedBytes = _pendingBytes;
	_frameBytes = _pendingBytes;
	_frameIndex++;

	if (_frameIndex < _frameOffsets.size())
		_inputPos = _frameOffsets[_frameIndex] + 4;
	else
		_inputPos = _inputSize;

	fetchFrame();

	if (_pendingBytes <= 0)
		_inputPos = _inputSize;

	return true;
}

bool XAudioDecompresser::decodeFrame() {
	bool failed = false;

	if (_readPos >= _decodedBytes || _decodedBytes - _readPos <= 0) {
		_readPos = 0;
		_decodedBytes = 0;

		bool atStart = _inputPos == 0;

		failed = !decodeNextFrame();
		if (!failed) {
			if (atStart)
				skipLeadingSilence();
			else if (_inputPos == _inputSize && _trimTrailingSilence)
				trimTrailingSilence();
		}
	}

	return failed;
}

int32 XAudioDecompresser::copyDecoded(void *destination, int32 count) {
	int32 copied = 0;
	int32 available = 0;

	if (_readPos < _decodedBytes)
		available = _decodedBytes - _readPos;

	if (available > 0) {
		copied = available - count < 0 ? available : count;
		memcpy(destination, _pcm + _readPos, copied);
		_readPos += copied;
	}

	return copied;
}

bool XAudioDecompresser::read(byte *destination, int32 count, int32 *bytesRead) {
	bool failed = false;

	*bytesRead = 0;

	if (count > 0) {
		while (!failed) {
			if (_readPos < _decodedBytes && _decodedBytes - _readPos > 0) {
				int32 copied = copyDecoded(destination, count);

				destination += copied;
				*bytesRead += copied;
				count -= copied;
			}

			if (count <= 0)
				break;

			failed = decodeFrame();
		}
	}

	return failed;
}

bool XAudioDecompresser::decodeAll(byte **data, int32 *size) {
	bool finished;

	*data = nullptr;
	*size = 0;

	do {
		int32 estimate = estimateDecodedSize();
		byte *buffer = new byte[estimate];
		int32 bytesRead = 0;

		if (*size) {
			memcpy(buffer, *data, *size);
			delete[] *data;
			*data = buffer;
			buffer += *size;
			estimate -= *size;
		} else {
			*data = buffer;
		}

		finished = read(buffer, estimate, &bytesRead);
		if (!finished)
			g_engine->setDecodeSizeSafetyFactor(g_engine->getDecodeSizeSafetyFactor() + 0.01f);

		*size += bytesRead;
	} while (!finished);

	return finished;
}

} // End of namespace Gk3
