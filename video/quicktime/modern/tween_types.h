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

#ifndef VIDEO_QUICKTIME_MODERN_TWEEN_TYPES_H
#define VIDEO_QUICKTIME_MODERN_TWEEN_TYPES_H

#include "common/array.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The kinds of value that a tween makes. The numbers are the tween types of the
 * QuickTime headers; the types after 12 are four character codes, and each is
 * the type of a tweener that keeps data of its own.
 */
enum TweenType : uint32 {
	kTweenShort = 1,                // A 16 bit number.
	kTweenLong = 2,                 // A 32 bit number.
	kTweenFixed = 3,                // A 16.16 number.
	kTweenPoint = 4,                // Two 16 bit numbers.
	kTweenRect = 5,                 // Four 16 bit numbers.
	kTweenRegion = 6,               // A QuickDraw region.
	kTweenMatrix = 7,               // Nine 16.16 numbers.
	kTweenRgbColor = 8,             // Three 16 bit numbers.
	kTweenGraphicsMode = 9,         // A graphics mode and its colour.
	kTweenFloat = 10,               // A 32 bit floating point number.
	kTweenDouble = 11,              // A 64 bit floating point number.
	kTweenFixedPoint = 12,          // Two 16.16 numbers.
	kTweenList = 0x61746F6D,        // 'atom': one of the values of a list, by the percent.
	kTweenSpin = 0x7370696E,        // 'spin': a rotation matrix.
	kTweenMultiMatrix = 0x6D756C6D, // 'mulm': the product of the matrices of other tweens.
	kTweenPolygon = 0x706F6C79,     // 'poly': the matrix that takes a polygon to another one.
	kTweenPathPoint = 0x67786670,   // 'gxfp': the point that moves along a path.
	kTweenPathMatrixTranslationRotation = 0x67786D72, // 'gxmr': the matrix that moves and turns along a path.
	kTweenPathMatrixTranslation = 0x67786D74, // 'gxmt': the matrix that moves along a path.
	kTweenPathMatrixRotation = 0x67787072, // 'gxpr': the matrix that turns along a path.
	kTweenPathXToY = 0x67787879,    // 'gxxy': the y of the path at a given x.
	kTweenPathYToX = 0x67787978     // 'gxyx': the x of the path at a given y.
};

/**
 * What a tween makes: the bytes of one value, in the byte order of the host (the
 * QuickTime handed them to a data procedure the same way).
 */
class TweenOutput {
public:
	TweenOutput() {}

	void clear() { _bytes.clear(); }

	void set(const void *data, uint32 size);

	void setInt16(int16 value) { set(&value, sizeof(value)); }
	void setInt32(int32 value) { set(&value, sizeof(value)); }
	void setFloat(float value) { set(&value, sizeof(value)); }
	void setDouble(double value) { set(&value, sizeof(value)); }

	const byte *data() const { return _bytes.data(); }
	uint32 size() const { return _bytes.size(); }
	bool isEmpty() const { return _bytes.empty(); }

	/** The 32 bit number at the start of the value; 0 when it is shorter. */
	int32 int32Value() const;

private:
	Common::Array<byte> _bytes;
};

/**
 * A kind of value that keeps data of its own: the list, the spin, the product of
 * matrices. It reads the atoms of its tween when it is set up and answers for a
 * percent of the way.
 */
class Tweener {
public:
	virtual ~Tweener() {}

	/**
	 * Read the data of the tween (the Initialize call of a tweener).
	 *
	 * @param container  The atoms of the tween sample; it outlives the tweener.
	 * @param dataAtom   Its 'data' atom: the numbers that describe the motion.
	 * @return kNoErr, or kParamErr for data that is not there or not as long as
	 *         the kind needs
	 */
	virtual QuickTime::ComponentResult initialize(const QuickTime::AtomContainer &container, QuickTime::AtomContainer::Atom tweenAtom,
		QuickTime::AtomContainer::Atom dataAtom) = 0;

	/**
	 * Make the value at a percent of the way.
	 *
	 * @param percent  How far the tween is, a 16.16 number from 0 to 1.
	 */
	virtual QuickTime::ComponentResult doTween(QuickTime::Fixed percent, TweenOutput &output) = 0;
};

/**
 * The value of one of the built-in kinds (kTweenShort to kTweenFixedPoint, but
 * the region) at a percent of the way.
 *
 * @param data     The numbers of the 'data' atom: the value at the start and the
 *                 value at the end, big endian.
 * @param percent  How far the tween is, a 16.16 number.
 * @param output   Receives the value.
 * @return kNoErr, or kParamErr for data that is too short
 */
QuickTime::ComponentResult tweenBuiltinValue(uint32 type, const byte *data, uint32 size, QuickTime::Fixed percent,
	QuickTime::Version version, TweenOutput &output);

/**
 * The tweener of a list: the value that the percent picks out of the values of the
 * 'data' atom, one after the other (the type 'atom').
 */
Tweener *createListTweener();

/**
 * The tweener of a rotation by an angle that grows with the percent (the type
 * 'spin').
 */
Tweener *createSpinTweener();

/**
 * The tweener of a polygon that moves from one place to another (the type 'poly'): its value is
 * the matrix that takes the base polygon to the polygon at that percent.
 */
Tweener *createPolygonTweener(QuickTime::Version version);

/**
 * The tweener of a region (the type 6, as the region is the kind of value): the region of the tween
 * atom moved and scaled from one rectangle to another. Its value is the rectangles that make the
 * region, as a number of them and then the left, top, right and bottom of each, 32 bit numbers.
 */
Tweener *createRegionTweener();

/**
 * The tweener of a path (the types 'gxfp', 'gxmr', 'gxmt', 'gxpr', 'gxxy' and 'gxyx'): a position that moves
 * along a QuickDraw GX path. Its value is a point (two 32 bit numbers), a matrix, or for the
 * last two one 32 bit coordinate of the path.
 */
Tweener *createPathTweener(QuickTime::OSType type, QuickTime::Version version);

/**
 * Turn a matrix by an angle about the origin.
 *
 * @param degrees  The angle, a 16.16 number of degrees.
 */
void rotateMatrixByDegrees(QuickTime::Matrix &matrix, QuickTime::Fixed degrees);

} // End of namespace QuickTimeModern

#endif
