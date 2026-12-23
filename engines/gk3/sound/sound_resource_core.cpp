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

#include "common/debug.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/textconsole.h"

#include "audio/audiostream.h"
#include "audio/decoders/mp3.h"
#include "audio/timestamp.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_resource.h"
#include "gk3/sound/sound_resource_wav.h"
#include "gk3/sound/sound_source.h"
#include "gk3/sound/x_audio_decompresser.h"

namespace Gk3 {

static const uint32 kMadGuardBytes = 8;
static const int32 kMpeg1Layer3Bitrates[15] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 };
static const int32 kMpeg1SampleRates[3] = { 44100, 48000, 32000 };

SoundResource::SoundResource(const char *name) : _fileHandle(0), _fileMapping(0) {
	uint8 nameLength;

	resetData();
	GResource::copyResourceName(_name, &nameLength, name);
	_lockCount = 0;
}

SoundResource::~SoundResource() {
	freeData();
}

void SoundResource::resetData() {
	_data = nullptr;
	_dataSize = 0;
}

void SoundResource::freeData() {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (isOwnedData()) {
		delete[] _data;
	} else {
		if (_fileMapping) {
			fileMgr->closeView(_fileMapping);
			_fileMapping = 0;
		}

		if (_fileHandle) {
			fileMgr->close(_fileHandle);
			_fileHandle = 0;
		}
	}

	resetData();
}

bool SoundResource::isOwnedData() {
	return !_fileMapping || g_engine->getFileMgr()->getViewPointer(_fileMapping, nullptr) == nullptr;
}

bool SoundResource::load(const char *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int storage = 0;

	_fileHandle = *fileMgr->open(&storage, name, 1);
	if (!_fileHandle) {
		g_engine->reportMissingResource("soundData", name);
		_fileHandle = *fileMgr->open(&storage, "default.wav", 1);
	}

	if (_fileHandle) {
		_fileMapping = *fileMgr->createView(&storage, _fileHandle, 0, -1);

		if (_fileMapping) {
			_data = (byte *)fileMgr->getViewPointer(_fileMapping, nullptr);
			_dataSize = fileMgr->getViewSize(_fileMapping);
		}
	}

	return _data != nullptr;
}

void SoundResource::setData(byte *data, int32 size) {
	if (_lockCount <= 1) {
		SoundResource::freeData();
		_data = data;
		_dataSize = size;
	}
}

void SoundResource::initCache() {
	g_engine->setSoundResourceCache(new CacheList());
}

SoundResource *SoundResource::findCached(const char *name) {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache) {
		warning("SoundResource::findCached(): the cache does not exist");
		return nullptr;
	}

	for (CacheList::iterator it = cache->begin(); it != cache->end(); ++it) {
		SoundResource *resource = *it;
		if (!scumm_stricmp(name, resource->_name)) {
			resource->_lockCount++;
			return resource;
		}
	}

	return nullptr;
}

void SoundResource::addToCache(SoundResource *resource) {
	resource->_lockCount++;

	CacheList *cache = g_engine->getSoundResourceCache();
	if (cache)
		cache->push_back(resource);
	else
		warning("SoundResource::addToCache(): the cache does not exist");
}

void SoundResource::release(SoundResource *resource) {
	resource->_lockCount--;
	if (resource->_lockCount <= 0 && !resource->isOwnedData()) {
		CacheList *cache = g_engine->getSoundResourceCache();
		if (cache) {
			for (CacheList::iterator it = cache->begin(); it != cache->end();) {
				if (*it == resource)
					it = cache->erase(it);
				else
					++it;
			}
		}

		delete resource;
	}
}

void SoundResource::shutdownCache() {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache)
		return;

	for (CacheList::iterator it = cache->begin(); it != cache->end(); ++it)
		delete *it;

	cache->clear();
	delete cache;
	g_engine->setSoundResourceCache(nullptr);
}

void SoundResource::purgeUnused() {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache) {
		warning("SoundResource::purgeUnused(): the cache does not exist");
		return;
	}

	CacheList::iterator it = cache->begin();

	while (it != cache->end()) {
		SoundResource *resource = *it;
		if (resource->_lockCount > 0) {
			++it;
			continue;
		}

		delete resource;

		for (CacheList::iterator candidate = cache->begin(); candidate != cache->end();) {
			if (*candidate == resource)
				candidate = cache->erase(candidate);
			else
				++candidate;
		}

		it = cache->begin();
	}
}

void SoundResource::dumpCache() {
	CacheList *cache = g_engine->getSoundResourceCache();
	if (!cache)
		return;

	for (CacheList::iterator it = cache->begin(); it != cache->end(); ++it)
		debug("SoundResource Size(%7d) LockCount(%2d) Name(%s)", (*it)->_dataSize, (*it)->_lockCount, (*it)->_name);
}

SoundResourceWav::SoundResourceWav(const char *name) : SoundResource(name) {
	clearFormat();
}

SoundResourceWav::~SoundResourceWav() {
	freeData();
}

void SoundResourceWav::clearFormat() {
	_format = nullptr;
	_wavDataSize = 0;
	_dataOffset = 0;
}

void SoundResourceWav::freeData() {
	SoundResource::freeData();
	delete _format;
	clearFormat();
}

WaveFormat *SoundResourceWav::cloneWaveFormat(const WaveFormat *source) {
	return new WaveFormat(*source);
}

SoundResourceWav *SoundResourceWav::acquire(const char *name) {
	SoundResourceWav *resource = static_cast<SoundResourceWav *>(SoundResource::findCached(name));

	if (resource)
		return resource;

	resource = new SoundResourceWav(name);
	if (resource->load()) {
		SoundResource::addToCache(resource);
		return resource;
	}

	delete resource;
	return nullptr;
}

void SoundResourceWav::release(SoundResource *resource) {
	SoundResource::release(resource);
}

bool SoundResourceWav::load() {
	if (_wavDataSize > 0)
		return true;

	bool result = SoundResource::load(_name);
	if (result) {
		result = parseWav();
		if (!result)
			freeData();
	}

	return result;
}

bool SoundResourceWav::readTag(Common::MemoryReadStream *stream, uint32 *tag) {
	byte raw[4] = { 0, 0, 0, 0 };
	uint32 count = stream->read(raw, 4);

	*tag = READ_BE_UINT32(raw);
	return count != 0;
}

bool SoundResourceWav::readSize(Common::MemoryReadStream *stream, uint32 *size) {
	byte raw[4] = { 0, 0, 0, 0 };
	uint32 count = stream->read(raw, 4);

	*size = READ_LE_UINT32(raw);
	return count != 0;
}

bool SoundResourceWav::parseWav() {
	Common::MemoryReadStream stream(_data, _dataSize, DisposeAfterUse::NO);
	uint32 chunkTag = 0;
	uint32 chunkSize = 0;
	uint32 formTag = 0;

	if (!readTag(&stream, &chunkTag) || !readSize(&stream, &chunkSize) || !readTag(&stream, &formTag))
		return false;

	if (chunkTag == MKTAG('R', 'I', 'F', 'F') && formTag == MKTAG('W', 'A', 'V', 'E')) {
		while (readTag(&stream, &chunkTag) && readSize(&stream, &chunkSize)) {
			if (chunkTag == MKTAG('f', 'm', 't', ' ')) {
				if (chunkSize < 14)
					break;

				if (chunkSize > (uint32)stream.size()) {
					warning("SoundResourceWav::parseWav(): the format chunk of '%s' is larger than the file", _name);
					break;
				}

				uint32 allocated = chunkSize >= 18 ? chunkSize : 18;
				byte *raw = new byte[allocated]();

				if (stream.read(raw, chunkSize) == 0) {
					delete[] raw;
					break;
				}

				WaveFormat *format = new WaveFormat();

				format->formatTag = READ_LE_UINT16(raw);
				format->channels = READ_LE_UINT16(raw + 2);
				format->samplesPerSec = READ_LE_UINT32(raw + 4);
				format->avgBytesPerSec = READ_LE_UINT32(raw + 8);
				format->blockAlign = READ_LE_UINT16(raw + 12);
				format->bitsPerSample = READ_LE_UINT16(raw + 14);
				format->cbSize = (uint16)(allocated - 18);

				if (format->formatTag == 1)
					format->avgBytesPerSec = format->samplesPerSec * format->blockAlign;

				delete[] raw;
				delete _format;
				_format = format;
				continue;
			}

			if (chunkTag == MKTAG('d', 'a', 't', 'a')) {
				_wavDataSize = (int32)chunkSize;
				_dataOffset = (int32)stream.pos();

				if (_format)
					break;
			}

			uint32 target = (uint32)stream.pos() + chunkSize;

			if (target >= (uint32)stream.size()) {
				warning("SoundResourceWav::parseWav(): the chunk at offset %d of '%s' runs past the end of the file", (int)stream.pos(), _name);
				break;
			}

			stream.seek(target);
		}
	}

	return _wavDataSize > 0 && _format;
}

void SoundResourceWav::setPcm(const WaveFormat *format, byte *data, int32 size) {
	if (_lockCount > 1) {
		warning("SoundResourceWav::setPcm(): the sound '%s' is in use by another voice", _name);
		delete[] data;
		return;
	}

	freeData();
	setData(data, size);
	_format = cloneWaveFormat(format);
	_dataOffset = 0;
	_wavDataSize = size;
}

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
