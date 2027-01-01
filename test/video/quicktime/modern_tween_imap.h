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

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_tween_support.h"
#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/gx_path.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/tween_core.h"

// The tweens that make the matrix of a polygon that moves ('poly'), the region of a clip that
// moves and is scaled, and the position, the matrix or the coordinate of a point that moves along
// a path ('gxfp' and the others), against the output of QuickTime, and the arithmetic that they use. The
// references are in the folder that QUICKTIME_IMAP_REFS names (tweens_imap_3.txt, tweens_imap_4.txt
// and tweens_imap_5.txt, and tweens_path_3.txt, tweens_path_4.txt and tweens_path_5.txt for the paths, in the
// format of the other files of tweens: S, C, T, N and R lines); without it only the tests that need
// no data run.

class QuickTimeModernTweenImapTestSuite : public CxxTest::TestSuite {
	typedef QuickTime::AtomContainer Container;
	typedef QuickTimeModern::Tween Tween;
	typedef QuickTimeModern::TweenOutput TweenOutput;

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	static Common::String hexOf(const byte *data, uint size) {
		Common::String text;
		for (uint i = 0; i < size; i++)
			text += Common::String::format("%02x", data[i]);

		return text;
	}

	// The region that a QuickDraw region of the byte order of the host stands for
	static bool regionOf(const byte *bytes, uint size, QuickTime::Region &region) {
		Common::Array<byte> swapped;
		for (uint i = 0; i + 1 < size; i += 2) {
			swapped.push_back(bytes[i + 1]);
			swapped.push_back(bytes[i]);
		}

		return QuickTimeModern::decodeQuickDrawRegion(swapped, region);
	}

	// The region that the tween makes: the rectangles that it is made of, as 32 bit numbers
	static QuickTime::Region regionOfRects(const TweenOutput &output) {
		QuickTime::Region region;
		if (output.size() < sizeof(int32))
			return region;

		int32 count = 0;
		memcpy(&count, output.data(), sizeof(count));
		for (int32 i = 0; i < count && (uint)(i + 1) * 16 + 4 <= output.size(); i++) {
			int32 rect[4];
			memcpy(rect, output.data() + 4 + i * 16, sizeof(rect));
			region.unionRect(Common::Rect(rect[0], rect[1], rect[2], rect[3]));
		}

		return region;
	}

	static bool sameAnswer(const Common::String &name, const TweenOutput &output, int size, const Common::String &bytes) {
		if (size < 0)
			return output.isEmpty();

		if (name.hasPrefix("region_")) {
			// The region is compared by its pixels: QuickTime gives a QuickDraw record
			QuickTime::Region expected;
			const Common::Array<byte> raw = QuickTimeModernTweenTest::hexBytes(bytes);
			regionOf(raw.data(), raw.size(), expected);
			return regionOfRects(output) == expected;
		}

		return (int)output.size() == size && hexOf(output.data(), output.size()) == bytes;
	}

	// QuickTime 3.0 maps a region into a rectangle that is turned inside out to a huge region; the later
	// releases make it empty, which is what the library does
	static bool turnedInsideOut(const Common::String &name, QuickTime::Version version) {
		return name == "region_flip" && version == QuickTime::kVersion3_0;
	}

	void compareFile(const Common::String &path, QuickTime::Version version) {
		const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(path);
		TS_ASSERT(lines.size() > 100);

		Common::String name;
		Container container;
		Common::ScopedPtr<Tween> tween;
		int index = 1;
		int32 maxTime = 0;
		uint failures = 0;
		Common::String failedName;

		for (uint i = 0; i < lines.size(); i++) {
			const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(lines[i]);
			if (fields[0] == "S") {
				name = fields[1];
				tween.reset();
			} else if (fields[0] == "C") {
				const Common::Array<byte> bytes = QuickTimeModernTweenTest::hexBytes(fields[1]);
				TS_ASSERT(container.load(bytes.data(), bytes.size()));
			} else if (fields[0] == "T") {
				index = atoi(fields[1].c_str());
				maxTime = atoi(fields[2].c_str());
			} else if (fields[0] == "N") {
				tween.reset(new Tween(container, version));
				const bool made = tween->init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), index), maxTime) == QuickTime::kNoErr;
				if (made != (atoi(fields[1].c_str()) == 0)) {
					failedName = name;
					if (failures++ < 40)
						TS_FAIL(Common::String::format("%s, release %d: the tween was %s", name.c_str(), (int)version, made ? "made" : "refused").c_str());
				}

				if (!made)
					tween.reset();
			} else if (fields[0] == "R" && tween && !turnedInsideOut(name, version)) {
				TweenOutput output;
				const int time = atoi(fields[1].c_str());
				const int error = atoi(fields[2].c_str());
				const int size = atoi(fields[3].c_str());
				const QuickTime::ComponentResult made = tween->doTween(time, output);
				// One failure is counted for each tween that differs
				if ((made != error || !sameAnswer(name, output, size, fields.size() > 4 ? fields[4] : Common::String())) && name != failedName) {
					failedName = name;
					if (failures++ < 40) {
						TS_FAIL(Common::String::format("%s, release %d, at %d: error %d, %u bytes %s; expected error %d, %d bytes %s", name.c_str(),
							(int)version, time, (int)made, output.size(), hexOf(output.data(), output.size()).c_str(), error, size,
							fields.size() > 4 ? fields[4].c_str() : "").c_str());
					}
				}
			}
		}

		TS_ASSERT_EQUALS(failures, 0u);
	}

public:
	void test_the_polygon_and_region_tweens_are_those_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_REFS");
		if (folder.empty())
			return;

		compareFile(folder + "/tweens_imap_3.txt", QuickTime::kVersion3_0);
		compareFile(folder + "/tweens_imap_4.txt", QuickTime::kVersion4_12);
		compareFile(folder + "/tweens_imap_5.txt", QuickTime::kVersion5_02);
	}

	// The picture that makes the region is drawn by QuickTime into a world that never gets it: the
	// region is empty, and a rectangle without a size is an error
	void test_the_region_tween_of_a_picture_is_the_one_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_REFS");
		if (folder.empty())
			return;

		compareFile(folder + "/tweens_pict_3.txt", QuickTime::kVersion3_0);
		compareFile(folder + "/tweens_pict_4.txt", QuickTime::kVersion4_12);
		compareFile(folder + "/tweens_pict_5.txt", QuickTime::kVersion5_02);
	}

	void test_the_path_tweens_are_those_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_REFS");
		if (folder.empty())
			return;

		compareFile(folder + "/tweens_path_3.txt", QuickTime::kVersion3_0);
		compareFile(folder + "/tweens_path_4.txt", QuickTime::kVersion4_12);
		compareFile(folder + "/tweens_path_5.txt", QuickTime::kVersion5_02);
	}

	// A path of one contour of two points on the curve is a line
	static void makeLinePath(QuickTime::GxPath &path, int32 x0, int32 y0, int32 x1, int32 y1) {
		byte bytes[32];
		const uint32 words[8] = {1, 2, 0, (uint32)x0, (uint32)y0, (uint32)x1, (uint32)y1, 0};
		for (uint i = 0; i < 7; i++)
			WRITE_BE_UINT32(bytes + 4 * i, words[i]);

		path.load(bytes, 28);
	}

	void test_the_length_and_the_points_of_a_line_path() {
		QuickTime::GxPath path(QuickTime::kVersion4_12);
		makeLinePath(path, 0, 0, 30 << 16, 40 << 16);
		TS_ASSERT_EQUALS(path.pointCount(), 2u);
		TS_ASSERT_EQUALS(path.length(), 50 << 16);

		QuickTime::Fixed point[2];
		QuickTime::Fixed tangent[2];
		TS_ASSERT(path.pointAtLength(25 << 16, point, tangent));
		TS_ASSERT_EQUALS(point[0], 15 << 16);
		TS_ASSERT_EQUALS(point[1], 20 << 16);
		TS_ASSERT_EQUALS(tangent[0], 0x9999);
		TS_ASSERT_EQUALS(tangent[1], 0xCCCD);

		// Past the end there is no point, and the y at an x is found along the line (the slope is a
		// 16.16 number, so the answer is a few units of the lowest bit short)
		TS_ASSERT(!path.pointAtLength(51 << 16, point, tangent));
		TS_ASSERT_DELTA((int32)path.findCoordinate(15 << 16, true), 20 << 16, 8);
		TS_ASSERT_EQUALS(path.findCoordinate(31 << 16, true), 0x80000000u);
	}

	// The roots of the lengths: a vector along an axis has the magnitude of the other component, the
	// root of the sum of the squares is rounded to the nearest whole number
	void test_the_length_of_a_vector() {
		TS_ASSERT_EQUALS(QuickTime::hypotenuse(0, -5), 5u);
		TS_ASSERT_EQUALS(QuickTime::hypotenuse(7, 0), 7u);
		TS_ASSERT_EQUALS(QuickTime::hypotenuse(3, 4), 5u);
		TS_ASSERT_EQUALS(QuickTime::hypotenuse(-3, 4), 5u);
		TS_ASSERT_EQUALS(QuickTime::hypotenuse(1, 1), 1u);
		TS_ASSERT_EQUALS(QuickTime::hypotenuse(1, 2), 2u);
		TS_ASSERT_EQUALS(QuickTime::squareRootWide(0), 0u);
		TS_ASSERT_EQUALS(QuickTime::squareRootWide(2), 1u);
		TS_ASSERT_EQUALS(QuickTime::squareRootWide(6), 2u);
		TS_ASSERT_EQUALS(QuickTime::squareRootWide(12), 3u);
		TS_ASSERT_EQUALS(QuickTime::squareRootWide(0xFFFFFFFFFFFFFFFFull), 0xFFFFFFFFu);
	}

	// The quotient of a wide number is rounded and saturates
	void test_the_division_of_a_wide_number() {
		TS_ASSERT_EQUALS(QuickTime::divideWide(10, 4), 3);
		TS_ASSERT_EQUALS(QuickTime::divideWide(9, 4), 2);
		TS_ASSERT_EQUALS(QuickTime::divideWide(-10, 4), -3);
		TS_ASSERT_EQUALS(QuickTime::divideWide(10, -4), -3);
		TS_ASSERT_EQUALS(QuickTime::divideWide(-10, -4), 3);
		TS_ASSERT_EQUALS(QuickTime::divideWide(5, 0), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTime::divideWide(-5, 0), (int32)0x80000000);
		TS_ASSERT_EQUALS(QuickTime::divideWide((int64)1 << 40, 3), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTime::divideWide((int64)3 << 30, 3), 0x40000000);
	}

	// A mapping of a quadrilateral onto itself is the identity, and one that is a move is a move
	void test_the_matrix_of_two_quadrilaterals() {
		const QuickTime::Fixed square[8] = {0, 0, 40 << 16, 0, 40 << 16, 40 << 16, 0, 40 << 16};
		QuickTime::Matrix matrix;
		QuickTime::matrixFromQuads(matrix, square, square);

		QuickTime::Matrix identity;
		QuickTime::matrixIdentity(identity);
		TS_ASSERT(QuickTime::matrixEqual(matrix, identity));

		QuickTime::Fixed moved[8];
		for (uint i = 0; i < 8; i++)
			moved[i] = square[i] + ((i & 1) ? 7 << 16 : 3 << 16);

		QuickTime::matrixFromQuads(matrix, square, moved);
		QuickTime::Matrix move;
		QuickTime::matrixIdentity(move);
		QuickTime::matrixTranslate(move, 3 << 16, 7 << 16);
		TS_ASSERT(QuickTime::matrixEqual(matrix, move));
	}
};
