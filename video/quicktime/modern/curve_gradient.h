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

#ifndef VIDEO_QUICKTIME_MODERN_CURVE_GRADIENT_H
#define VIDEO_QUICKTIME_MODERN_CURVE_GRADIENT_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * A stop of a colour ramp: where it is along the ramp (16.16) and the alpha,
 * red, green and blue that it has (16 bit numbers).
 */
struct RampStop {
	uint16 alpha, red, green, blue;
	int32 position;
};

/**
 * Read the stops of a ramp from the data of a gradient chunk: 12 bytes each, the four 16 bit
 * components and the position as a big endian number. The components of the stops are in the
 * order of the machine in the releases up to 4.1.2 and big endian from 5.02.
 */
uint readRampStops(QuickTime::Version version, const byte *data, uint32 size, Common::Array<RampStop> &stops);

/**
 * The colours of a gradient fill: a linear one, along a direction, or a radial one, around a
 * centre, over a ramp of colours.
 *
 * The colour of a pixel is made from the colour of the pixel before it, row by row, so the
 * pixels are asked in the order that the fill draws them: beginSpan names the row and the first
 * column of the span, and next gives the colour of each pixel in turn.
 */
class CurveGradient {
public:
	CurveGradient();

	/**
	 * Prepare the gradient of a shape.
	 *
	 * @param version  The release.
	 * @param kind     0 for a linear gradient, 1 for a radial one. Any other number is a gradient that
	 *                 is never set up: it goes along the ramp from its first stop only.
	 * @param stops    The ramp.
	 * @param value    The radius of a radial gradient, the angle of a linear one (16.16).
	 * @param centerX  The centre of a radial gradient, in pixels, or the point that a linear one turns around.
	 * @param bounds   The box of the gradient: left, top, right, bottom.
	 */
	void setup(QuickTime::Version version, int32 kind, const Common::Array<RampStop> &stops, uint first, int32 value, int32 centerX, int32 centerY,
		const int32 bounds[4]);

	/**
	 * The row of the display that the first row of the picture is in. The dither of the pixels
	 * goes by the parity of the row of the display, not of the row of the picture.
	 */
	void setRowOrigin(int32 row) { _rowOrigin = row; }

	/** Move to the first pixel of a span of a row. */
	void beginSpan(int32 row, int32 column);

	/**
	 * The colour of the next pixel of the row, a 32 bit pixel with the alpha in
	 * the high byte.
	 */
	uint32 next();

	/**
	 * The same with the number that the components are dithered by, in 16 bit
	 * units, given.
	 */
	uint32 nextDithered(int32 dither);

	/**
	 * The colours of the next two pixels of the row as pixels of 16 bits (5 bits for each
	 * component): the first in the high half of the number, the second in the low half.
	 */
	uint32 nextPair16();

private:
	QuickTime::Version _version;
	const RampStop *_stops;
	uint _stopCount;
	uint _first;          // the first stop of the ramp
	uint _current;        // the stop that the position is after
	int32 _kind;          // 0 linear, 1 radial
	int32 _bounds[4];
	int32 _row;
	int32 _column;
	int32 _position;      // where along the ramp the pixel is, 16.16
	int32 _step;          // the change of the position from a pixel to the next
	int32 _channel[4];    // red, green, blue and alpha of the pixel, as the part of the way from the stop that it is at
	int32 _channelStep[4];
	int32 _ditherPhase;
	int32 _rowOrigin;

	// A linear gradient
	int32 _offsetX, _offsetY, _signX, _signY;
	int32 _slope, _bias, _length, _tangent, _inverseTangent, _intercept;

	// A radial gradient
	int32 _scale;         // the radius
	int32 _distance;      // the distance of the pixel from the centre, in the units of the next step
	int32 _centerX, _centerY;

	void setupLinear(float angle, int32 centerX, int32 centerY);
	void beginRow(int32 row);
	bool trackStop(int32 position);
	void advance();
	void nextComponents(int32 dither, int32 &red, int32 &green, int32 &blue, int32 &alpha);
	int32 stopComponent(uint stop, int channel) const;
};

} // End of namespace QuickTimeModern

#endif
