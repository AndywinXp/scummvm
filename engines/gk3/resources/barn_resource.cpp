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
#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/resources/barn_resource.h"
#include "gk3/resources/memory_span.h"

namespace Gk3 {

RawDecoder::RawDecoder(FileView *destination, FileView *source) : _destination(destination), _source(source), _decodedBytes(0) {
	byte *pointer = _destination->getPointer();
	if (pointer)
		*pointer = 0;
	else
		warning("RawDecoder::RawDecoder(): destination is empty");
}

int32 RawDecoder::decodeUpTo(int32 target) {
	int32 decodedBytes = _decodedBytes;
	int32 remaining = _source->getSize() - decodedBytes;

	if (decodedBytes < target) {
		do {
			int32 chunk = 51200;

			if (remaining <= 51200)
				chunk = remaining;

			if (chunk <= 0) {
				warning("RawDecoder::decodeUpTo(): source is shorter than the requested size");
				break;
			}

			const byte *sourcePointer = _source->getPointer() + _decodedBytes;
			byte *destinationPointer = _destination->getPointer() + _decodedBytes;
			memcpy(destinationPointer, sourcePointer, chunk);
			_decodedBytes += chunk;
			remaining -= chunk;
		} while (_decodedBytes < target);
	}

	return _decodedBytes;
}

ZlibDecoder::ZlibDecoder(FileView *outputView, FileView *inputView) : _outputView(outputView), _inputView(inputView),
	_bytesProduced(0), _bytesConsumed(0) {
	byte *pointer = _outputView->getPointer();
	if (pointer)
		*pointer = 0;
	else
		warning("ZlibDecoder::ZlibDecoder(): output is empty");
}

int32 ZlibDecoder::decodeUpTo(int32 target) {
	if (_bytesProduced < target) {
		const byte *input = _inputView->getPointer();
		int32 inputSize = _inputView->getSize() - _bytesConsumed;
		byte *output = _outputView->getPointer();
		if (_bytesConsumed != 0 || !input || !output || inputSize < 8) {
			warning("Read error: ZLib data corrupted");
			return -1;
		}

		unsigned long outputSize = _outputView->getSize();
		if (!Common::inflateZlib(output, &outputSize, input + 8, inputSize - 8)) {
			warning("Read error: ZLib data corrupted");
			return -1;
		}

		_bytesProduced = (int32)outputSize;
		_bytesConsumed = inputSize;

		if (_bytesProduced < target) {
			warning("Read error: ZLib data corrupted");
			return -1;
		}
	}

	return _bytesProduced;
}

BarnResourceView::BarnResourceView(BarnResource *resource, int32 offset, int32 size) {
	uint16 &nextViewId = g_engine->getBarnViewIdCounter();

	_viewId = nextViewId++;
	if (!nextViewId)
		nextViewId = 1;

	_resource = resource;
	RefPtr<DataSource> source = resource->getSourceRef();
	_fileView.connect(source.get(), offset, size);
}

BarnResourceView::~BarnResourceView() {
	_viewId = 0;
}

void BarnResourceView::detach() {
	_resource = nullptr;
	_fileView.disconnect();
}

void BarnResourceView::close() {
	if (_resource)
		_resource->removeView(this);

	detach();
}

void BarnResourceView::dump(const ReportScope *parent) {
	if (!Gk3Engine::isDeveloperMode())
		return;

	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_fileView.dump(&scope);
}

BarnResource::BarnResource(const RefPtr<DataSource> &source, const Common::String &name, const Common::String &path, int32 offset, int32 size)
	: _encoding(0), _sourceRef(source), _name(name), _path(path), _sourceOffset(0), _readPos(0), _decodedBytes(0), _decoder(nullptr) {
	uint16 &nextResourceId = g_engine->getBarnResourceIdCounter();

	_resourceId = nextResourceId++;
	if (!nextResourceId)
		nextResourceId = 1;

	if (!_sourceRef.get()) {
		warning("BarnResource::BarnResource(): no data source for resource '%s'", name.c_str());
		return;
	}

	_sourceRef->registerView(static_cast<Releasable *>(this));
	_encoding = 0;
	_fileView.connectRangeOrWhole(_sourceRef.get(), offset, size);
	_sourceOffset = offset;
	_readPos = 0;
	_decodedBytes = 0;
}

BarnResource::~BarnResource() {
	Releasable *releasable = static_cast<Releasable *>(this);

	if (_sourceRef.get())
		_sourceRef->unregisterView(releasable);

	if (_encodedSourceRef.get())
		_encodedSourceRef->unregisterView(releasable);

	delete _decoder;
	_decoder = nullptr;
	_encodedView.disconnect();
	_encodedSourceRef.reset();
	_fileView.disconnect();
	_views.clear();
	_sourceRef.reset();
	_resourceId = 0;
}

bool BarnResource::releaseAll() {
	return true;
}

RefPtr<DataSource> BarnResource::getSourceRef() const {
	return _sourceRef;
}

bool BarnResource::startDecoding(int encoding, bool decodeNow, bool usePagefile) {
	Releasable *releasable = static_cast<Releasable *>(this);
	_encoding = encoding;

	if (_fileView.getSize() > 0) {
		_encodedSourceRef = _sourceRef;
		_encodedView.connectCopy(&_fileView);
		_sourceOffset = 0;
		byte *encodedPointer = _encodedView.getPointer();
		if (!encodedPointer)
			error("%s", Gk3Engine::toUtf8(Common::String::format(Gk3Engine::getExeString(0x138D).c_str(), _name.c_str())).c_str());

		int32 size = _encodedView.getSize();
		int32 dstCapacity = size;

		if (encoding == 1) {
			if (size < 8) {
				warning("BarnResource::startDecoding(): resource '%s' is too small for a zlib header", _name.c_str());
				return false;
			}

			int32 compressedSize = READ_LE_INT32(encodedPointer + 4);
			int32 uncompressedSize = READ_LE_INT32(encodedPointer);

			if (compressedSize + 8 != dstCapacity) {
				warning("ZLib decode error for file '%s' - header reports sizes as %d compressed, %d uncompressed, actual size is %d compressed",
					_name.c_str(), compressedSize, uncompressedSize, dstCapacity);
				warning("Read error: ZLib data corrupted");
				return false;
			}

			if (uncompressedSize < 0) {
				warning("BarnResource::startDecoding(): resource '%s' has an invalid uncompressed size", _name.c_str());
				return false;
			}

			if (usePagefile)
				_sourceRef.reset(new PagefileDataSource(uncompressedSize));
			else
				_sourceRef.reset(new HeapDataSource(uncompressedSize));

			_sourceRef->registerView(releasable);
			_fileView.connectRangeOrWhole(_sourceRef.get(), 0, uncompressedSize);
			_fileView.setWritable();
			delete _decoder;
			_decoder = new ZlibDecoder(&_fileView, &_encodedView);
		} else if (encoding == 2) {
			if (size < 8) {
				warning("BarnResource::startDecoding(): resource '%s' is too small for an LZO header", _name.c_str());
				return false;
			}

			int32 compressedSize = READ_LE_INT32(encodedPointer + 4);
			int32 uncompressedSize = READ_LE_INT32(encodedPointer);

			if (compressedSize + 8 != dstCapacity) {
				warning("LZO decode error for file '%s' - header reports sizes as %d compressed, %d uncompressed, actual size is %d compressed",
					_name.c_str(), compressedSize, uncompressedSize, dstCapacity);
				warning("Read error: LZO data corrupted");
				return false;
			}

			if (uncompressedSize < 0) {
				warning("BarnResource::startDecoding(): resource '%s' has an invalid uncompressed size", _name.c_str());
				return false;
			}

			dstCapacity = uncompressedSize;
			int32 bufferSize = (dstCapacity + 3) & ~3;

			if (usePagefile)
				_sourceRef.reset(new PagefileDataSource(bufferSize));
			else
				_sourceRef.reset(new HeapDataSource(bufferSize));

			_sourceRef->registerView(releasable);
			_fileView.connectRangeOrWhole(_sourceRef.get(), 0, dstCapacity);
			_fileView.setWritable();
			byte *decodedPointer = _fileView.getPointer();
			if (lzoDecompress(decodedPointer, dstCapacity, encodedPointer + 8, compressedSize) == -1) {
				warning("Read error: LZO data corrupted");
				return false;
			}

			_encodedView.disconnect();
			_decodedBytes = 0;
			_encodedSourceRef->unregisterView(releasable);
			_encodedSourceRef.reset();
		} else if (encoding == 3) {
			if (usePagefile)
				_sourceRef.reset(new PagefileDataSource(size));
			else
				_sourceRef.reset(new HeapDataSource(size));

			_sourceRef->registerView(releasable);
			_fileView.connectRangeOrWhole(_sourceRef.get(), 0, size);
			_fileView.setWritable();
			delete _decoder;
			_decoder = new RawDecoder(&_fileView, &_encodedView);
		} else {
			warning("Read error: Unknown barn format");
			return false;
		}
	}

	if (decodeNow)
		return ensureDecoded(0, _fileView.getSize());

	return true;
}

int32 BarnResource::read(void *dst, int32 size) {
	int32 count = size;

	if (_fileView.getSize() - _readPos < size)
		count = _fileView.getSize() - _readPos;

	if (count <= 0)
		return 0;

	byte *pointer = getReadPointer();
	if (!pointer) {
		warning("BarnResource::read(): resource '%s' has no data", _name.c_str());
		return 0;
	}

	memcpy(dst, pointer, count);
	_readPos += count;
	return count;
}

byte *BarnResource::getReadPointer() {
	if (!ensureDecoded(0, _fileView.getSize()))
		return nullptr;

	byte *pointer = _fileView.getPointer();
	if (!pointer)
		return nullptr;

	return pointer + _readPos;
}

int BarnResource::write(int, int) {
	return 0;
}

int32 BarnResource::readLine(char *dst, int32 maxCount) {
	int32 remaining = _fileView.getSize() - _readPos;
	MemorySpan span((const char *)getReadPointer(), remaining);
	int32 result = span.readLine(dst, maxCount);
	_readPos += result;
	return result;
}

int BarnResource::seek(int32 offset, int whence) {
	int32 position;

	if (whence) {
		if (whence == 1) {
			position = _readPos + offset;
		} else {
			if (whence != 2)
				return -1;

			position = _fileView.getSize() - offset;
		}
	} else {
		position = offset;
	}

	if (position >= 0 && position <= _fileView.getSize()) {
		_readPos = position;
		return 0;
	}

	return -1;
}

RefPtr<BarnResourceView> BarnResource::createView(int32 offset, int32 size) {
	RefPtr<BarnResourceView> result;
	int32 resourceSize = _fileView.getSize();
	if (offset >= 0 && offset <= resourceSize) {
		int32 viewSize = size;
		bool valid = false;

		if (size == -1) {
			viewSize = resourceSize - offset;
			valid = true;
		} else if (offset + size >= 0 && offset + size <= resourceSize) {
			if (!size)
				viewSize = resourceSize - offset;

			valid = true;
		}

		if (valid) {
			if (!ensureDecoded(offset, viewSize))
				return result;

			RefPtr<BarnResourceView> view(new BarnResourceView(this, offset + _sourceOffset, viewSize));
			_views.push_back(view);
			addRef();
			result = view;
		}
	}

	return result;
}

void BarnResource::removeView(BarnResourceView *view) {
	uint index = 0;
	while (index < _views.size() && _views[index].get() != view)
		index++;

	if (index < _views.size())
		_views.remove_at(index);
	else
		warning("BarnResource::removeView(): view is not registered");

	release();
}

bool BarnResource::hasNoViews() const {
	return _views.empty();
}

void BarnResource::dump(const ReportScope *parent) {
	if (!Gk3Engine::isDeveloperMode())
		return;

	ReportScope scope(__FILE__, __LINE__, 7, parent);
	DataSource *source = _sourceRef.get();
	if (!source) {
		warning("BarnResource::dump(): no data source");
		return;
	}

	byte *directPointer = source->getDirectPointer();
	int32 size = _fileView.getSize();

	if (directPointer)
		scope.print("Map [Other]: 0x%08X, Base Offset: %d, Size: %d", (uint32)(uintptr)directPointer, _sourceOffset, size);
	else
		scope.print("Map [Win32]: 0x%08X, Base Offset: %d, Size: %d", (uint32)(uintptr)source, _sourceOffset, size);

	if (_decoder)
		scope.print(", Decode Ptr: %d", _decodedBytes);

	scope.print(", Name: '%s'\n", _name.c_str());
	scope.indent();

	if (_fileView.isMappedOrEmpty()) {
		scope.print("File view:\n");
		scope.indent();
		_fileView.dump(&scope);
		scope.unindent();
	}

	for (uint i = 0; i < _views.size(); i++) {
		if (_views[i].get())
			_views[i]->dump(&scope);
	}

	scope.unindent();
}

bool BarnResource::ensureDecoded(int32 offset, int32 count) {
	if (_encodedSourceRef.get()) {
		if (offset + count > _decodedBytes) {
			if (!_decoder) {
				warning("BarnResource::ensureDecoded(): resource '%s' has no decoder", _name.c_str());
				return false;
			}

			int32 decodedBytes = _decoder->decodeUpTo(offset + count);
			if (decodedBytes < 0)
				return false;

			_decodedBytes = decodedBytes;
			if (_decodedBytes >= _fileView.getSize()) {
				_encodedView.disconnect();
				_decodedBytes = 0;
				delete _decoder;
				_decoder = nullptr;
				_encodedSourceRef->unregisterView(static_cast<Releasable *>(this));
				_encodedSourceRef.reset();
			}
		}
	}

	return true;
}

int32 BarnResource::lzoDecompress(void *dst, int32 dstCapacity, const void *src, int32 srcLen) {
	if (!srcLen)
		return 0;

	if (srcLen < 0 || dstCapacity < 0) {
		warning("BarnResource::lzoDecompress(): invalid buffer size");
		return -1;
	}

	uint32 outLength = dstCapacity;
	if (lzo1xDecompress((const byte *)src, srcLen, (byte *)dst, &outLength))
		return -1;

	return outLength;
}

bool BarnResource::lzoReadCount(const byte *in, uint32 inLen, uint32 *ip, uint32 *count) {
	uint32 value = 0;

	while (true) {
		if (*ip >= inLen)
			return false;

		if (in[*ip] != 0)
			break;

		value += 255;
		(*ip)++;
	}

	value += in[*ip];
	(*ip)++;
	*count = value;
	return true;
}

bool BarnResource::lzoCopyLiteral(const byte *in, uint32 inLen, uint32 *ip, byte *out, uint32 capacity, uint32 *op, uint32 count) {
	if (count > inLen - *ip || count > capacity - *op)
		return false;

	for (uint32 i = 0; i < count; i++)
		out[*op + i] = in[*ip + i];

	*ip += count;
	*op += count;
	return true;
}

bool BarnResource::lzoCopyMatch(byte *out, uint32 capacity, uint32 *op, uint32 distance, uint32 count) {
	if (distance == 0 || distance > *op || count > capacity - *op)
		return false;

	for (uint32 i = 0; i < count; i++)
		out[*op + i] = out[*op + i - distance];

	*op += count;
	return true;
}

int BarnResource::lzo1xDecompress(const byte *in, uint32 inLen, byte *out, uint32 *outLen) {
	uint32 ip = 0;
	uint32 op = 0;
	uint32 capacity = *outLen;
	uint32 t;
	uint32 distance = 0;
	uint32 extra;

	*outLen = 0;

	if (inLen == 0)
		goto inputOverrun;

	if (in[ip] > 17) {
		t = in[ip++] - 17;
		if (t < 4)
			goto matchNext;

		if (!lzoCopyLiteral(in, inLen, &ip, out, capacity, &op, t))
			goto overrun;

		goto firstLiteralRun;
	}

	for (;;) {
		if (ip >= inLen)
			goto inputOverrun;

		t = in[ip++];
		if (t >= 16)
			goto match;

		if (t == 0) {
			if (!lzoReadCount(in, inLen, &ip, &extra))
				goto inputOverrun;

			t = 15 + extra;
		}

		if (!lzoCopyLiteral(in, inLen, &ip, out, capacity, &op, t + 3))
			goto overrun;

firstLiteralRun:
		if (ip >= inLen)
			goto inputOverrun;

		t = in[ip++];
		if (t >= 16)
			goto match;

		if (ip >= inLen)
			goto inputOverrun;

		distance = 0x0801 + (t >> 2) + (in[ip++] << 2);
		if (!lzoCopyMatch(out, capacity, &op, distance, 3))
			goto overrun;

		goto matchDone;

		for (;;) {
match:
			if (t >= 64) {
				if (ip >= inLen)
					goto inputOverrun;

				distance = 1 + ((t >> 2) & 7) + (in[ip++] << 3);
				t = (t >> 5) - 1;
				goto copyMatch;
			} else if (t >= 32) {
				t &= 31;
				if (t == 0) {
					if (!lzoReadCount(in, inLen, &ip, &extra))
						goto inputOverrun;

					t = 31 + extra;
				}

				if (inLen - ip < 2)
					goto inputOverrun;

				distance = 1 + (in[ip] >> 2) + (in[ip + 1] << 6);
				ip += 2;
			} else if (t >= 16) {
				uint32 base = (t & 8) << 11;
				t &= 7;
				if (t == 0) {
					if (!lzoReadCount(in, inLen, &ip, &extra))
						goto inputOverrun;

					t = 7 + extra;
				}

				if (inLen - ip < 2)
					goto inputOverrun;

				distance = base + (in[ip] >> 2) + (in[ip + 1] << 6);
				ip += 2;

				if (distance == 0)
					goto endOfStream;

				distance += 0x4000;
			} else {
				if (ip >= inLen)
					goto inputOverrun;

				distance = 1 + (t >> 2) + (in[ip++] << 2);
				if (!lzoCopyMatch(out, capacity, &op, distance, 2))
					goto overrun;

				goto matchDone;
			}

copyMatch:
			if (!lzoCopyMatch(out, capacity, &op, distance, t + 2))
				goto overrun;

matchDone:
			if (ip < 2)
				goto inputOverrun;

			t = in[ip - 2] & 3;
			if (t == 0)
				break;

matchNext:
			if (!lzoCopyLiteral(in, inLen, &ip, out, capacity, &op, t))
				goto overrun;

			if (ip >= inLen)
				goto inputOverrun;

			t = in[ip++];
		}
	}

endOfStream:
	*outLen = op;

	if (ip != inLen) {
		warning("BarnResource::lzoDecompress(): input not consumed");
		return 1;
	}

	return 0;

inputOverrun:
	warning("BarnResource::lzoDecompress(): input overrun");
	return 1;

overrun:
	warning("BarnResource::lzoDecompress(): output overrun or invalid back reference");
	return 1;
}

} // End of namespace Gk3
