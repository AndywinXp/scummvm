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

#include "gk3/sound/sound_resource_wav.h"

namespace Gk3 {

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

} // End of namespace Gk3
