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

#include "common/path.h"
#include "common/stream.h"
#include "graphics/surface.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The graphics and other resources of the original modules that the movie controller needs: the bitmaps, icons and
 * cursors of the controller bar of each release. They are stored in a data file generated from the original modules,
 * like the other .dat files of ScummVM, and read at run time. Without the file the runtime draws a plain bar and
 * everything else works.
 */
class ResourcePack {
public:
	enum Kind {
		kBitmap,
		kIcon,
		kCursor,
		kData
	};

	/** Returns 0 if the file is missing or its format is not the one supported. */
	static ResourcePack *open(const Common::Path &path);
	~ResourcePack();

	/** A resource is addressed as the original did: release, module name, kind, id. */
	bool has(Version version, const char *module, Kind kind, uint16 id) const;

	/** A decoded copy of a bitmap, icon or cursor; the caller owns it. `palette` receives 256 RGB entries when the image is indexed. */
	Graphics::Surface *loadSurface(Version version, const char *module, Kind kind, uint16 id, byte *palette) const;

	/** Raw bytes of a data resource; the caller owns the stream. */
	Common::SeekableReadStream *loadData(Version version, const char *module, uint16 id) const;

private:
	ResourcePack();
	struct Index;
	Index *_index;
};

} // End of namespace QuickTime

#endif
