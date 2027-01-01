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

#include "video/quicktime/modern/dls_wave.h"

namespace QuickTimeModern {

namespace {

const uint32 kFormatTag = MKTAG('f', 'm', 't', ' ');
const uint32 kDataTag = MKTAG('d', 'a', 't', 'a');
const uint32 kWaveSampleTag = MKTAG('w', 's', 'm', 'p');

} // End of anonymous namespace

void DLSWaveSample::read(Common::SeekableReadStream *stream) {
	stream->readUint32LE(); // The size of the structure.
	unityNote = stream->readUint16LE();
	fineTune = stream->readSint16LE();
	attenuation = stream->readSint32LE();
	options = stream->readUint32LE();

	uint32 loopCount = stream->readUint32LE();
	if (loopCount == 0) {
		loopType = 0;
		loopStart = 0;
		loopLength = 0;
		return;
	}

	// Only the first loop is kept.
	stream->readUint32LE(); // The size of the loop structure.
	loopType = stream->readUint32LE();
	loopStart = stream->readUint32LE();
	loopLength = stream->readUint32LE();
}

DLSWave::DLSWave()
		: _isValid(false), _formatTag(0), _channels(0), _samplesPerSecond(0), _averageBytesPerSecond(0),
		  _blockAlign(0), _bitsPerSample(0), _byteCount(0), _hasWaveSample(false) {
}

uint32 DLSWave::frameCount() const {
	return _channels ? _samples.size() / _channels : 0;
}

void DLSWave::read(Common::SeekableReadStream *stream) {
	DLSChunk wave;
	if (!readDLSChunk(stream, wave))
		return;

	bool hasFormat = false;
	bool hasData = false;
	DLSChunkIterator children(stream, wave);
	DLSChunk child;

	// The format has to come before the samples: their size depends on it.
	while (children.next(child)) {
		if (child.id == kWaveSampleTag) {
			_waveSample.read(stream);
			_hasWaveSample = true;
		} else if (child.id == kFormatTag) {
			readFormat(stream);
			hasFormat = true;
		} else if (child.id == kDataTag) {
			readSamples(stream, child);
			hasData = true;
		}
	}

	_isValid = hasFormat && hasData && _hasWaveSample;
	if (!_isValid)
		_samples.clear();
}

void DLSWave::readFormat(Common::SeekableReadStream *stream) {
	_formatTag = stream->readUint16LE();
	_channels = stream->readUint16LE();
	_samplesPerSecond = stream->readUint32LE();
	_averageBytesPerSecond = stream->readUint32LE();
	_blockAlign = stream->readUint16LE();
	_bitsPerSample = stream->readUint16LE();
}

void DLSWave::readSamples(Common::SeekableReadStream *stream, const DLSChunk &chunk) {
	_byteCount = chunk.size;
	_samples.clear();

	uint32 bytesPerSample = _bitsPerSample >> 3;
	if (bytesPerSample != 1 && bytesPerSample != 2)
		return;

	// The size of a damaged chunk can be larger than the file.
	if (chunk.size > stream->size() - stream->pos())
		return;

	Common::Array<byte> bytes;
	bytes.resize(chunk.size);
	if (stream->read(bytes.data(), chunk.size) != chunk.size)
		return;

	uint32 count = chunk.size / bytesPerSample;
	_samples.resize(count);

	if (bytesPerSample == 1) {
		for (uint32 i = 0; i < count; i++)
			_samples[i] = (float)((double)bytes[i] - 128.0);
	} else {
		for (uint32 i = 0; i < count; i++) {
			int16 value = (int16)READ_LE_UINT16(&bytes[i * 2]);
			_samples[i] = (float)((double)value * 0.00390625);
		}
	}
}

} // End of namespace QuickTimeModern
