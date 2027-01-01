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

#ifndef VIDEO_QUICKTIME_MODERN_CURVE_TRANSFER_H
#define VIDEO_QUICKTIME_MODERN_CURVE_TRANSFER_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The transfer mode of a shape: how the colour of the shape is combined with the pixel that is
 * there. The mode of the stream of shapes is a record of 320 bytes: the colour space that the
 * arithmetic is made in, three matrices that move the colours before and after it, and for each
 * component of the space the operation and the ranges of its numbers.
 *
 * The CIE spaces (XYZ, Yxy, Luv, Lab, YIQ) are made as the original makes them. A mode of a colour
 * set cannot be made from a stream, which would have to carry the address of the set: it leaves
 * the pixel as it is.
 */
class CurveTransfer {
public:
	explicit CurveTransfer(QuickTime::Version version);

	/**
	 * Read a mode from the data of a transfer chunk and find out what it does.
	 *
	 * @param data  The record of the mode; a record that is shorter is read as if the rest was zero.
	 * @param size  How many bytes there are.
	 */
	void setup(const byte *data, uint32 size);

	/**
	 * Whether the mode changes the colours at all (a plain copy in the RGB
	 * space does not).
	 */
	bool changesColors() const { return (_analysis & 0x20) != 0; }

	/**
	 * Combine the colour of a shape with the pixel that is there.
	 *
	 * @param destination  The pixel of the picture.
	 * @param color        The colour of the shape.
	 * @return the pixel that comes of both
	 */
	uint32 match(uint32 destination, uint32 color) const;

	/**
	 * The same for two pixels of 5 bits for each component, one in each half of a number.
	 */
	uint32 matchPair(uint32 destination, uint32 color) const;

private:
	struct Component {
		byte mode;
		byte flags;
		uint16 sourceMinimum, sourceMaximum, deviceMinimum, deviceMaximum, clampMinimum, clampMaximum, operand;
	};

	// A colour: its space and up to four 16 bit components
	struct Color {
		uint32 space;
		uint16 component[4];
	};

	QuickTime::Version _version;
	uint32 _space;
	int32 _sourceMatrix[20];
	int32 _deviceMatrix[20];
	int32 _resultMatrix[20];
	uint32 _flags;
	Component _component[4];
	uint32 _analysis;       // what the mode does: bit 5 when the colours have to be combined
	int _operation;         // 1 copy, 10 exclusive or, 3 anything else
	bool _supported;

	void analyze();
	static bool convert(Color &color, uint32 targetSpace);
	static int componentCount(uint32 space);
	void apply(const Color &source, Color &destination) const;
};

} // End of namespace QuickTimeModern

#endif
