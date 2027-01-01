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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ1_WATERMARK_H
#define VIDEO_QUICKTIME_CODECS_SVQ1_WATERMARK_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * The watermark that a Sorenson Video 1 stream carries in its sample description.
 *
 * Encoders of the free version of the codec put a small 8 bit picture with a transparent colour
 * and an opacity in the description, to be drawn at a position of the luma of every picture. The
 * library does not draw it; it reads the payload to know whether the stream has a usable watermark
 * and which checksum the key frames that belong to it repeat.
 */
class Svq1Watermark {
public:
	Svq1Watermark();

	/**
	 * Reads and checks the payload of the watermark.
	 *
	 * The payload is made of the opacity in percent, the transparent colour, the width, the height,
	 * the horizontal and the vertical position of the picture (all 32 bit, little endian) and then
	 * one byte for each pixel, row by row.
	 *
	 * @param payload      The expanded bytes.
	 * @param size         Their number.
	 * @param planeWidth   The width of the luma plane that the watermark is meant for.
	 * @param planeHeight  Its height.
	 * @return Whether the watermark is usable: the opacity and the colour are in range and the
	 *         picture, with its width rounded up to an even number, fits in the plane.
	 */
	bool load(const byte *payload, uint32 size, int planeWidth, int planeHeight);

	bool isLoaded() const { return _loaded; }

	/**
	 * The checksum that key frames with the watermark code repeat to show they
	 * belong to it.
	 */
	uint16 checksum() const { return _checksum; }

private:
	bool _loaded;
	uint16 _checksum;
};

} // End of namespace QuickTime

#endif
