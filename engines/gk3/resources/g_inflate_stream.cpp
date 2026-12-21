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
#include "common/memstream.h"

#include "gk3/resources/g_inflate_stream.h"

namespace Gk3 {

GInflateStream::GInflateStream(GStream *source) : _source(source), _decompressing(false), _inflater(nullptr) {
}

GInflateStream::~GInflateStream() {
	endDecompression();
}

int32 GInflateStream::read(void *buffer, int32 size, int32 count) {
	if (!_decompressing)
		return _source->read(buffer, size, count);

	int32 length = size * count;

	if (length < 0 || !_inflater)
		return 0;

	if (length == 0)
		return count;

	if (_inflater->read(buffer, length) != (uint32)length)
		return 0;

	return count;
}

int32 GInflateStream::readLine(char *buffer, int32 maxCount) {
	return _source->readLine(buffer, maxCount);
}

int GInflateStream::seek(int32 offset, int whence) {
	return _source->seek(offset, whence);
}

int32 GInflateStream::getSize() {
	return _source->getPosition();
}

int32 GInflateStream::getPosition() {
	return _source->getPosition();
}

bool GInflateStream::beginDecompression() {
	if (_decompressing)
		return true;

	_decompressing = true;

	int32 remaining = _source->getRemaining();

	if (remaining <= 0)
		return true;

	_compressed.resize(remaining);

	if (_source->read(_compressed.data(), remaining, 1) != 1) {
		_compressed.clear();
		return true;
	}

	Common::MemoryReadStream *memory = new Common::MemoryReadStream(_compressed.data(), _compressed.size(), DisposeAfterUse::NO);

	_inflater = Common::wrapCompressedReadStream(memory, DisposeAfterUse::YES);

	if (_inflater == memory) {
		delete memory;
		_inflater = nullptr;
	}

	return true;
}

bool GInflateStream::endDecompression() {
	if (_decompressing) {
		_decompressing = false;
		delete _inflater;
		_inflater = nullptr;
		_compressed.clear();
	}

	return true;
}

} // End of namespace Gk3
