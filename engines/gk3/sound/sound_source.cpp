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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_resource_wav.h"
#include "gk3/sound/sound_source.h"
#include "gk3/sound/x_audio_decompresser.h"

namespace Gk3 {

SoundSource::SoundSource() : _resource(nullptr), _rawPosition(0), _bytesRead(0), _decoder(nullptr) {
}

SoundSource::~SoundSource() {
	delete _decoder;

	if (_resource)
		SoundResourceWav::release(_resource);
}

bool SoundSource::openDecoder() {
	const WaveFormat *format = _resource->getFormat();
	if (format && format->formatTag == 1)
		return true;

	_decoder = new XAudioDecompresser();
	if (_decoder->open(_resource->getData() + _resource->getDataOffset(), _resource->getWavDataSize()))
		return true;

	delete _decoder;
	_decoder = nullptr;
	warning("SoundSource::openDecoder(): cannot decompress sound '%s'", _resource->getName());
	return false;
}

const WaveFormat *SoundSource::getFormat() const {
	if (!_resource)
		return nullptr;

	const WaveFormat *format = _resource->getFormat();
	if (format && format->formatTag == 1)
		return format;

	if (!_decoder) {
		warning("SoundSource::getFormat(): the sound '%s' has no decoder", _resource->getName());
		return nullptr;
	}

	return _decoder->getFormat();
}

bool SoundSource::open(const char *name) {
	_resource = SoundResourceWav::acquire(name);
	if (!_resource || openDecoder()) {
		if (g_engine->getSoundMgr()->isPredecodeCompressedSounds()) {
			if (_resource)
				decodeToMemory();
			else
				warning("SoundSource::open(): the sound '%s' cannot be decoded because it is missing", name);
		}

		return _resource != nullptr;
	}

	return false;
}

void SoundSource::decodeToMemory() {
	const WaveFormat *format = _resource->getFormat();
	if (!format || format->formatTag != 1) {
		byte *data = nullptr;
		int32 size = 0;

		if (!_decoder) {
			warning("SoundSource::decodeToMemory(): the sound '%s' has no decoder", _resource->getName());
			return;
		}

		_decoder->decodeAll(&data, &size);
		_resource->setPcm(_decoder->getFormat(), data, size);
	}
}

bool SoundSource::read(void *buffer, int32 size, int32 *count) {
	*count = 0;

	if (!_resource || !_resource->getData())
		return true;

	bool result;
	const WaveFormat *format = _resource->getFormat();
	if (format && format->formatTag == 1) {
		int32 advanced = 0;

		result = readRaw(_rawPosition, buffer, size, &advanced, count);
		_rawPosition += advanced;
	} else {
		*count = size;
		result = readDecoded(buffer, count);
	}

	_bytesRead += *count;
	return result;
}

bool SoundSource::readRaw(int32 position, void *buffer, int32 size, int32 *advance, int32 *count) {
	bool reachedEnd = false;
	int32 remaining = _resource->getWavDataSize() - position;

	*advance = 0;
	*count = 0;

	if (size >= remaining) {
		reachedEnd = true;
		size = remaining;
	}

	if (size > 0) {
		memcpy(buffer, _resource->getData() + _resource->getDataOffset() + position, size);
		*advance = size;
		*count = size;
	}

	return reachedEnd;
}

void SoundSource::rewind() {
	_rawPosition = 0;
	_bytesRead = 0;

	if (_decoder)
		_decoder->reset();
}

bool SoundSource::advance(int32 milliseconds) {
	const WaveFormat *format = _resource->getFormat();
	if (!format || format->formatTag != 1) {
		if (!_decoder) {
			warning("SoundSource::advance(): the sound '%s' has no decoder", _resource->getName());
			return false;
		}

		return _decoder->seekTime(milliseconds);
	}

	_rawPosition += (int32)(int64)((double)format->avgBytesPerSec * (double)milliseconds * (double)0.001f + (double)format->blockAlign - 1.0);
	return (uint32)_rawPosition >= (uint32)_resource->getDataSize();
}

bool SoundSource::readDecoded(void *buffer, int32 *count) {
	int32 bytesRead = 0;
	bool result;

	if (!_decoder) {
		warning("SoundSource::readDecoded(): the sound has no decoder");
		*count = 0;
		return true;
	}

	result = _decoder->read(static_cast<byte *>(buffer), *count, &bytesRead);
	*count = bytesRead;
	return result;
}

} // End of namespace Gk3
