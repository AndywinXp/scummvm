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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_DITHER_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_DITHER_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The four-phase RGB554 table of the original: 0x4000 entries per phase, one palette index each.
 * Same construction as Image::DitherCodec::createQuickTimeDitherTable for the releases where the two agree;
 * the differences (the black and white seeds, the queue size) depend on the release.
 */
class DitherTable {
public:
	DitherTable();
	void build(const byte *palette, uint colorCount, Version version);
	byte lookup(uint phase, uint16 rgb554) const { return _data[phase * 0x4000 + rgb554]; }
	const byte *data() const { return _data; }

private:
	byte _data[0x10000];
};

} // End of namespace QuickTime

#endif
