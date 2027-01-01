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
 * Creates quicktime.dat, the resource pack of the QuickTime movie controller: the
 * bitmaps, icons and cursors of the controllers of the original QuickTime releases,
 * and the few data tables that go with them. The runtime reads the file through
 * QuickTime::ResourcePack (video/quicktime/resources.h), which also describes the
 * layout of the file written here.
 *
 * usage: create_quicktime <folder> [<output file>]
 *
 * The folder holds the pictures and a manifest.txt that lists them. The manifest has
 * one line per resource, fields separated by tabs, lines that start with # are
 * comments:
 *
 *   release  module  kind  id  file  width  height  depth  hotx  hoty  ...
 *
 *   release  the QuickTime release as QuickTime::Version numbers it (110, 201, 212,
 *            300, 412, 502)
 *   module   the module that held the resource in the original
 *   kind     bitmap, icon, cursor or data
 *   id       what the original asked for, 0 to 65535
 *   file     the file of the resource relative to the folder; several lines may name
 *            the same file
 *   width, height, depth  size and colour depth of the original, only checked
 *   hotx, hoty   hot spot of a cursor, - for any other resource
 *
 * Any further field is ignored. Pictures are PNG files, either indexed (1, 2, 4 or 8
 * bits, stored with their palette) or RGB or RGBA with 8 bits per channel (stored as
 * 32 bit pictures with an alpha channel). A line of kind data names a file whose bytes
 * are stored as they are.
 *
 * Identical blocks are stored once, and a block is deflated when that makes it smaller.
 */

// Disable symbol overrides so that we can use system headers.
#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include <zlib.h>

#include "common/scummsys.h"

typedef std::vector<uint8> Bytes;

static const char kMagic[] = "QTRP";
static const uint16 kFormatVersion = 1;
static const uint32 kHeaderSize = 16;
static const uint32 kDirectoryRecordSize = 16; // without the module name
static const uint16 kFlagCompressed = 1;
static const int kMaxImageSide = 4096;
static const uint kMaxPaletteEntries = 256;

enum Kind {
	kBitmap,
	kIcon,
	kCursor,
	kData
};

struct Picture {
	int width;
	int height;
	int bitDepth;  // of an indexed picture: 1, 2, 4 or 8
	bool indexed;
	Bytes palette; // RGB triples
	Bytes pixels;  // indexed: one index per byte; otherwise R, G, B, A per pixel
	Picture() : width(0), height(0), bitDepth(8), indexed(false) {}
};

struct Entry {
	uint16 release;
	uint8 kind;
	std::string module;
	uint16 id;
	uint32 block;
};

struct Block {
	Bytes data;   // the bytes of the resource
	Bytes stored; // what goes into the file
	uint16 flags;
	uint32 offset;
	Block() : flags(0), offset(0) {}
};

static void error(const char *format, ...) {
	va_list args;

	fprintf(stderr, "create_quicktime: ");
	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
	fprintf(stderr, "\n");
	exit(1);
}

static void put16(Bytes &out, uint v) {
	out.push_back((uint8)(v & 0xFF));
	out.push_back((uint8)((v >> 8) & 0xFF));
}

static void put32(Bytes &out, uint32 v) {
	put16(out, v & 0xFFFF);
	put16(out, v >> 16);
}

static uint32 get32BE(const uint8 *p) {
	return ((uint32)p[0] << 24) | ((uint32)p[1] << 16) | ((uint32)p[2] << 8) | p[3];
}

static void readFile(const std::string &path, Bytes &out) {
	FILE *file = fopen(path.c_str(), "rb");
	if (!file)
		error("cannot open %s", path.c_str());

	out.clear();
	uint8 buffer[4096];
	size_t count;
	while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
		out.insert(out.end(), buffer, buffer + count);

	fclose(file);
}

static int paethPredictor(int a, int b, int c) {
	int p = a + b - c;
	int pa = abs(p - a);
	int pb = abs(p - b);
	int pc = abs(p - c);

	if (pa <= pb && pa <= pc)
		return a;

	return pb <= pc ? b : c;
}

// Reads a PNG file without interlacing. Indexed pictures keep their indices and palette,
// everything else comes back as RGBA.
static void loadPNG(const std::string &path, Picture &picture) {
	Bytes file;
	readFile(path, file);

	static const uint8 signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	if (file.size() < 8 || memcmp(&file[0], signature, 8) != 0)
		error("%s is not a PNG file", path.c_str());

	int width = 0, height = 0, bitDepth = 0, colorType = 0;
	Bytes palette, transparency, compressed;
	bool done = false;

	size_t pos = 8;
	while (!done && pos + 12 <= file.size()) {
		uint32 length = get32BE(&file[pos]);
		const uint8 *type = &file[pos + 4];

		if (length > file.size() || pos + 12 + length > file.size())
			error("%s is truncated", path.c_str());

		const uint8 *data = &file[pos + 8];
		uint32 crc = crc32(0, type, length + 4);
		if (crc != get32BE(data + length))
			error("%s has a damaged chunk", path.c_str());

		if (memcmp(type, "IHDR", 4) == 0 && length == 13) {
			width = (int)get32BE(data);
			height = (int)get32BE(data + 4);
			bitDepth = data[8];
			colorType = data[9];
			if (data[10] != 0 || data[11] != 0 || data[12] != 0)
				error("%s is interlaced or uses an unknown method", path.c_str());
		} else if (memcmp(type, "PLTE", 4) == 0) {
			palette.assign(data, data + length);
		} else if (memcmp(type, "tRNS", 4) == 0) {
			transparency.assign(data, data + length);
		} else if (memcmp(type, "IDAT", 4) == 0) {
			compressed.insert(compressed.end(), data, data + length);
		} else if (memcmp(type, "IEND", 4) == 0) {
			done = true;
		}

		pos += 12 + length;
	}

	if (width < 1 || height < 1 || width > kMaxImageSide || height > kMaxImageSide)
		error("%s has an unsupported size", path.c_str());

	int channels = 0;
	if (colorType == 3 && (bitDepth == 1 || bitDepth == 2 || bitDepth == 4 || bitDepth == 8))
		channels = 1;
	else if (colorType == 2 && bitDepth == 8)
		channels = 3;
	else if (colorType == 6 && bitDepth == 8)
		channels = 4;
	else
		error("%s: colour type %d with %d bits is not supported", path.c_str(), colorType, bitDepth);

	if (colorType == 3 && (palette.empty() || palette.size() % 3 != 0 || palette.size() / 3 > kMaxPaletteEntries))
		error("%s has no usable palette", path.c_str());

	size_t rowBytes = ((size_t)width * channels * bitDepth + 7) / 8;
	size_t bpp = (channels * bitDepth + 7) / 8;
	Bytes raw((rowBytes + 1) * height);
	uLongf rawSize = (uLongf)raw.size();
	if (uncompress(&raw[0], &rawSize, &compressed[0], (uLong)compressed.size()) != Z_OK || rawSize != raw.size())
		error("%s: the picture data is damaged", path.c_str());

	// Undo the filters row by row
	Bytes previous(rowBytes, 0);
	Bytes rows(rowBytes * height);
	for (int y = 0; y < height; y++) {
		uint8 *line = &rows[y * rowBytes];
		const uint8 *src = &raw[y * (rowBytes + 1)];
		int filter = src[0];
		src++;

		for (size_t x = 0; x < rowBytes; x++) {
			int left = x >= bpp ? line[x - bpp] : 0;
			int up = previous[x];
			int upLeft = x >= bpp ? previous[x - bpp] : 0;
			int value;

			switch (filter) {
			case 0:
				value = src[x];
				break;
			case 1:
				value = src[x] + left;
				break;
			case 2:
				value = src[x] + up;
				break;
			case 3:
				value = src[x] + ((left + up) >> 1);
				break;
			case 4:
				value = src[x] + paethPredictor(left, up, upLeft);
				break;
			default:
				error("%s uses an unknown filter", path.c_str());
				value = 0;
			}

			line[x] = (uint8)value;
		}

		previous.assign(line, line + rowBytes);
	}

	picture.width = width;
	picture.height = height;
	picture.bitDepth = bitDepth;
	picture.indexed = colorType == 3 && transparency.empty();
	picture.palette = palette;
	picture.pixels.clear();

	for (int y = 0; y < height; y++) {
		const uint8 *line = &rows[y * rowBytes];

		for (int x = 0; x < width; x++) {
			if (colorType == 3) {
				int index;
				if (bitDepth == 8) {
					index = line[x];
				} else {
					int perByte = 8 / bitDepth;
					int shift = 8 - bitDepth * (x % perByte + 1);
					index = (line[x / perByte] >> shift) & ((1 << bitDepth) - 1);
				}

				if ((size_t)index * 3 + 2 >= palette.size())
					error("%s uses a colour that is not in its palette", path.c_str());

				if (picture.indexed) {
					picture.pixels.push_back((uint8)index);
				} else {
					picture.pixels.insert(picture.pixels.end(), &palette[index * 3], &palette[index * 3] + 3);
					picture.pixels.push_back((size_t)index < transparency.size() ? transparency[index] : 255);
				}
			} else {
				picture.pixels.insert(picture.pixels.end(), line + x * channels, line + x * channels + 3);
				picture.pixels.push_back(channels == 4 ? line[x * 4 + 3] : 255);
			}
		}
	}
}

// The block of an image, as ResourcePack reads it: stored depth (1, 8 or 32), a zero,
// width, height, hot spot, the number of palette entries, the palette as RGB triples
// and the rows without padding, except that 1-bit rows are padded to whole bytes.
static void makeImageBlock(const Picture &picture, int hotX, int hotY, Bytes &block) {
	int storedDepth = !picture.indexed ? 32 : (picture.bitDepth == 1 ? 1 : 8);
	size_t paletteEntries = picture.indexed ? picture.palette.size() / 3 : 0;

	block.clear();
	block.push_back((uint8)storedDepth);
	block.push_back(0);
	put16(block, picture.width);
	put16(block, picture.height);
	put16(block, (uint16)hotX);
	put16(block, (uint16)hotY);
	put16(block, (uint)paletteEntries);

	if (picture.indexed)
		block.insert(block.end(), picture.palette.begin(), picture.palette.end());

	for (int y = 0; y < picture.height; y++) {
		const uint8 *src = &picture.pixels[(size_t)y * picture.width * (storedDepth == 32 ? 4 : 1)];

		if (storedDepth == 1) {
			for (int x = 0; x < picture.width; x += 8) {
				uint8 bits = 0;
				for (int bit = 0; bit < 8 && x + bit < picture.width; bit++)
					bits |= (src[x + bit] & 1) << (7 - bit);
				block.push_back(bits);
			}
		} else {
			block.insert(block.end(), src, src + picture.width * (storedDepth == 32 ? 4 : 1));
		}
	}
}

static std::vector<std::string> splitFields(const std::string &line) {
	std::vector<std::string> fields;
	size_t start = 0;

	for (;;) {
		size_t tab = line.find('\t', start);
		if (tab == std::string::npos) {
			fields.push_back(line.substr(start));
			break;
		}

		fields.push_back(line.substr(start, tab - start));
		start = tab + 1;
	}

	return fields;
}

static int parseNumber(const std::string &text, const char *what, int line) {
	char *end = 0;
	long value = strtol(text.c_str(), &end, 10);

	if (text.empty() || *end != 0)
		error("manifest line %d: %s '%s' is not a number", line, what, text.c_str());

	return (int)value;
}

static Kind parseKind(const std::string &text, int line) {
	if (text == "bitmap")
		return kBitmap;
	if (text == "icon")
		return kIcon;
	if (text == "cursor")
		return kCursor;
	if (text == "data")
		return kData;

	error("manifest line %d: unknown kind '%s'", line, text.c_str());
	return kData;
}

// Deflates a block when that is smaller. A deflated block starts with its size.
static void compressBlock(Block &block) {
	block.stored = block.data;
	block.flags = 0;

	if (block.data.size() < 64)
		return;

	uLongf size = compressBound((uLong)block.data.size());
	Bytes packed(size);
	if (compress2(&packed[0], &size, &block.data[0], (uLong)block.data.size(), Z_BEST_COMPRESSION) != Z_OK)
		return;

	if (size + 4 >= block.data.size())
		return;

	block.stored.clear();
	put32(block.stored, (uint32)block.data.size());
	block.stored.insert(block.stored.end(), packed.begin(), packed.begin() + size);
	block.flags = kFlagCompressed;
}

int main(int argc, char *argv[]) {
	if (argc < 2 || argc > 3) {
		fprintf(stderr, "usage: %s <folder> [<output file>]\n", argv[0]);
		return 1;
	}

	std::string folder = argv[1];
	std::string outputName = argc > 2 ? argv[2] : "quicktime.dat";

	Bytes manifestBytes;
	readFile(folder + "/manifest.txt", manifestBytes);
	std::string manifest(manifestBytes.begin(), manifestBytes.end());

	std::vector<Entry> entries;
	std::vector<Block> blocks;
	std::map<Bytes, uint32> blockIndex;
	std::map<std::string, uint32> seenKeys;
	size_t dataBytes = 0;

	size_t start = 0;
	int lineNumber = 0;
	while (start < manifest.size()) {
		size_t end = manifest.find('\n', start);
		if (end == std::string::npos)
			end = manifest.size();

		std::string line = manifest.substr(start, end - start);
		start = end + 1;
		lineNumber++;

		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);

		if (line.empty() || line[0] == '#')
			continue;

		std::vector<std::string> fields = splitFields(line);
		if (fields.size() < 10)
			error("manifest line %d has %d fields, 10 are needed", lineNumber, (int)fields.size());

		Entry entry;
		int release = parseNumber(fields[0], "release", lineNumber);
		int id = parseNumber(fields[3], "id", lineNumber);
		entry.module = fields[1];
		entry.kind = parseKind(fields[2], lineNumber);

		if (release < 1 || release > 0xFFFF || id < 0 || id > 0xFFFF)
			error("manifest line %d: release or id out of range", lineNumber);
		if (entry.module.empty() || entry.module.size() > 255)
			error("manifest line %d: bad module name", lineNumber);

		entry.release = (uint16)release;
		entry.id = (uint16)id;

		char key[512];
		snprintf(key, sizeof(key), "%d/%s/%d/%d", release, entry.module.c_str(), (int)entry.kind, id);
		if (seenKeys.find(key) != seenKeys.end())
			error("manifest line %d: %s is listed twice", lineNumber, key);
		seenKeys[key] = 1;

		const std::string &file = fields[4];
		Bytes data;
		if (entry.kind == kData) {
			readFile(folder + "/" + file, data);
		} else {
			Picture picture;
			loadPNG(folder + "/" + file, picture);

			if (fields[5] != "-" && (picture.width != parseNumber(fields[5], "width", lineNumber) ||
					picture.height != parseNumber(fields[6], "height", lineNumber)))
				error("manifest line %d: %s does not have the size the manifest says", lineNumber, file.c_str());

			int hotX = 0, hotY = 0;
			if (fields[8] != "-") {
				hotX = parseNumber(fields[8], "hotx", lineNumber);
				hotY = parseNumber(fields[9], "hoty", lineNumber);
			}

			makeImageBlock(picture, hotX, hotY, data);
		}

		std::map<Bytes, uint32>::iterator found = blockIndex.find(data);
		if (found == blockIndex.end()) {
			Block block;
			block.data = data;
			compressBlock(block);
			blocks.push_back(block);
			found = blockIndex.insert(std::make_pair(data, (uint32)(blocks.size() - 1))).first;
			dataBytes += data.size();
		}

		entry.block = found->second;
		entries.push_back(entry);
	}

	if (entries.empty())
		error("the manifest lists no resources");

	// The directory comes first, then the blocks
	uint32 offset = kHeaderSize;
	for (size_t i = 0; i < entries.size(); i++)
		offset += kDirectoryRecordSize + (uint32)entries[i].module.size();

	for (size_t i = 0; i < blocks.size(); i++) {
		blocks[i].offset = offset;
		offset += (uint32)blocks[i].stored.size();
	}

	Bytes out;
	out.insert(out.end(), kMagic, kMagic + 4);
	put16(out, kFormatVersion);
	put16(out, 0);
	put32(out, (uint32)entries.size());
	put32(out, offset);

	for (size_t i = 0; i < entries.size(); i++) {
		const Entry &entry = entries[i];
		const Block &block = blocks[entry.block];

		put16(out, entry.release);
		out.push_back(entry.kind);
		out.push_back((uint8)entry.module.size());
		put16(out, entry.id);
		put16(out, block.flags);
		put32(out, block.offset);
		put32(out, (uint32)block.stored.size());
		out.insert(out.end(), entry.module.begin(), entry.module.end());
	}

	for (size_t i = 0; i < blocks.size(); i++)
		out.insert(out.end(), blocks[i].stored.begin(), blocks[i].stored.end());

	FILE *file = fopen(outputName.c_str(), "wb");
	if (!file)
		error("cannot create %s", outputName.c_str());

	if (fwrite(&out[0], 1, out.size(), file) != out.size() || fclose(file) != 0)
		error("cannot write %s", outputName.c_str());

	printf("%s: %d resources, %d blocks, %d bytes of data, %d bytes in the file\n", outputName.c_str(), (int)entries.size(),
		(int)blocks.size(), (int)dataBytes, (int)out.size());
	return 0;
}
