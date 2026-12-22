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

#include "common/compression/deflate.h"

#include "gk3/resources/g_deflate_stream.h"

namespace Gk3 {

GDeflateStream::GDeflateStream(GOutputStream *target) : _target(target), _compressing(false), _adler(1), _deflated(nullptr), _compressor(nullptr) {
}

GDeflateStream::~GDeflateStream() {
	delete _compressor;
}

void GDeflateStream::updateAdler(const byte *data, int32 length) {
	uint32 sumA = _adler & 0xFFFF;
	uint32 sumB = _adler >> 16;

	for (int32 i = 0; i < length; i++) {
		sumA = (sumA + data[i]) % 65521;
		sumB = (sumB + sumA) % 65521;
	}

	_adler = (sumB << 16) | sumA;
}

int32 GDeflateStream::write(const void *buffer, int32 size, int32 count) {
	if (!_compressing)
		return _target->write(buffer, size, count);

	int32 length = size * count;

	if (length < 0)
		return 0;

	if (length == 0)
		return count;

	updateAdler((const byte *)buffer, length);

	if (_compressor->write(buffer, length) != (uint32)length || _compressor->err())
		return 0;

	return count;
}

int GDeflateStream::seek(int32 offset, int whence) {
	return _target->seek(offset, whence);
}

int32 GDeflateStream::getPosition() {
	return _target->getPosition();
}

bool GDeflateStream::beginCompression() {
	if (_compressing)
		return true;

	_deflated = new Common::MemoryWriteStreamDynamic(DisposeAfterUse::YES);
	_compressor = Common::wrapCompressedWriteStream(_deflated);

	if (!_compressor || _compressor == _deflated) {
		delete _deflated;
		_deflated = nullptr;
		_compressor = nullptr;
		return false;
	}

	_compressing = true;
	_adler = 1;

	return true;
}

bool GDeflateStream::endCompression() {
	if (!_compressing)
		return true;

	_compressing = false;
	_compressor->finalize();

	bool result = !_compressor->err();
	const byte *gzip = _deflated->getData();
	uint32 gzipSize = _deflated->size();

	// ScummVM can only write gzip, while the original game reads zlib streams:
	// swap the 10 byte gzip header and the 8 byte CRC32 and length trailer
	// for the zlib header and the Adler-32 of the data...
	// 
	// Loading is transparent enough though: wrapCompressedReadStream() recognises
	// both zlib and gzip streams, so savestates will load without doing changes on the run.
	if (result && gzipSize >= 18 && gzip[0] == 0x1F && gzip[1] == 0x8B && gzip[2] == 8 && gzip[3] == 0) {
		const byte header[2] = { 0x78, 0x9C };
		byte trailer[4];

		WRITE_BE_UINT32(trailer, _adler);
		result = _target->write(header, 2, 1) == 1 && _target->write(gzip + 10, gzipSize - 18, 1) == 1 && _target->write(trailer, 4, 1) == 1;
	} else {
		result = false;
	}

	delete _compressor;
	_compressor = nullptr;
	_deflated = nullptr;

	return result;
}

} // End of namespace Gk3
