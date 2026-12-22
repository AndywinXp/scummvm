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
#include "common/textconsole.h"

#include "audio/mixer.h"

#include "gk3/gk3.h"
#include "gk3/sound/gd_sound.h"
#include "gk3/sound/gd_sound_buffer.h"
#include "gk3/sound/sound_resource_wav.h"

namespace Gk3 {

GDSound::GDSound(int channelType) : GSound(channelType), _buffer(nullptr), _bufferSize(0), _writeCursor(0), _lastPlayCursor(0), _totalWritten(0), _totalPlayed(0), _pauseTime(0) {
}

GDSound::~GDSound() {
	if (_buffer)
		stop(false);

	releaseBuffers();
}

void GDSound::releaseBuffers() {
	if (_buffer) {
		_buffer->release();
		delete _buffer;
		_buffer = nullptr;
	}
}

void GDSound::applyVolumeDb(int centibels) {
	if (!_buffer) {
		warning("GDSound::applyVolumeDb(): the sound '%s' has no buffer", _name);
		return;
	}

	_buffer->setVolume(centibels);
}

void GDSound::applyPosition(const Vec3 *position) {
	if (_flags & 4)
		_flags |= 0x40;
}

void GDSound::applyPan(int centibels) {
	if (!_buffer) {
		warning("GDSound::applyPan(): the sound '%s' has no buffer", _name);
		return;
	}

	_buffer->setPan(centibels);
}

bool GDSound::openSource() {
	if (_source.getResource() == nullptr)
		return _source.open(_name);

	return true;
}

bool GDSound::createBuffer(const WaveFormat *format) {
	releaseBuffers();

	uint32 blockSize = (uint32)format->channels * format->bitsPerSample / 8;

	_bufferSize = 2 * (format->samplesPerSec * blockSize);
	if (_bufferSize == 0) {
		warning("GDSound::createBuffer(): the sound '%s' has an empty format", _name);
		return false;
	}

	Audio::Mixer::SoundType soundType = Audio::Mixer::kSFXSoundType;

	if (_channelType == 8)
		soundType = Audio::Mixer::kSpeechSoundType;
	else if (_channelType == 4)
		soundType = Audio::Mixer::kMusicSoundType;

	_buffer = new GDSoundBuffer(_bufferSize, format->samplesPerSec, format->channels, format->bitsPerSample, soundType);
	return true;
}

bool GDSound::prepare(bool hardware) {
	const WaveFormat *format = _source.getFormat();
	if (!format)
		return false;

	if (!createBuffer(format))
		return false;

	setPositionMode(hardware ? 1 : 0);
	_source.rewind();
	resetCounters();
	fillUpTo(_bufferSize);
	_buffer->notifyFilled();
	return true;
}

void GDSound::pauseBuffer(int kind) {
	if (!_buffer) {
		warning("GDSound::pauseBuffer(): the sound '%s' has no buffer", _name);
		return;
	}

	_buffer->pause(kind == 32);

	if (kind == 32)
		_pauseTime = g_engine->getTime();
}

void GDSound::resumeBuffer(int kind) {
	if (!_buffer) {
		warning("GDSound::resumeBuffer(): the sound '%s' has no buffer", _name);
		return;
	}

	if (kind == 32) {
		if (_totalPlayed >= _totalWritten) {
			_buffer->setCurrentPosition(0);
			_writeCursor = 0;
			_lastPlayCursor = 0;
		}

		pollBuffer();
	}

	if ((_flags & 0x30) == 0)
		_buffer->play();
}

void GDSound::onFadeChanged() {
}

bool GDSound::advanceVirtual() {
	int32 now = g_engine->getTime();
	int32 elapsed = now - _pauseTime;
	_pauseTime = now;

	const WaveFormat *format = _source.getFormat();
	if (!format) {
		warning("GDSound::advanceVirtual(): the sound '%s' has no format", _name);
		return false;
	}

	uint32 bytes = (uint32)(int64)((double)format->avgBytesPerSec * (double)elapsed * (double)0.001f + (double)format->blockAlign - 1.0);

	_lastPlayCursor += bytes;
	if (_lastPlayCursor > _bufferSize)
		_lastPlayCursor -= _bufferSize;

	_totalPlayed += bytes;
	if (_totalPlayed >= _totalWritten) {
		_totalWritten = _totalPlayed;
		return _source.advance(elapsed);
	}

	uint32 cursor = _buffer->getCurrentPosition();

	cursor += bytes;
	if (cursor > _bufferSize)
		cursor -= _bufferSize;

	_buffer->setCurrentPosition(cursor);
	return false;
}

bool GDSound::pollBuffer() {
	if (!_buffer) {
		warning("GDSound::pollBuffer(): the sound '%s' has no buffer", _name);
		return false;
	}

	uint32 cursor = _buffer->getCurrentPosition();

	if ((_flags & 0x100) && _totalPlayed >= _totalWritten)
		return true;

	const WaveFormat *format = _source.getFormat();
	if (cursor <= format->blockAlign)
		cursor = 0;
	else
		cursor -= format->blockAlign;

	fillUpTo(cursor);

	int32 played = (int32)(cursor - _lastPlayCursor);
	if (played < 0)
		played += _bufferSize;

	_totalPlayed += played;
	_lastPlayCursor = cursor;
	_buffer->notifyFilled();
	return false;
}

bool GDSound::updateStream() {
	if (_flags & 0x20)
		return advanceVirtual();

	if (_flags & 0x10)
		return false;

	return pollBuffer();
}

void GDSound::resetCounters() {
	_writeCursor = 0;
	_lastPlayCursor = 0;
	_totalWritten = 0;
	_totalPlayed = 0;
}

void GDSound::stopPlayback() {
	if (_buffer) {
		_buffer->pause(false);
		_buffer->setCurrentPosition(0);
	}

	resetCounters();
}

void GDSound::readPlayInfo(int32 *positionMs, uint32 *sample) {
	const WaveFormat *format = _source.getFormat();
	uint32 cursor = _buffer->getCurrentPosition();

	if (cursor >= _bufferSize)
		cursor = 0;

	uint32 blockAlign = format->blockAlign;
	byte *first;
	byte *second;
	uint32 firstSize;
	uint32 secondSize;

	if (blockAlign > 4) {
		warning("GDSound::readPlayInfo(): the block size %u of '%s' is too large", blockAlign, _name);
		blockAlign = 4;
	}

	if (_buffer->lockRegion(cursor, blockAlign, &first, &firstSize, &second, &secondSize)) {
		byte block[4] = { 0, 0, 0, 0 };

		memcpy(block, first, firstSize);

		if (secondSize)
			memcpy(block + firstSize, second, secondSize);

		if (format->bitsPerSample == 8) {
			*sample = block[0];

			if (format->channels > 1)
				*sample = block[1] >> 1;
		} else {
			*sample = READ_LE_UINT16(block);

			if (format->channels > 1)
				*sample = READ_LE_UINT16(block + 2) >> 1;
		}
	}

	uint32 played = getTotalPlayed(cursor);

	if (format->avgBytesPerSec == 0) {
		warning("GDSound::readPlayInfo(): the sound '%s' has no byte rate", _name);
		*positionMs = 0;
		return;
	}

	*positionMs = (int32)(int64)((double)played / (double)format->avgBytesPerSec * 1000.0 + 0.5);
}

uint32 GDSound::getTotalPlayed(uint32 cursor) {
	uint32 distance;

	if (_lastPlayCursor <= cursor)
		distance = cursor - _lastPlayCursor;
	else
		distance = cursor + _bufferSize - _lastPlayCursor;

	return distance + _totalPlayed;
}

bool GDSound::readSource(void *buffer, int32 size, int32 *count) {
	bool reachedEnd = _source.read(buffer, size, count);
	if (reachedEnd && (_flags & 1)) {
		_source.rewind();

		if (*count < size) {
			int32 more = 0;

			readSource(static_cast<byte *>(buffer) + *count, size - *count, &more);
			*count += more;
		}
	}

	return reachedEnd;
}

void GDSound::startPlayback() {
	if (!_buffer) {
		warning("GDSound::startPlayback(): the sound '%s' has no buffer", _name);
		return;
	}

	_buffer->play();
}

bool GDSound::isCompressed() {
	const WaveFormat *format = _source.getResource()->getFormat();
	return !format || format->formatTag != 1;
}

void GDSound::fillRegion(void *buffer, uint32 size) {
	int32 count = 0;
	bool reachedEnd = readSource(buffer, (int32)size, &count);

	_writeCursor += count;
	_totalWritten += count;

	if ((uint32)count != size) {
		uint32 rest = size - count;

		memset(static_cast<byte *>(buffer) + count, 0, rest);
		_writeCursor += rest;
	}

	if (_writeCursor >= _bufferSize)
		_writeCursor = 0;

	if (reachedEnd)
		_flags |= 0x100;
}

void GDSound::fillUpTo(uint32 target) {
	int32 amount = (int32)(target - _writeCursor);
	if (amount < 0)
		amount += _bufferSize;

	const WaveFormat *format = _source.getFormat();
	if ((uint32)amount < format->blockAlign)
		return;

	byte *first;
	byte *second;
	uint32 firstSize;
	uint32 secondSize;

	if (!_buffer->lockRegion(_writeCursor, amount, &first, &firstSize, &second, &secondSize))
		return;

	fillRegion(first, firstSize);

	if (second)
		fillRegion(second, secondSize);
}

} // End of namespace Gk3
