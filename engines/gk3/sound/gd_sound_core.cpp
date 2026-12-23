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
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "audio/mixer.h"

#include "gk3/gk3.h"
#include "gk3/sound/gd_sound.h"
#include "gk3/sound/gd_sound_buffer.h"
#include "gk3/sound/gd_sound_mgr.h"
#include "gk3/sound/sound_list.h"
#include "gk3/sound/sound_resource.h"
#include "gk3/sound/sound_resource_wav.h"
#include "gk3/sound/sound_source.h"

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

GDSoundBuffer::GDSoundBuffer(uint32 size, uint32 sampleRate, uint16 channels, uint16 bitsPerSample, Audio::Mixer::SoundType soundType) : _size(size), _sampleRate(sampleRate), _channels(channels), _bitsPerSample(bitsPerSample), _soundType(soundType), _channelExists(false), _playCursor(0), _consumedSinceFill(0), _volumeCentibels(0), _panCentibels(0), _leftGain(1.0f), _rightGain(1.0f) {
	_blockAlign = (uint32)channels * bitsPerSample / 8;
	_data = new byte[size]();

	if (bitsPerSample != 8 && bitsPerSample != 16)
		warning("GDSoundBuffer::GDSoundBuffer(): %d bits per sample are not supported, the sound is silent", bitsPerSample);

	if (channels < 1 || channels > 2)
		warning("GDSoundBuffer::GDSoundBuffer(): %d channels are not supported, the sound is silent", channels);
}

GDSoundBuffer::~GDSoundBuffer() {
	release();
	delete[] _data;
}

float GDSoundBuffer::centibelsToGain(int centibels) {
	if (centibels <= -10000)
		return 0.0f;

	if (centibels > 0)
		centibels = 0;

	return (float)pow(10.0, centibels / 2000.0);
}

void GDSoundBuffer::updateGains() {
	float volumeGain = centibelsToGain(_volumeCentibels);
	float leftGain = 1.0f;
	float rightGain = 1.0f;

	if (_panCentibels > 0)
		leftGain = centibelsToGain(-_panCentibels);
	else if (_panCentibels < 0)
		rightGain = centibelsToGain(_panCentibels);

	_leftGain = volumeGain * leftGain;
	_rightGain = volumeGain * rightGain;
}

int GDSoundBuffer::readBuffer(int16 *buffer, const int numSamples) {
	Common::StackLock lock(_mutex);
	int frames = numSamples / 2;
	bool supported = (_bitsPerSample == 8 || _bitsPerSample == 16) && (_channels == 1 || _channels == 2) && _blockAlign != 0;

	for (int frame = 0; frame < frames; frame++) {
		int32 left = 0;
		int32 right = 0;

		if (supported && _consumedSinceFill + _blockAlign < _size) {
			const byte *block = _data + _playCursor;

			if (_bitsPerSample == 16) {
				left = READ_LE_INT16(block);

				if (_channels == 2)
					right = READ_LE_INT16(block + 2);
				else
					right = left;
			} else {
				left = ((int32)block[0] - 128) << 8;

				if (_channels == 2)
					right = ((int32)block[1] - 128) << 8;
				else
					right = left;
			}

			_playCursor += _blockAlign;
			_consumedSinceFill += _blockAlign;

			if (_playCursor >= _size)
				_playCursor = 0;
		}

		left = (int32)(left * _leftGain);
		right = (int32)(right * _rightGain);
		buffer[2 * frame] = (int16)CLIP<int32>(left, -32768, 32767);
		buffer[2 * frame + 1] = (int16)CLIP<int32>(right, -32768, 32767);
	}

	return frames * 2;
}

void GDSoundBuffer::play() {
	Audio::Mixer *mixer = g_system->getMixer();

	if (_channelExists) {
		mixer->pauseHandle(_handle, false);
		return;
	}

	mixer->playStream(_soundType, &_handle, this, -1, Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO);
	_channelExists = mixer->isSoundHandleActive(_handle);
	if (!_channelExists)
		warning("GDSoundBuffer::play(): the mixer did not accept the sound");
}

void GDSoundBuffer::pause(bool releaseChannel) {
	if (!_channelExists)
		return;

	Audio::Mixer *mixer = g_system->getMixer();

	if (releaseChannel) {
		mixer->stopHandle(_handle);
		_channelExists = false;
	} else {
		mixer->pauseHandle(_handle, true);
	}
}

void GDSoundBuffer::release() {
	if (!_channelExists)
		return;

	g_system->getMixer()->stopHandle(_handle);
	_channelExists = false;
}

uint32 GDSoundBuffer::getCurrentPosition() {
	Common::StackLock lock(_mutex);

	return _playCursor;
}

void GDSoundBuffer::setCurrentPosition(uint32 position) {
	Common::StackLock lock(_mutex);

	if (_blockAlign)
		position -= position % _blockAlign;

	if (position >= _size || position + _blockAlign > _size)
		position = 0;

	_playCursor = position;
	_consumedSinceFill = 0;
}

bool GDSoundBuffer::lockRegion(uint32 offset, uint32 count, byte **first, uint32 *firstSize, byte **second, uint32 *secondSize) {
	*first = nullptr;
	*firstSize = 0;
	*second = nullptr;
	*secondSize = 0;

	if (offset >= _size || count > _size) {
		warning("GDSoundBuffer::lockRegion(): region %u + %u does not fit into the buffer of %u bytes", offset, count, _size);
		return false;
	}

	*first = _data + offset;

	if (offset + count <= _size) {
		*firstSize = count;
	} else {
		*firstSize = _size - offset;
		*second = _data;
		*secondSize = count - *firstSize;
	}

	return true;
}

void GDSoundBuffer::notifyFilled() {
	Common::StackLock lock(_mutex);

	_consumedSinceFill = 0;
}

void GDSoundBuffer::setVolume(int centibels) {
	Common::StackLock lock(_mutex);

	_volumeCentibels = centibels;
	updateGains();
}

void GDSoundBuffer::setPan(int centibels) {
	Common::StackLock lock(_mutex);

	_panCentibels = centibels;
	updateGains();
}

GDSoundMgr::GDSoundMgr() : GSoundMgr(), _dumpSoundCache(false) {
}

GDSoundMgr::~GDSoundMgr() {
	shutdown();
}

bool GDSoundMgr::initialize() {
	Audio::Mixer *mixer = g_system->getMixer();

	if (!mixer || !mixer->isReady()) {
		warning("GDSoundMgr::initialize(): sound initialization failed, attempt %d of %d: the audio mixer is not ready", _initAttempts, 25);
		return false;
	}

	_thread.start();
	return true;
}

GSound *GDSoundMgr::createSound(int channelType, const char *name, bool positional) {
	GDSound *sound = new GDSound(channelType);

	if (sound->load(name)) {
		bool hardware = false;

		if (sound->prepare(hardware)) {
			if (positional && !hardware)
				sound->setPositionMode(2);

			return sound;
		}
	}

	delete sound;
	return nullptr;
}

void GDSoundMgr::updateListener() {
	_soundList->updateSoftware3D();
}

void GDSoundMgr::preload(const char *name, int positional, bool decode) {
	SoundSource source;

	if (source.open(name) && decode)
		source.decodeToMemory();
}

void GDSoundMgr::update() {
	if (_initialized)
		_thread.tick(this);

	GSoundMgr::update();
}

void GDSoundMgr::dump() {
	GSoundMgr::dump();

	if (_dumpSoundCache)
		SoundResource::dumpCache();
}

} // End of namespace Gk3
