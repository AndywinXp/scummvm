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

#ifndef VIDEO_QUICKTIME_MODERN_MATTE_H
#define VIDEO_QUICKTIME_MODERN_MATTE_H

#include "common/rect.h"

#include "video/quicktime/common/region.h"
#include "video/quicktime/display.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

/**
 * What the original shows of a picture that is drawn through the matte of a track.
 *
 * A picture of one bit is made first, as large as the part of the picture that is
 * drawn, and the matte is copied into it with the dither flag through the clip of
 * the track, so that the dither is done where the clip lets the picture through.
 * Then the picture is copied where the bits are set. A copy through a bitmap reads
 * the bits a word at a time, and a word that starts with a set bit makes the
 * pixels before it in the same group of 32 pixels show too.
 */
class MatteMask {
public:
	/**
	 * The base 2 logarithm of the bits of a pixel: the words of a surface hold 32 >> shift
	 * pixels.
	 */
	static int pixelShift(uint bitsPerPixel) {
		return bitsPerPixel <= 1 ? 0 : (bitsPerPixel == 2 ? 1 : (bitsPerPixel <= 4 ? 2 : (bitsPerPixel <= 8 ? 3 : (bitsPerPixel <= 16 ? 4 : 5))));
	}

	/**
	 * The pixels that the picture of a decompression sequence shows.
	 *
	 * The rows of the matte that are copied are the rows from the first row of the
	 * band that the codec decoded, as many as the part has: that is the first row
	 * of the part unless the codec decodes in bands that start earlier. The release
	 * of 3.0 draws nothing when the picture is scaled; the later ones are not
	 * done here.
	 *
	 * @param matte        The matte of the track.
	 * @param source       The part of the picture that is drawn.
	 * @param destination  Where it goes, in the coordinates of the surface.
	 * @param startLine    The first row of the picture that the codec decoded.
	 * @param clip         The region of the surface that may change; 0 for all of it.
	 * @param surface      The area of the surface.
	 * @param pixelShift   The base 2 logarithm of the bits of a pixel of the surface.
	 * @param shown        Receives the pixels of the surface that are drawn.
	 * @return false when the way that the original draws a picture of this kind is not
	 *         known; then nothing is made.
	 */
	static bool ofSequence(const Matte &matte, const Common::Rect &source, const Common::Rect &destination, int startLine, const QuickTime::Region *clip,
		const Common::Rect &surface, int pixelShift, QuickTime::Version version, QuickTime::Region &shown);

	/**
	 * The pixels that a picture of a handler shows when it is copied through the matte
	 * of its track (the picture is a layer that the handler drew).
	 *
	 * The whole matte is copied with the dither flag into a picture of one bit as large
	 * as the part, that picture is made a region, the region is moved or scaled to the
	 * destination and cut by the clip, and the picture is drawn through it with its own
	 * graphics mode.
	 *
	 * @param matte        The matte of the track.
	 * @param source       The part of the picture that is drawn.
	 * @param destination  Where it goes, in the coordinates of the surface.
	 * @param clip         The region of the surface that may change; 0 for all of it.
	 * @param shown        Receives the pixels of the surface that are drawn.
	 */
	static void ofImage(const Matte &matte, const Common::Rect &source, const Common::Rect &destination, const QuickTime::Region *clip,
		QuickTime::Version version, QuickTime::Region &shown);

	/**
	 * Paint black the pixels that a turned or skewed picture shows through its matte: the
	 * picture that is copied has black where the turned picture does not reach.
	 *
	 * @param target  The picture to paint.
	 * @param shown   The pixels that the matte lets through.
	 */
	static void paintBlack(const TransferTarget &target, const QuickTime::Region &shown);
};

} // End of namespace QuickTimeModern

#endif
