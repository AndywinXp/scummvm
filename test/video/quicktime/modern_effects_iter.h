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

#include <cxxtest/TestSuite.h>

#include "common/array.h"

#include "video/quicktime/modern/shape_raster.h"

namespace QuickTimeModernEffectsIterTest {

struct It {
	int32 px[200], py[200];
	uint32 fw[8];
	int count;
	int pointIdx, pointsLeft, flagWordIdx, flagBitsLeft;
	int32 flagBits;
	bool finished, secondOff, lastOff, closed, endSynth, contourStartSynth, startSynth;
	int32 p0[2], p1[2], p2[2], cs[2];

	static int32 mid(int32 a, int32 b) { return (a >> 1) + (int32)(a & b & 1) + (b >> 1); }

	void init() {
		pointsLeft = count; finished = count < 2; secondOff = false; endSynth = false; startSynth = false; lastOff = false; closed = true;
		if (count >= 2) {
			flagWordIdx = 1;
			int32 first = (int32)fw[0];
			flagBits = first;
			uint32 last;
			uint32 shift;
			if (count > 32) { flagBitsLeft = 32; last = fw[(count + 31) / 32 - 1]; shift = (count - 1) & 31; } else { last = fw[0]; shift = count - 1; flagBitsLeft = count; }
			lastOff = ((last << shift) & 0x80000000u) != 0;
			if (first >= 0) {
				--flagBitsLeft; flagBits = (int32)((uint32)first * 2u);
				p0[0] = px[0]; p0[1] = py[0]; pointsLeft = count - 1; pointIdx = 1;
			} else {
				int32 lx = px[count - 1], ly = py[count - 1];
				p0[0] = lx; p0[1] = ly; pointIdx = 0;
				if (!lastOff) lastOff = true;
				else { p0[0] = mid(lx, px[0]); p0[1] = mid(ly, py[0]); endSynth = true; }
			}
			contourStartSynth = endSynth;
			p1[0] = p0[0]; p1[1] = p0[1]; cs[0] = p0[0]; cs[1] = p0[1];
		}
	}

	bool next() {
		int remaining = pointsLeft;
		if (finished) return false;
		if (remaining) {
			const int32 *from = secondOff ? p2 : p1;
			p0[0] = from[0]; p0[1] = from[1];
			int32 nextX = px[pointIdx];
			p1[0] = nextX; p1[1] = py[pointIdx];
			pointsLeft = remaining - 1; pointIdx++;
			int32 flags = flagBits;
			int left = flagBitsLeft;
			startSynth = endSynth; endSynth = false;
			bool off = flags < 0;
			--left;
			secondOff = off;
			flagBitsLeft = left;
			if (left) flagBits = (int32)((uint32)flags * 2u);
			else { flagBits = (int32)fw[flagWordIdx]; ++flagWordIdx; flagBitsLeft = (remaining - 1 > 32) ? 32 : remaining - 1; }
			if (off) {
				if (remaining - 1) {
					int32 fx = px[pointIdx];
					p2[0] = fx; p2[1] = py[pointIdx];
					int32 nextFlags = flagBits;
					if (nextFlags >= 0) {
						int afterNext = remaining - 2;
						pointsLeft = afterNext;
						left = flagBitsLeft - 1;
						pointIdx++;
						flagBitsLeft = left;
						if (left) { flagBits = (int32)((uint32)nextFlags * 2u); return true; }
						flagBits = (int32)fw[flagWordIdx]; ++flagWordIdx;
						flagBitsLeft = afterNext > 32 ? 32 : afterNext;
						return true;
					}
					p2[0] = mid(fx, nextX); p2[1] = mid(p2[1], p1[1]); endSynth = true;
					return true;
				}
				p2[0] = cs[0]; p2[1] = cs[1]; endSynth = contourStartSynth;
			}
			return true;
		}
		finished = true;
		if (lastOff || !closed) return false;
		const int32 *from = secondOff ? p2 : p1;
		p0[0] = from[0]; p0[1] = from[1];
		p1[0] = cs[0]; p1[1] = cs[1];
		startSynth = false; endSynth = false; secondOff = false;
		return true;
	}
};

}

// The contours of a path are walked as the original walks them: one segment at a time, the words of flags a word after the other.
// The test has a copy of the original walk, and compares the segments of both for contours of up to 72 points with any flags.
class QuickTimeModernEffectsIterTestSuite : public CxxTest::TestSuite {
public:
	void test_walker_equals_iterator() {
		uint32 seed = 12345;
		int bad = 0;
		for (int trial = 0; trial < 3000; trial++) {
			seed = seed * 1103515245u + 12345u;
			const int count = 3 + (seed >> 16) % 70;
			QuickTimeModernEffectsIterTest::It it;
			QuickTimeModern::PathContour contour;
			it.count = count;
			for (int w = 0; w < 8; w++) it.fw[w] = 0;
			for (int i = 0; i < count; i++) {
				seed = seed * 1103515245u + 12345u;
				const bool off = ((seed >> 16) % 100) < 40;
				contour.x.push_back(i * 7 + 3);
				contour.y.push_back(i * 5 + (int)((seed >> 8) & 15));
				contour.off.push_back(off);
				it.px[i] = contour.x[i]; it.py[i] = contour.y[i];
				if (off) it.fw[i / 32] |= 0x80000000u >> (i % 32);
			}

			it.init();
			QuickTimeModern::ContourWalker walker(contour);
			QuickTimeModern::PathSegment seg;
			int n = 0;
			for (;;) {
				const bool a = it.next();
				const bool b = walker.next(seg);
				if (a != b) { bad++; break; }
				if (!a) break;
				n++;
				const bool curve = it.secondOff;
				bool same = curve == seg.curve && it.p0[0] == seg.p[0] && it.p0[1] == seg.p[1] && it.p1[0] == seg.p[2] && it.p1[1] == seg.p[3];
				if (curve) same = same && it.p2[0] == seg.p[4] && it.p2[1] == seg.p[5];
				if (!same) { bad++; if (bad < 4) TS_WARN(Common::String::format("trial %d count %d segment %d", trial, count, n).c_str()); break; }
			}
		}
		TS_ASSERT_EQUALS(bad, 0);
	}
};
