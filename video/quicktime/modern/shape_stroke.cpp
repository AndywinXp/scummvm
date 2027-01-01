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

#include "video/quicktime/modern/shape_stroke.h"

#include "common/util.h"

#include "video/quicktime/modern/smpte_wipes.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace SmpteWipes;

namespace ShapeStroke {

namespace {

// The arithmetic of the pen code wraps around at 32 bits
int32 add(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

int32 sub(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

int32 midpoint(int32 first, int32 second) {
	return (first >> 1) + (int32)(first & second & 1) + (second >> 1);
}

// The length of a vector
uint32 lengthOf(int32 x, int32 y) {
	if (x == 0)
		return y < 0 ? 0u - (uint32)y : (uint32)y;

	if (y == 0)
		return x < 0 ? 0u - (uint32)x : (uint32)x;

	return compSquareRoot((uint64)((int64)x * x + (int64)y * y));
}

// The flags of a contour are words with the flag of the first point in the top bit. The original keeps them in memory in big endian
// order, but reverses a contour and joins two of them with code that reads and writes the words in the order of the machine, so on
// a little endian machine the flags of the points end up in other places than the points: a flag that is in bit m of its word
// (counted from the top) is moved as if it were in bit m ^ 24. The functions do what the original does to the words, including what
// it leaves in the bits that no flag uses.
uint32 swapBytes(uint32 value) {
	return ((value & 0xFFu) << 24) | ((value & 0xFF00u) << 8) | ((value >> 8) & 0xFF00u) | (value >> 24);
}

uint32 reverseBits(uint32 value) {
	uint32 result = 0;
	for (int i = 0; i < 32; i++) {
		if (value & (1u << i))
			result |= 0x80000000u >> i;
	}

	return result;
}

bool flagOfWords(const Common::Array<uint32> &words, uint index) {
	return index / 32 < words.size() && ((words[index / 32] >> (31 - index % 32)) & 1) != 0;
}

// The words of the flags of a contour of @p count points after the contour is reversed
void reverseFlagWords(Common::Array<uint32> &words, int count) {
	if (count < 2)
		return;

	const int wordCount = (int)words.size();
	for (int w = 0; w < wordCount; w++)
		words[w] = swapBytes(words[w]);

	const int unusedBits = -count & 0x1F;
	if (unusedBits) {
		const uint32 lowMask = (1u << unusedBits) - 1u;
		for (int w = wordCount - 1; w >= 1; w--)
			words[w] = (~lowMask & words[w]) | (lowMask & words[w - 1]);

		words[0] &= ~lowMask;
		for (int w = 0; w < wordCount; w++)
			words[w] = (words[w] >> unusedBits) | (words[w] << (32 - unusedBits));
	}

	// The words in the opposite order, each with its bits turned around
	for (int front = 0, back = wordCount - 1; front <= back; front++, back--) {
		const uint32 first = reverseBits(words[front]);
		const uint32 last = reverseBits(words[back]);
		words[front] = last;
		words[back] = first;
	}

	for (int w = 0; w < wordCount; w++)
		words[w] = swapBytes(words[w]);
}

// A contour as points, each with a flag that says that it is off the curve
struct Contour {
	Common::Array<int32> x;
	Common::Array<int32> y;
	Common::Array<bool> off;

	uint size() const { return x.size(); }
	void push(int32 px, int32 py, bool isOff) {
		x.push_back(px);
		y.push_back(py);
		off.push_back(isOff);
	}

	void reverse() {
		for (uint i = 0, j = size(); i + 1 < j; i++, j--) {
			SWAP(x[i], x[j - 1]);
			SWAP(y[i], y[j - 1]);
		}
	}
};

// The points that a join adds to one side of the outline, and the kind of join that was made
struct JoinPoints {
	int32 x[4], y[4];
	uint count;
	int16 kind;

	JoinPoints() : count(0), kind(0) {}
	void add(int32 px, int32 py) {
		x[count] = px;
		y[count] = py;
		count++;
	}
};

// One side of the outline of the pen. The points of the joins are written first and then taken in one by one; when a point that is off
// the curve comes after one that is on the curve and one that is off, and the one on the curve lies close to the middle of the other two,
// it is dropped and the points that follow move down. The flag words are kept the way the original stores them (the bytes of each word
// in the order of the pen code), and the drop sets its flag with the order of the machine, so that flag can land on another point.
class SideBuilder {
public:
	// The pen code reads the points back from the words that it wrote, whose bytes are in the other order
	static int32 stored(int32 value) { return (int32)swapBytes((uint32)value); }

	Contour contour;
	Common::Array<uint32> words;

	SideBuilder() : _count(0), _flagMask(0), _flagWord(-1), _pending(0) {}

	void write(const JoinPoints &join) {
		const uint needed = _count + 8;
		while (_x.size() < needed) {
			_x.push_back(0);
			_y.push_back(0);
		}

		for (uint i = 0; i < join.count; i++) {
			_x[_count + i] = join.x[i];
			_y[_count + i] = join.y[i];
		}
	}

	void commit(bool isOff, int32 tolerance) {
		const uint slot = _count;
		if (isOff && (_pending & 3) == 2) {
			const int32 deltaX = sub(stored(_x[slot - 1]), midpoint(stored(_x[slot - 2]), stored(_x[slot])));
			const int32 deltaY = sub(stored(_y[slot - 1]), midpoint(stored(_y[slot - 2]), stored(_y[slot])));
			if ((deltaX < 0 ? -deltaX : deltaX) <= tolerance && (deltaY < 0 ? -deltaY : deltaY) <= tolerance) {
				_x[slot - 1] = _x[slot];
				_y[slot - 1] = _y[slot];
				_x[slot] = _x[slot + 1];
				_y[slot] = _y[slot + 1];
				_x[slot + 1] = _x[slot + 2];
				_y[slot + 1] = _y[slot + 2];
				_flags[_flagWord] |= _flagMask;
				_pending |= 1;
				return;
			}
		}

		_count++;
		uint32 mask = _flagMask >> 1;
		_flagMask = mask;
		if (!mask) {
			_flagWord++;
			_flagMask = 0x80000000u;
			if ((uint)_flagWord >= _flags.size())
				_flags.push_back(0);

			_flags[_flagWord] = 0;
		}

		_pending *= 2;
		if (isOff) {
			_flags[_flagWord] = swapBytes(_flagMask | swapBytes(_flags[_flagWord]));
			_pending |= 1;
		}
	}

	void finish() {
		words.resize((_count + 31) / 32);
		for (uint w = 0; w < words.size(); w++)
			words[w] = swapBytes(_flags[w]);

		for (uint i = 0; i < _count; i++)
			contour.push(_x[i], _y[i], flagOfWords(words, i));
	}

private:
	uint _count;
	uint32 _flagMask;
	int _flagWord;
	int _pending;
	Common::Array<int32> _x;
	Common::Array<int32> _y;
	Common::Array<uint32> _flags;
};

// The point of the pen and the segments before and after it: where it is, the lengths and the unit directions (2.30 numbers) of the segment
// that ends there and of the one that starts there
struct PenState {
	int32 x, y;
	int32 halfWidth;
	int32 miterLimit;
	int32 previousLength;
	int32 previousDirX, previousDirY;
	int32 length;
	int32 dirX, dirY;

	PenState() : x(0), y(0), halfWidth(0), miterLimit(0), previousLength(0), previousDirX(0), previousDirY(0), length(0), dirX(0), dirY(0) {}
};

// A quadratic curve that is cut in pieces, with the measures that tell when it is flat enough
struct Curve {
	int32 p0[2], p1[2], p2[2];
	int32 startLength;
	int32 chordLength;
	int32 curvature;
	int32 tolerance;
};

struct Segment {
	int32 p0[2], p1[2], p2[2];
	bool curve;
};

// The segments of a contour: lines, and curves with one control point; the points off the curve in a row have an implied point between them
class SegmentWalker {
public:
	SegmentWalker(const Contour &contour, bool closed) : _contour(contour), _closed(closed), _next(0), _lastOff(false), _secondOff(false),
			_finished(contour.size() < 2) {
		_p0[0] = _p0[1] = _p1[0] = _p1[1] = _p2[0] = _p2[1] = 0;
		_start[0] = _start[1] = 0;
		const uint n = contour.size();
		if (n < 2)
			return;

		_lastOff = contour.off[n - 1];
		if (!contour.off[0]) {
			_p0[0] = contour.x[0];
			_p0[1] = contour.y[0];
			_next = 1;
		} else {
			_p0[0] = contour.x[n - 1];
			_p0[1] = contour.y[n - 1];
			if (!_lastOff) {
				_lastOff = true;
			} else {
				_p0[0] = midpoint(contour.x[n - 1], contour.x[0]);
				_p0[1] = midpoint(contour.y[n - 1], contour.y[0]);
			}
		}

		_start[0] = _p1[0] = _p0[0];
		_start[1] = _p1[1] = _p0[1];
	}

	bool next(Segment &segment) {
		if (_finished)
			return false;

		const uint n = _contour.size();
		if (_next < n) {
			const int32 *from = _secondOff ? _p2 : _p1;
			_p0[0] = from[0];
			_p0[1] = from[1];
			_p1[0] = _contour.x[_next];
			_p1[1] = _contour.y[_next];
			_secondOff = _contour.off[_next];
			_next++;

			if (_secondOff) {
				if (_next < n) {
					_p2[0] = _contour.x[_next];
					_p2[1] = _contour.y[_next];
					if (!_contour.off[_next]) {
						_next++;
					} else {
						_p2[0] = midpoint(_p2[0], _p1[0]);
						_p2[1] = midpoint(_p2[1], _p1[1]);
					}
				} else {
					_p2[0] = _start[0];
					_p2[1] = _start[1];
				}
			}

			fill(segment);
			return true;
		}

		_finished = true;
		if (_lastOff || !_closed)
			return false;

		const int32 *from = _secondOff ? _p2 : _p1;
		_p0[0] = from[0];
		_p0[1] = from[1];
		_p1[0] = _start[0];
		_p1[1] = _start[1];
		_secondOff = false;
		fill(segment);
		return true;
	}

private:
	const Contour &_contour;
	bool _closed;
	uint _next;
	bool _lastOff;
	bool _secondOff;
	bool _finished;
	int32 _p0[2], _p1[2], _p2[2], _start[2];

	void fill(Segment &segment) const {
		memcpy(segment.p0, _p0, sizeof(_p0));
		memcpy(segment.p1, _p1, sizeof(_p1));
		memcpy(segment.p2, _p2, sizeof(_p2));
		segment.curve = _secondOff;
	}
};

class Stroker {
public:
	Stroker(int32 halfWidth, int32 miterLimit, bool roundJoins) : _roundJoins(roundJoins), _left(nullptr), _right(nullptr) {
		_state.halfWidth = halfWidth;
		_state.miterLimit = miterLimit;
		_tolerance = add(halfWidth < 0 ? -halfWidth : halfWidth, 4) >> 3;
	}

	void run(const Contour &contour, bool closed, SideBuilder *left, SideBuilder *right);

private:
	PenState _state;
	int32 _tolerance;
	bool _roundJoins;
	SideBuilder *_left;
	SideBuilder *_right;

	void addLine(const int32 *start, const int32 *end);
	void addCurve(const int32 *p0, const int32 *p1, const int32 *p2);
	void flattenCurve(Curve &curve);
	static void splitCurve(Curve &curve, Curve &half);
	void emitJoin(int16 joinKind);
	void computeJoin(int16 joinKind, JoinPoints &left, JoinPoints &right) const;
};

// The points that a join adds to the two sides of the outline where two segments meet at the point of the pen
void Stroker::computeJoin(int16 joinKind, JoinPoints &left, JoinPoints &right) const {
	const PenState &s = _state;
	const bool sharp = !s.previousLength || (s.length && (!s.dirX || !s.dirY));
	const int32 shortest = s.previousLength > s.length ? s.length : s.previousLength;
	int32 dot, cross;

	if (shortest) {
		dot = add(fractMultiply(s.previousDirX, s.dirX), fractMultiply(s.previousDirY, s.dirY));
		cross = sub(fractMultiply(s.dirX, s.previousDirY), fractMultiply(s.previousDirX, s.dirY));
	} else {
		dot = 0x40000000;
		cross = 0;
	}

	int32 miterOffset = 0;
	int32 roundOffset = 0;
	if (dot < 0x40000000) {
		if (dot <= -1073741824 || (dot < 0 && cross >= -32768 && cross <= 0x8000)) {
			miterOffset = 0x7FFFFFFF;
			roundOffset = s.halfWidth < 0 ? -s.halfWidth : s.halfWidth;
		} else {
			const int32 onePlusCosine = add(dot, 0x40000000);
			miterOffset = multiplyDivide(s.halfWidth, cross, onePlusCosine);
			if (joinKind == 2) {
				const int32 halfCosine = onePlusCosine >> 1;
				const int32 halfSine = cross >> 1;
				const int32 hypotenuse = (int32)lengthOf(halfCosine, halfSine);
				roundOffset = multiplyDivide(s.halfWidth, halfSine, add(halfCosine, hypotenuse));
			}
		}
	}

	// The sides of the two segments, a half width to the left, and the way that the corner goes along them
	const int32 previousSideX = -fractMultiply(s.halfWidth, s.previousDirY);
	const int32 previousSideY = fractMultiply(s.halfWidth, s.previousDirX);
	const int32 currentSideX = -fractMultiply(s.halfWidth, s.dirY);
	const int32 currentSideY = fractMultiply(s.halfWidth, s.dirX);

	if (_left) {
		int32 along = 0;
		left.kind = joinKind;
		if (joinKind == 2) {
			if (miterOffset <= 0)
				left.kind = 1;
			else
				along = roundOffset;
		}

		if (left.kind == 1) {
			if (miterOffset <= s.miterLimit) {
				if (miterOffset >= -shortest)
					left.kind = 0;
				else
					along = -shortest;
			} else {
				along = s.miterLimit;
			}
		}

		if (left.kind == 0)
			along = miterOffset;

		if (left.kind == 2)
			left.add(add(s.x, previousSideX), add(s.y, previousSideY));

		if (left.kind || !sharp) {
			left.add(add(add(previousSideX, s.x), fractMultiply(along, s.previousDirX)), add(add(previousSideY, s.y), fractMultiply(along, s.previousDirY)));
		} else {
			left.add(add(add(-fractMultiply(miterOffset, s.dirX), currentSideX), s.x), add(add(-fractMultiply(miterOffset, s.dirY), currentSideY), s.y));
		}

		if (left.kind) {
			left.add(add(add(-fractMultiply(along, s.dirX), currentSideX), s.x), sub(add(currentSideY, s.y), fractMultiply(along, s.dirY)));
			if (left.kind == 2)
				left.add(add(s.x, currentSideX), add(s.y, currentSideY));
		}
	}

	if (_right) {
		int32 along = miterOffset;
		right.kind = joinKind;
		if (joinKind == 2) {
			if (miterOffset >= 0)
				right.kind = 1;
			else
				along = roundOffset;
		}

		if (right.kind == 1) {
			if (miterOffset >= -s.miterLimit) {
				if (shortest >= miterOffset)
					right.kind = 0;
				else
					along = shortest;
			} else {
				along = -s.miterLimit;
			}
		}

		if (right.kind == 0)
			along = miterOffset;

		if (right.kind == 2)
			right.add(sub(s.x, previousSideX), sub(s.y, previousSideY));

		if (right.kind || !sharp) {
			right.add(sub(sub(s.x, previousSideX), fractMultiply(along, s.previousDirX)), sub(sub(s.y, previousSideY), fractMultiply(along, s.previousDirY)));
		} else {
			right.add(sub(sub(s.x, currentSideX), -fractMultiply(miterOffset, s.dirX)), sub(sub(s.y, currentSideY), -fractMultiply(miterOffset, s.dirY)));
		}

		if (right.kind) {
			right.add(sub(sub(s.x, currentSideX), -fractMultiply(along, s.dirX)), add(sub(s.y, currentSideY), fractMultiply(along, s.dirY)));
			if (right.kind == 2)
				right.add(sub(s.x, currentSideX), sub(s.y, currentSideY));
		}
	}
}

void Stroker::emitJoin(int16 joinKind) {
	JoinPoints left, right;
	computeJoin(joinKind, left, right);

	SideBuilder *builders[2] = {_left, _right};
	const JoinPoints *joins[2] = {&left, &right};
	for (int side = 0; side < 2; side++) {
		if (!builders[side])
			continue;

		const JoinPoints &join = *joins[side];
		builders[side]->write(join);
		builders[side]->commit(joinKind == 0, _tolerance);
		if (join.kind > 0) {
			builders[side]->commit(join.kind == 2, _tolerance);
			if (join.kind == 2) {
				builders[side]->commit(true, _tolerance);
				builders[side]->commit(false, _tolerance);
			}
		}
	}
}

void Stroker::addLine(const int32 *start, const int32 *end) {
	PenState &s = _state;
	s.x = start[0];
	s.y = start[1];
	s.previousLength = s.length;
	s.previousDirX = s.dirX;
	s.previousDirY = s.dirY;
	s.dirX = sub(end[0], start[0]);
	s.dirY = sub(end[1], start[1]);
	const uint32 length = lengthOf(s.dirX, s.dirY);
	s.length = (int32)length;
	if (length) {
		s.dirX = fractDivide(s.dirX, (int32)length);
		s.dirY = fractDivide(s.dirY, s.length);
	}

	emitJoin(_roundJoins ? 2 : 1);
}

void Stroker::addCurve(const int32 *p0, const int32 *p1, const int32 *p2) {
	PenState &s = _state;
	const int32 savedMiterLimit = s.miterLimit;
	s.miterLimit = s.halfWidth < 0 ? -s.halfWidth : s.halfWidth;

	Curve curve;
	memcpy(curve.p0, p0, sizeof(curve.p0));
	memcpy(curve.p1, p1, sizeof(curve.p1));
	memcpy(curve.p2, p2, sizeof(curve.p2));
	const int32 secondX = sub(p2[0], p1[0]);
	const int32 secondY = sub(p2[1], p1[1]);
	const int32 firstX = sub(p1[0], p0[0]);
	const int32 firstY = sub(p1[1], p0[1]);
	curve.startLength = s.length;
	const uint32 chord = lengthOf(secondX, secondY);
	curve.chordLength = (int32)chord;
	curve.curvature = (int32)lengthOf(sub(secondX, firstX), sub(secondY, firstY));
	curve.tolerance = 4096;
	flattenCurve(curve);

	s.length = (int32)chord;
	if (chord) {
		s.dirX = fractDivide(secondX, (int32)chord);
		s.dirY = fractDivide(secondY, (int32)chord);
	}

	s.miterLimit = savedMiterLimit;
}

// Cut a curve in halves until the pieces are flat enough, adding what each makes to the sides of the outline
void Stroker::flattenCurve(Curve &curve) {
	PenState &s = _state;
	int32 span = add(curve.chordLength, curve.startLength);
	bool flat = curve.tolerance >= span;
	bool small = (span >> 2) < curve.curvature;

	for (; !flat; small = (span >> 2) < curve.curvature) {
		if (!small)
			break;

		Curve half;
		splitCurve(curve, half);
		flattenCurve(half);
		const bool savedRound = _roundJoins;
		_roundJoins = false;
		addLine(curve.p0, curve.p1);
		_roundJoins = savedRound;
		span = add(curve.chordLength, curve.startLength);
		flat = curve.tolerance >= span;
	}

	s.x = curve.p1[0];
	s.y = curve.p1[1];
	s.previousLength = s.length;
	s.previousDirX = s.dirX;
	s.previousDirY = s.dirY;
	s.dirX = sub(curve.p2[0], curve.p1[0]);
	s.dirY = sub(curve.p2[1], curve.p1[1]);
	s.length = curve.chordLength;
	if (curve.chordLength) {
		s.dirX = fractDivide(s.dirX, curve.chordLength);
		s.dirY = fractDivide(s.dirY, s.length);
	}

	emitJoin(flat ? 2 : 0);
}

// The curve becomes its second half and @p half the first
void Stroker::splitCurve(Curve &curve, Curve &half) {
	const uint32 chord = lengthOf(sub(curve.p2[0], curve.p0[0]), sub(curve.p2[1], curve.p0[1]));

	half.p0[0] = curve.p0[0];
	half.p0[1] = curve.p0[1];
	half.p1[0] = midpoint(curve.p0[0], curve.p1[0]);
	half.p1[1] = midpoint(curve.p0[1], curve.p1[1]);
	curve.p1[0] = midpoint(curve.p1[0], curve.p2[0]);
	curve.p1[1] = midpoint(curve.p1[1], curve.p2[1]);
	half.p2[0] = add(midpoint(sub(half.p1[0], 1), curve.p1[0]), 1);
	half.p2[1] = add(midpoint(sub(half.p1[1], 1), curve.p1[1]), 1);
	int32 tolerance = (int32)(chord + 2u) >> 2;
	curve.p0[0] = half.p2[0];
	curve.p0[1] = half.p2[1];
	half.startLength = curve.startLength >> 1;
	curve.startLength = tolerance;
	half.chordLength = tolerance;
	curve.chordLength >>= 1;
	tolerance = (curve.curvature + 2) >> 2;
	curve.curvature = tolerance;
	half.curvature = tolerance;
	half.tolerance = curve.tolerance;
}

void Stroker::run(const Contour &contour, bool closed, SideBuilder *left, SideBuilder *right) {
	_left = left;
	_right = right;
	if (contour.size() < 2)
		return;

	PenState &s = _state;
	SegmentWalker walker(contour, closed);
	Segment segment;
	bool started = false;
	uint32 firstLength = 0;
	int32 firstX = 0, firstY = 0, firstDirX = 0, firstDirY = 0;
	int32 lastEnd[2] = {0, 0};

	while (walker.next(segment)) {
		if (started) {
			addLine(segment.p0, segment.p1);
			if (segment.curve)
				addCurve(segment.p0, segment.p1, segment.p2);
		} else {
			if (closed) {
				s.dirX = sub(segment.p1[0], segment.p0[0]);
				s.dirY = sub(segment.p1[1], segment.p0[1]);
				const uint32 length = lengthOf(s.dirX, s.dirY);
				s.length = (int32)length;
				if (length) {
					s.dirX = fractDivide(s.dirX, (int32)length);
					s.dirY = fractDivide(s.dirY, s.length);
				}

				firstLength = (uint32)s.length;
				firstDirX = s.dirX;
				firstDirY = s.dirY;
				firstX = segment.p0[0];
				firstY = segment.p0[1];
			} else {
				s.length = 0;
				addLine(segment.p0, segment.p1);
			}

			if (segment.curve)
				addCurve(segment.p0, segment.p1, segment.p2);

			started = true;
		}

		const int32 *end = segment.curve ? segment.p2 : segment.p1;
		lastEnd[0] = end[0];
		lastEnd[1] = end[1];
	}

	if (closed) {
		s.x = firstX;
		s.y = firstY;
		s.previousLength = s.length;
		s.previousDirX = s.dirX;
		s.previousDirY = s.dirY;
		s.length = (int32)firstLength;
		s.dirX = firstDirX;
		s.dirY = firstDirY;
		emitJoin(_roundJoins ? 2 : 1);
	} else {
		s.x = lastEnd[0];
		s.y = lastEnd[1];
		s.previousLength = s.length;
		s.previousDirX = s.dirX;
		s.length = 0;
		s.previousDirY = s.dirY;
		emitJoin(1);
	}
}

void appendContour(Common::Array<int32> &outline, const Contour &contour) {
	const uint n = contour.size();
	if (n == 0)
		return;

	outline.push_back((int32)n);
	const uint flagWords = (n + 31) / 32;
	const uint flagStart = outline.size();
	for (uint i = 0; i < flagWords; i++)
		outline.push_back(0);

	for (uint i = 0; i < n; i++) {
		if (contour.off[i])
			outline[flagStart + i / 32] |= (int32)(0x80000000u >> (i % 32));
	}

	for (uint i = 0; i < n; i++) {
		outline.push_back(contour.x[i]);
		outline.push_back(contour.y[i]);
	}

	outline[0]++;
}

} // End of anonymous namespace

bool strokePath(const int32 *path, uint32 words, bool closed, Fixed penWidth, Common::Array<int32> &outline) {
	return strokePath(path, words, closed, penWidth, 0x10000, false, outline);
}

bool strokePath(const int32 *path, uint32 words, bool closed, Fixed penWidth, Fixed miterLimit, bool roundJoins, Common::Array<int32> &outline) {
	outline.clear();
	outline.push_back(0);
	if (words < 1)
		return false;

	// A corner is mitred up to the limit times the width of the pen, a number that does not fit is the largest one
	const int32 halfWidth = penWidth >> 1;
	const int64 limited = ((int64)miterLimit * penWidth + 0x8000) >> 16;
	int32 limitedWidth = limited < -0x80000000LL || limited > 0x7FFFFFFFLL ? 0x7FFFFFFF : (int32)limited;
	if (limitedWidth < 0)
		limitedWidth = (int32)(0u - (uint32)limitedWidth);

	uint32 offset = 1;
	for (int32 c = 0; c < path[0]; c++) {
		if (offset >= words)
			break;

		const int32 count = path[offset++];
		if (count < 0)
			break;

		const uint32 flagWords = ((uint32)count + 31) / 32;
		if (offset + flagWords + (uint32)count * 2 > words)
			break;

		const int32 *flags = path + offset;
		offset += flagWords;

		Contour contour;
		for (int32 i = 0; i < count; i++) {
			contour.push(path[offset], path[offset + 1], (((uint32)flags[i / 32]) & (0x80000000u >> (i % 32))) != 0);
			offset += 2;
		}

		if (count < 2)
			continue;

		Stroker stroker(halfWidth, limitedWidth, roundJoins);
		SideBuilder left;
		SideBuilder right;
		stroker.run(contour, closed, &left, closed && count == 2 ? nullptr : &right);
		left.finish();
		right.finish();

		// What the original does to the flags of the left side when it reverses it and puts the right side after it
		Common::Array<uint32> leftWords = left.words;
		const uint leftCount = left.contour.size();
		reverseFlagWords(leftWords, (int)leftCount);
		left.contour.reverse();

		if (closed) {
			for (uint i = 0; i < leftCount; i++)
				left.contour.off[i] = flagOfWords(leftWords, i);

			appendContour(outline, left.contour);
			appendContour(outline, right.contour);
		} else {
			// The words that the joined contour needs more than the left side has hold what the points that are moved up leave behind
			const uint rightCount = right.contour.size();
			const uint total = leftCount + rightCount;
			Common::Array<uint32> joinedWords = leftWords;
			for (uint w = joinedWords.size(); w < (total + 31) / 32; w++) {
				const uint item = w - leftWords.size();
				const Common::Array<int32> &source = item % 2 == 0 ? left.contour.x : left.contour.y;
				joinedWords.push_back(item / 2 < leftCount ? (uint32)source[item / 2] : 0u);
			}

			// The flags of the right side are copied in as bits of the words in the order of the machine
			Common::Array<uint32> rightWords = right.words;
			for (uint w = 0; w < joinedWords.size(); w++)
				joinedWords[w] = swapBytes(joinedWords[w]);

			for (uint w = 0; w < rightWords.size(); w++)
				rightWords[w] = swapBytes(rightWords[w]);

			for (uint i = 0; i < rightCount; i++) {
				const uint to = leftCount + i;
				const uint32 bit = 0x80000000u >> (to % 32);
				if ((rightWords[i / 32] >> (31 - i % 32)) & 1)
					joinedWords[to / 32] |= bit;
				else
					joinedWords[to / 32] &= ~bit;
			}

			for (uint w = 0; w < joinedWords.size(); w++)
				joinedWords[w] = swapBytes(joinedWords[w]);

			Contour joined = left.contour;
			for (uint i = 0; i < rightCount; i++)
				joined.push(right.contour.x[i], right.contour.y[i], false);

			for (uint i = 0; i < total; i++)
				joined.off[i] = flagOfWords(joinedWords, i);

			appendContour(outline, joined);
		}
	}

	return outline[0] != 0;
}

} // End of namespace ShapeStroke

} // End of namespace QuickTimeModern
