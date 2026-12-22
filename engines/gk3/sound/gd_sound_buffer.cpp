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

#include "gk3/sound/gd_sound_buffer.h"

namespace Gk3 {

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

} // End of namespace Gk3
