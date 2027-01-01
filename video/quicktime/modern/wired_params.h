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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_PARAMS_H
#define VIDEO_QUICKTIME_MODERN_WIRED_PARAMS_H

#include "common/rect.h"

#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

/**
 * The parameters that the interface of WiredParameters has no room for: a matrix or a graphics mode
 * that is moved by the value it has now and kept between limits, a point, an atom, an event, five
 * numbers. WiredParameters does the work of its methods here.
 *
 * In the rules a limit that is not given (a null pointer) is no limit, and a current value is only
 * needed by the actions that allow the delta flag or the toggle flag.
 */
struct WiredMatrixRules {
	int32 flagsMask;
	const QuickTime::Matrix *current;
	const QuickTime::Matrix *minimum;   // used with the maximum, each number of the matrix is kept between them
	const QuickTime::Matrix *maximum;
	WiredMatrixRules() : flagsMask(0), current(nullptr), minimum(nullptr), maximum(nullptr) {}
};

struct WiredGraphicsModeRules {
	int32 flagsMask;
	const GraphicsMode *current;
	const GraphicsMode *minimum;        // the limits are of the three numbers of the opcolor
	const GraphicsMode *maximum;
	bool isSigned;                      // as in WiredNumberRules
	WiredGraphicsModeRules() : flagsMask(0), current(nullptr), minimum(nullptr), maximum(nullptr), isSigned(false) {}
};

struct WiredPointRules {
	int32 flagsMask;
	const Common::Point *current;
	const Common::Point *minimum;
	const Common::Point *maximum;
	bool isSigned;                      // as in WiredNumberRules
	WiredPointRules() : flagsMask(0), current(nullptr), minimum(nullptr), maximum(nullptr), isSigned(false) {}
};

class WiredParameterReader {
public:
	WiredParameterReader(WiredContext &context, const WiredActionList &actions, WiredAtom action);

	// What WiredParameters answers, with the same rules
	QuickTime::ComponentResult readByte(uint index, byte &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult readShort(uint index, int16 &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult readLong(uint index, int32 &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult readFixed(uint index, QuickTime::Fixed &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult readFixed88(uint index, int32 &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult readFloat(uint index, float &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult readPascalString(uint index, byte *value256);
	QuickTime::ComponentResult readCString(uint index, Common::String &value);
	QuickTime::ComponentResult readRegion(uint index, QuickTime::Region &value);
	QuickTime::ComponentResult readBytes(uint index, Common::Array<byte> &value);

	/**
	 * The bytes that the original makes of a string parameter: the data of the atom, or the text of
	 * what the parameter holds, with 0 at its end. The data of QuickTime 4.1.2 is not given a 0 that it
	 * lacks.
	 */
	QuickTime::ComponentResult readCStringBytes(uint index, Common::Array<byte> &handle);

	/** A matrix (the rules may be null); an expression cannot give one. */
	QuickTime::ComponentResult readMatrix(uint index, QuickTime::Matrix &value, const WiredMatrixRules *rules);

	/** A graphics mode with its opcolor. */
	QuickTime::ComponentResult readGraphicsMode(uint index, GraphicsMode &value, const WiredGraphicsModeRules *rules);

	/** Two numbers of 16 bits: the vertical and then the horizontal one, as a QuickDraw point is stored. */
	QuickTime::ComponentResult readPoint(uint index, Common::Point &value, const WiredPointRules *rules);

	/**
	 * The atom that the parameter holds, copied with what is inside it into a container of its own as
	 * the only child of its root (a parameter that holds no atom gives a copy of the whole container).
	 */
	QuickTime::ComponentResult readAtom(uint index, QuickTime::AtomContainer &value);

	/** An event record: 16 bytes in QuickTime 4.1.2 and before, 32 in 5.02. */
	QuickTime::ComponentResult readEvent(uint index, WiredEvent &value);

	/** Five numbers of 32 bits (QuickTime 4.1.2 and later). */
	QuickTime::ComponentResult readFiveLongs(uint index, uint32 value[5]);

private:
	WiredContext &_context;
	WiredActionList _actions;
	WiredAtom _action;

	struct Parameter;
	QuickTime::ComponentResult prepare(uint index, int32 flagsMask, int valueType, Parameter &parameter);
	QuickTime::ComponentResult readInteger32(uint index, int valueType, int32 &value, const WiredNumberRules *rules);
	QuickTime::ComponentResult variableText(WiredAtom variableAtom, Common::String &text);
	QuickTime::ComponentResult plainText(const Parameter &parameter, Common::String &text);
};

} // End of namespace QuickTimeModern

#endif
