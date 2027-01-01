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

#include "video/quicktime/resources.h"

#include "common/compression/deflate.h"
#include "common/file.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/memstream.h"
#include "common/textconsole.h"

namespace QuickTime {

static const uint32 kMagic = MKTAG('Q', 'T', 'R', 'P');
static const uint16 kFormatVersion = 1;
static const uint32 kHeaderSize = 16;
static const uint32 kDirectoryRecordSize = 16; // without the module name
static const uint32 kImageHeaderSize = 12;
static const int kMaxImageSide = 4096;
static const uint kMaxPaletteEntries = 256;
static const uint16 kFlagCompressed = 1;
static const uint32 kMaxExpandedBlockSize = 1 << 24;

struct ResourcePack::Index {
	struct Entry {
		uint32 offset;
		uint32 size;
		uint16 flags;
	};

	Common::Array<byte> bytes;
	Common::HashMap<Common::String, Entry> entries;

	bool parse();
	const Entry *find(Version version, const char *module, Kind kind, uint16 id) const;
	static Common::String key(Version version, const char *module, Kind kind, uint16 id);

	// The bytes of a block. A compressed block is expanded into `storage`.
	bool readBlock(const Entry &entry, Common::Array<byte> &storage, const byte *&data, uint32 &size) const;
};

Common::String ResourcePack::Index::key(Version version, const char *module, Kind kind, uint16 id) {
	return Common::String::format("%d/%s/%d/%d", (int)version, module, (int)kind, (int)id);
}

const ResourcePack::Index::Entry *ResourcePack::Index::find(Version version, const char *module, Kind kind, uint16 id) const {
	Common::HashMap<Common::String, Entry>::const_iterator it = entries.find(key(version, module, kind, id));
	return it == entries.end() ? 0 : &it->_value;
}

bool ResourcePack::Index::parse() {
	Common::MemoryReadStream in(&bytes[0], bytes.size());

	if (in.readUint32BE() != kMagic) {
		warning("QuickTime: the resource pack has no valid header");
		return false;
	}

	uint16 formatVersion = in.readUint16LE();
	in.readUint16LE();
	uint32 count = in.readUint32LE();
	uint32 fileSize = in.readUint32LE();

	if (formatVersion != kFormatVersion) {
		warning("QuickTime: unsupported resource pack version %d", (int)formatVersion);
		return false;
	}

	if (fileSize != bytes.size()) {
		warning("QuickTime: the resource pack is truncated or damaged");
		return false;
	}

	if (count > (bytes.size() - kHeaderSize) / kDirectoryRecordSize) {
		warning("QuickTime: the directory of the resource pack is damaged");
		return false;
	}

	Common::Array<Common::String> keys;
	Common::Array<Entry> found;

	for (uint32 i = 0; i < count; i++) {
		uint16 release = in.readUint16LE();
		byte kind = in.readByte();
		byte nameLength = in.readByte();
		uint16 id = in.readUint16LE();
		Entry entry;
		entry.flags = in.readUint16LE();
		entry.offset = in.readUint32LE();
		entry.size = in.readUint32LE();

		char module[256];
		if (nameLength == 0 || kind > kData || in.read(module, nameLength) != nameLength || in.err()) {
			warning("QuickTime: the directory of the resource pack is damaged");
			return false;
		}
		module[nameLength] = 0;

		if (entry.flags & ~kFlagCompressed) {
			warning("QuickTime: the resource pack uses a feature this reader does not know");
			return false;
		}

		if ((uint64)entry.offset + entry.size > fileSize) {
			warning("QuickTime: a block of the resource pack is outside the file");
			return false;
		}

		keys.push_back(key((Version)release, module, (Kind)kind, id));
		found.push_back(entry);
	}

	// The blocks follow the directory
	for (uint i = 0; i < found.size(); i++) {
		if (found[i].offset < in.pos()) {
			warning("QuickTime: a block of the resource pack overlaps the directory");
			return false;
		}

		if (entries.contains(keys[i]))
			warning("QuickTime: duplicate resource %s in the pack", keys[i].c_str());
		else
			entries.setVal(keys[i], found[i]);
	}

	return true;
}

bool ResourcePack::Index::readBlock(const Entry &entry, Common::Array<byte> &storage, const byte *&data, uint32 &size) const {
	const byte *stored = bytes.begin() + entry.offset;

	if (!(entry.flags & kFlagCompressed)) {
		data = stored;
		size = entry.size;
		return true;
	}

	// A compressed block holds the size of the data, then a zlib stream
	if (entry.size < 4) {
		warning("QuickTime: a block of the resource pack is truncated");
		return false;
	}

	uint32 expanded = READ_LE_UINT32(stored);
	if (expanded > kMaxExpandedBlockSize) {
		warning("QuickTime: a block of the resource pack is too large");
		return false;
	}

	if (expanded == 0) {
		data = stored;
		size = 0;
		return true;
	}

	storage.resize(expanded);
	unsigned long length = expanded;
	if (!Common::inflateZlib(&storage[0], &length, stored + 4, entry.size - 4) || length != expanded) {
		warning("QuickTime: a block of the resource pack cannot be expanded");
		return false;
	}

	data = &storage[0];
	size = expanded;
	return true;
}

ResourcePack::ResourcePack() : _index(0) {
}

ResourcePack::~ResourcePack() {
	delete _index;
}

ResourcePack *ResourcePack::open(const Common::Path &path) {
	Common::File file;

	if (!file.open(path))
		return 0;

	return open(file);
}

ResourcePack *ResourcePack::open(Common::SeekableReadStream &stream) {
	int64 size = stream.size();

	if (size < (int64)kHeaderSize || size > 0x7FFFFFFF)
		return 0;

	ResourcePack *pack = new ResourcePack();
	pack->_index = new Index();
	pack->_index->bytes.resize((uint)size);

	if (!stream.seek(0) || stream.read(&pack->_index->bytes[0], (uint32)size) != (uint32)size || !pack->_index->parse()) {
		delete pack;
		return 0;
	}

	return pack;
}

uint ResourcePack::size() const {
	return _index->entries.size();
}

bool ResourcePack::has(Version version, const char *module, Kind kind, uint16 id) const {
	return _index->find(version, module, kind, id) != 0;
}

Graphics::Surface *ResourcePack::loadSurface(Version version, const char *module, Kind kind, uint16 id, byte *palette) const {
	if (kind == kData)
		return 0;

	const Index::Entry *entry = _index->find(version, module, kind, id);
	if (!entry)
		return 0;

	Common::Array<byte> storage;
	const byte *block;
	uint32 blockSize;
	if (!_index->readBlock(*entry, storage, block, blockSize))
		return 0;

	Common::MemoryReadStream in(block, blockSize);
	byte depth = in.readByte();
	in.readByte();
	int width = in.readUint16LE();
	int height = in.readUint16LE();
	in.readSint16LE(); // hot spot
	in.readSint16LE();
	uint paletteCount = in.readUint16LE();

	if ((depth != 1 && depth != 8 && depth != 32) || width < 1 || width > kMaxImageSide || height < 1 || height > kMaxImageSide ||
			paletteCount > kMaxPaletteEntries) {
		warning("QuickTime: resource %s %d has an invalid image header", module, (int)id);
		return 0;
	}

	uint rowBytes = depth == 1 ? (width + 7) / 8 : width * (depth / 8);
	uint64 needed = (uint64)kImageHeaderSize + paletteCount * 3 + (uint64)rowBytes * height;
	if (needed > blockSize) {
		warning("QuickTime: resource %s %d is truncated", module, (int)id);
		return 0;
	}

	byte colors[kMaxPaletteEntries * 3];
	memset(colors, 0, sizeof(colors));
	if (paletteCount != 0) {
		in.read(colors, paletteCount * 3);
	} else if (depth == 1) {
		memset(colors + 3, 0xFF, 3);
	} else if (depth == 8) {
		for (uint i = 0; i < kMaxPaletteEntries; i++)
			memset(colors + i * 3, i, 3);
	}

	Graphics::Surface *surface = new Graphics::Surface();
	surface->create(width, height, depth == 32 ? Graphics::PixelFormat::createFormatRGBA32() : Graphics::PixelFormat::createFormatCLUT8());

	Common::Array<byte> row(rowBytes);
	for (int y = 0; y < height; y++) {
		in.read(&row[0], rowBytes);

		if (depth == 1) {
			byte *dst = (byte *)surface->getBasePtr(0, y);
			for (int x = 0; x < width; x++)
				dst[x] = (row[x >> 3] >> (7 - (x & 7))) & 1;
		} else if (depth == 8) {
			memcpy(surface->getBasePtr(0, y), &row[0], width);
		} else {
			uint32 *dst = (uint32 *)surface->getBasePtr(0, y);
			for (int x = 0; x < width; x++)
				dst[x] = surface->format.ARGBToColor(row[x * 4 + 3], row[x * 4], row[x * 4 + 1], row[x * 4 + 2]);
		}
	}

	if (palette && depth != 32)
		memcpy(palette, colors, sizeof(colors));

	return surface;
}

bool ResourcePack::loadHotSpot(Version version, const char *module, uint16 id, int16 &x, int16 &y) const {
	const Index::Entry *entry = _index->find(version, module, kCursor, id);
	if (!entry)
		return false;

	Common::Array<byte> storage;
	const byte *block;
	uint32 blockSize;
	if (!_index->readBlock(*entry, storage, block, blockSize) || blockSize < kImageHeaderSize)
		return false;

	Common::MemoryReadStream in(block, blockSize);
	in.skip(6);
	x = in.readSint16LE();
	y = in.readSint16LE();
	return true;
}

Common::SeekableReadStream *ResourcePack::loadData(Version version, const char *module, uint16 id) const {
	const Index::Entry *entry = _index->find(version, module, kData, id);
	if (!entry)
		return 0;

	Common::Array<byte> storage;
	const byte *block;
	uint32 blockSize;
	if (!_index->readBlock(*entry, storage, block, blockSize))
		return 0;

	byte *copy = (byte *)malloc(blockSize ? blockSize : 1);
	memcpy(copy, block, blockSize);
	return new Common::MemoryReadStream(copy, blockSize, DisposeAfterUse::YES);
}

bool ResourcePackWriter::addImage(Version version, const char *module, ResourcePack::Kind kind, uint16 id, const ResourcePackImage &image) {
	const Graphics::Surface *surface = image.surface;
	uint nameLength = strlen(module);

	if (kind == ResourcePack::kData || !surface || nameLength == 0 || nameLength > 255)
		return false;

	if (surface->w < 1 || surface->w > kMaxImageSide || surface->h < 1 || surface->h > kMaxImageSide)
		return false;

	if (image.storedDepth != 1 && image.storedDepth != 8 && image.storedDepth != 32)
		return false;

	if (surface->format.bytesPerPixel != (image.storedDepth == 32 ? 4 : 1))
		return false;

	if (image.paletteCount > kMaxPaletteEntries || (image.paletteCount != 0 && !image.palette))
		return false;

	Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);
	out.writeByte(image.storedDepth);
	out.writeByte(0);
	out.writeUint16LE(surface->w);
	out.writeUint16LE(surface->h);
	out.writeSint16LE(image.hotX);
	out.writeSint16LE(image.hotY);
	out.writeUint16LE(image.paletteCount);
	out.write(image.palette, image.paletteCount * 3);

	for (int y = 0; y < surface->h; y++) {
		const byte *src = (const byte *)surface->getBasePtr(0, y);

		if (image.storedDepth == 8) {
			out.write(src, surface->w);
		} else if (image.storedDepth == 1) {
			for (int x = 0; x < surface->w; x += 8) {
				byte bits = 0;
				for (int bit = 0; bit < 8 && x + bit < surface->w; bit++)
					bits |= (src[x + bit] ? 1 : 0) << (7 - bit);
				out.writeByte(bits);
			}
		} else {
			for (int x = 0; x < surface->w; x++) {
				byte a, r, g, b;
				surface->format.colorToARGB(((const uint32 *)src)[x], a, r, g, b);
				out.writeByte(r);
				out.writeByte(g);
				out.writeByte(b);
				out.writeByte(a);
			}
		}
	}

	Entry entry;
	entry.version = version;
	entry.module = module;
	entry.kind = kind;
	entry.id = id;
	entry.block.resize(out.size());
	if (out.size() != 0)
		memcpy(&entry.block[0], out.getData(), out.size());
	_entries.push_back(entry);
	return true;
}

void ResourcePackWriter::addData(Version version, const char *module, uint16 id, const byte *data, uint32 size) {
	Entry entry;
	entry.version = version;
	entry.module = module;
	entry.kind = ResourcePack::kData;
	entry.id = id;
	entry.block.resize(size);
	if (size != 0)
		memcpy(&entry.block[0], data, size);
	_entries.push_back(entry);
}

void ResourcePackWriter::write(Common::WriteStream &out) const {
	uint32 offset = kHeaderSize;
	for (uint i = 0; i < _entries.size(); i++)
		offset += kDirectoryRecordSize + _entries[i].module.size();

	uint32 fileSize = offset;
	for (uint i = 0; i < _entries.size(); i++)
		fileSize += _entries[i].block.size();

	out.writeUint32BE(kMagic);
	out.writeUint16LE(kFormatVersion);
	out.writeUint16LE(0);
	out.writeUint32LE(_entries.size());
	out.writeUint32LE(fileSize);

	for (uint i = 0; i < _entries.size(); i++) {
		const Entry &entry = _entries[i];
		out.writeUint16LE((uint16)entry.version);
		out.writeByte((byte)entry.kind);
		out.writeByte((byte)entry.module.size());
		out.writeUint16LE(entry.id);
		out.writeUint16LE(0);
		out.writeUint32LE(offset);
		out.writeUint32LE(entry.block.size());
		out.write(entry.module.c_str(), entry.module.size());
		offset += entry.block.size();
	}

	for (uint i = 0; i < _entries.size(); i++) {
		if (!_entries[i].block.empty())
			out.write(&_entries[i].block[0], _entries[i].block.size());
	}
}

} // End of namespace QuickTime
