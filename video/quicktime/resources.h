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

#ifndef VIDEO_QUICKTIME_RESOURCES_H
#define VIDEO_QUICKTIME_RESOURCES_H

#include "common/array.h"
#include "common/path.h"
#include "common/stream.h"
#include "graphics/surface.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The graphics and other resources of the original modules that the movie controller needs: the
 * bitmaps, icons and cursors of the controller bar of each release. They are stored in a data file
 * generated from the original modules, like the other .dat files of ScummVM, and read at run time.
 * Without the file the runtime draws a plain bar and everything else works.
 *
 * Layout of quicktime.dat, all numbers little endian:
 *
 *   header      char[4] "QTRP", uint16 format version (1), uint16 0, uint32 entry count,
 *               uint32 size of the file
 *   directory   one record per entry, directly after the header:
 *               uint16 release (a Version), uint8 kind (Kind), uint8 length of the module name,
 *               uint16 id, uint16 flags, uint32 offset of the block from the start of the file,
 *               uint32 size of the block, then the module name without terminator
 *   blocks      the data of the entries; entries with the same data may share a block
 *
 * Bit 0 of the flags says that the block is compressed: it holds a uint32 with the size of the
 * data, then the data as a zlib stream. No other flag is defined and a pack that sets one is
 * refused. The layouts below are those of the data, after it is expanded.
 *
 * A data block is stored as it is. An image block (bitmap, icon, cursor) starts with
 *   uint8 stored depth (1, 8 or 32), uint8 0, uint16 width, uint16 height, int16 hot spot x,
 *   int16 hot spot y, uint16 number of palette entries, the palette as RGB triples, then the
 *   pixels row by row without padding except that 1-bit rows are padded to whole bytes, most
 *   significant bit first. 32-bit pixels are R, G, B, A bytes.
 */
class ResourcePack {
public:
	enum Kind {
		kBitmap,
		kIcon,
		kCursor,
		kData
	};

	/**
	 * Returns 0 if the file is missing or damaged or its format is not the one
	 * supported.
	 */
	static ResourcePack *open(const Common::Path &path);

	/**
	 * The same for a pack in memory; the stream is read completely and stays
	 * owned by the caller.
	 */
	static ResourcePack *open(Common::SeekableReadStream &stream);
	~ResourcePack();

	/**
	 * A resource is addressed as the original did: release, module name, kind,
	 * id.
	 */
	bool has(Version version, const char *module, Kind kind, uint16 id) const;

	/**
	 * A decoded copy of a bitmap, icon or cursor; the caller owns it. Images stored with 1 or 8
	 * bits come back as CLUT8 and `palette` receives 256 RGB entries (a pack without palette gives
	 * black and white for 1-bit images and a grey ramp for 8-bit ones); 32-bit images come back as
	 * RGBA32 and `palette` is not touched. `palette` may be 0.
	 */
	Graphics::Surface *loadSurface(Version version, const char *module, Kind kind, uint16 id, byte *palette) const;

	bool loadHotSpot(Version version, const char *module, uint16 id, int16 &x, int16 &y) const;

	/** Raw bytes of a data resource; the caller owns the stream. */
	Common::SeekableReadStream *loadData(Version version, const char *module, uint16 id) const;

	/** Number of resources in the pack. */
	uint size() const;

private:
	ResourcePack();
	struct Index;
	Index *_index;
};

/** An image as the writer stores it. */
struct ResourcePackImage {
	const Graphics::Surface *surface; // CLUT8, or 32 bits per pixel for a stored depth of 32
	uint8 storedDepth;                // 1, 8 or 32; with 1 the pixels of the surface are 0 or 1
	const byte *palette;              // RGB triples or 0
	uint16 paletteCount;
	int16 hotX;
	int16 hotY;
	ResourcePackImage() : surface(0), storedDepth(8), palette(0), paletteCount(0), hotX(0), hotY(0) {}
};

/**
 * Builds a pack in memory, for the tests and for the generator of quicktime.dat.
 */
class ResourcePackWriter {
public:
	/**
	 * Returns false, and adds nothing, when the image cannot be stored in the
	 * requested depth.
	 */
	bool addImage(Version version, const char *module, ResourcePack::Kind kind, uint16 id, const ResourcePackImage &image);
	void addData(Version version, const char *module, uint16 id, const byte *data, uint32 size);

	uint size() const { return _entries.size(); }

	void write(Common::WriteStream &out) const;

private:
	struct Entry {
		Version version;
		Common::String module;
		ResourcePack::Kind kind;
		uint16 id;
		Common::Array<byte> block;
	};

	Common::Array<Entry> _entries;
};

} // End of namespace QuickTime

#endif
