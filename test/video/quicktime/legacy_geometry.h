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


#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/legacy_timemath_reference.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/legacy/geometry.h"

// Matrices, boxes and the fractions of a box. The tables are answers of the real functions of the
// original engines (run by a separate tool); the reference file timemath_geometry.tsv in
// QUICKTIME_REFERENCE_DIR holds many more, and the corpus test reads QUICKTIME_TEST_MOVIES. Both
// pass at once when their folder is not set.
class QuickTimeLegacyGeometryTestSuite : public CxxTest::TestSuite {
	struct MatrixRow {
		int32 first[9];
		int32 second[9];
		int32 expected[9];
	};

	struct BoxRow {
		int32 width;
		int32 height;
		int32 track[9];
		int32 movie[9];
		int32 box16[4]; // left, top, right, bottom of the 16 bit releases (1.1 and 2.01)
		int32 box32[4]; // the same of 2.12, which holds the box in 32 bit words: the 16 bit box plus a multiple of 65536
	};

	struct FractionRow {
		int32 base[4];  // left, top, right, bottom
		int32 rect[4];
		int32 region[4]; // the four numbers of the original: left fraction, right fraction, top fraction, bottom fraction
		int32 answer;
	};

	struct RectRow {
		int32 base[4];
		int32 region[4];
		int32 rect[4];
	};

	struct MovieBox {
		const char *name;
		int16 top;
		int16 left;
		int16 bottom;
		int16 right;
	};

	static QuickTime::Matrix matrixOf(const int32 *values) {
		QuickTime::Matrix matrix;
		for (int i = 0; i < 9; i++)
			matrix.m[i / 3][i % 3] = values[i];
		return matrix;
	}

	static bool sameMatrix(const QuickTime::Matrix &matrix, const int32 *values) {
		for (int i = 0; i < 9; i++) {
			if (matrix.m[i / 3][i % 3] != values[i])
				return false;
		}
		return true;
	}

	// Common::Rect asserts that its corners are in order in the constructor: the boxes of the
	// original are not always
	static Common::Rect rectOf(int32 left, int32 top, int32 right, int32 bottom) {
		Common::Rect rect;
		rect.left = (int16)left;
		rect.top = (int16)top;
		rect.right = (int16)right;
		rect.bottom = (int16)bottom;
		return rect;
	}

	static Common::Rect rectOf(const int32 *values) {
		return rectOf(values[0], values[1], values[2], values[3]);
	}

	// The fractions of the original hold the right edge where a rectangle has its top
	static QuickTimeLegacy::RectFractions fractionsOfRegion(const int32 *region) {
		QuickTimeLegacy::RectFractions fractions;
		fractions.left = region[0];
		fractions.right = region[1];
		fractions.top = region[2];
		fractions.bottom = region[3];
		return fractions;
	}

	static bool sameRect(const Common::Rect &rect, int32 left, int32 top, int32 right, int32 bottom) {
		return rect.left == (int16)left && rect.top == (int16)top && rect.right == (int16)right && rect.bottom == (int16)bottom;
	}

	static QuickTimeLegacy::FixMath mathOf(QuickTime::Version version) {
		return QuickTimeLegacy::FixMath(version);
	}

	static Common::Rect boxOfTrack(int32 width, int32 height, const QuickTime::Matrix &track, const QuickTime::Matrix &movie,
			const QuickTimeLegacy::FixMath &math) {
		QuickTime::Matrix corners;
		QuickTimeLegacy::trackCornersMatrix(corners, width << 16, height << 16, track, math);
		Common::Rect box = QuickTimeLegacy::transformedBox(corners, movie, math);
		TS_ASSERT_EQUALS(QuickTimeLegacy::trackBox(width << 16, height << 16, track, movie, math), box);
		return box;
	}

	// A movie with a video track and a text track: what the loader keeps of their boxes, and what
	// SetMovieBox makes of them. This is the use of the functions of geometry.h that the movie
	// makes, written with them.
	struct Composition {
		Common::Rect video;
		Common::Rect text;
		Common::Rect movieBox;
		QuickTimeLegacy::RectFractions videoFractions;
		QuickTimeLegacy::RectFractions textFractions;
		QuickTimeLegacy::RectFractions enabled[4]; // the movie box at the origin as fractions of the boxes of the tracks of a mask (1 video, 2 text)

		void load(const Common::Rect &videoBox, const Common::Rect &textBox, const QuickTimeLegacy::FixMath &math) {
			video = videoBox;
			text = textBox;
			movieBox = QuickTimeLegacy::unionOfBoxes(text, video);

			Common::Rect atOrigin = movieBox;
			atOrigin.moveTo(0, 0);
			Common::Rect relativeVideo = video;
			relativeVideo.translate(-movieBox.left, -movieBox.top);
			Common::Rect relativeText = text;
			relativeText.translate(-movieBox.left, -movieBox.top);

			QuickTimeLegacy::fractionsOf(videoFractions, atOrigin, relativeVideo, math);
			QuickTimeLegacy::fractionsOf(textFractions, atOrigin, relativeText, math);

			const Common::Rect tracks[4] = {Common::Rect(), relativeVideo, relativeText, QuickTimeLegacy::unionOfBoxes(relativeText, relativeVideo)};
			for (int mask = 1; mask <= 3; mask++)
				QuickTimeLegacy::fractionsOf(enabled[mask], QuickTimeLegacy::boxIncludingPoint(tracks[mask], 0, 0), atOrigin, math);
		}

		void setBox(int mask, const Common::Rect &box, Common::Rect &newVideo, Common::Rect &newText,
				const QuickTimeLegacy::FixMath &math) const {
			Common::Rect atOrigin = box;
			atOrigin.moveTo(0, 0);
			Common::Rect enabledBox = QuickTimeLegacy::rectOfFractions(atOrigin, enabled[mask], math);

			newVideo = QuickTimeLegacy::rectOfFractions(enabledBox, videoFractions, math);
			newVideo.translate(box.left, box.top);
			newText = QuickTimeLegacy::rectOfFractions(enabledBox, textFractions, math);
			newText.translate(box.left, box.top);
		}
	};

public:
	void test_matrices_concatenate_as_the_original_does() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		static const MatrixRow kRows[] = {
		{
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824}
		},
		{
			{32768, 0, 0, 0, 32768, 0, 0, 0, 1073741824},
			{-1485865, -262104, 93311, 3728165, -2000685, 810806, 26388, -1020359, -108408500},
			{-742932, -131052, 46656, 1864083, -1000342, 405403, 26388, -1020359, 1073741824}
		},
		{
			{98304, 0, 0, 0, 98304, 0, 0, 0, 1073741824},
			{867267, 149392, 1416019, 3602719, 770769, -1234700, 45239, -1883467, 47967648},
			{1300901, 224088, 2124029, 5404079, 1156154, -1852050, 45239, -1883467, 1073741824}
		},
		{
			{65536, 0, 0, 0, 65536, 0, 1966080, 1310720, 1073741824},
			{-65536, 0, 0, 0, 65536, 0, 10485760, 0, 1073741824},
			{-65536, 0, 0, 0, 65536, 0, 8519680, 1310720, 1073741824}
		},
		{
			{65536, 0, 0, 0, 65536, 0, -655360, -1310720, 1073741824},
			{-323384, -85875, 0, 892860, 374779, 0, 7687281, -1287310, -50177930},
			{-323384, -85875, 0, 892860, 374779, 0, -6936079, -7924140, 1073741824}
		},
		{
			{-65536, 0, 0, 0, 65536, 0, 10485760, 0, 1073741824},
			{-434117, 138037, -1854275, 2406009, -771489, -1299059, -60899, -2409647, 9435794},
			{434117, -138037, 1854275, 2406009, -771489, -1299059, -69519619, 19676273, 1073741824}
		},
		{
			{0, 65536, 0, -65536, 0, 0, 7864320, 0, 1073741824},
			{65536, 0, 4096, 0, 65536, 8192, 0, 0, 1073742080},
			{0, 65536, 8192, -65536, 0, -4096, 7864320, 0, 1073741824}
		},
		{
			{0, 65536, 0, 65536, 0, 0, 0, 0, 1073741824},
			{-340583, 17360, 325090, -1119158, 227551, -1663723, -5007175, 1155492, 5891047},
			{-1119158, 227551, -1663723, -340583, 17360, 325090, -5007175, 1155492, 1073741824}
		},
		{
			{65536, 19661, 0, 0, 65536, 0, 0, 0, 1073741824},
			{-117763, 37217, 0, -176730, 252505, 0, 780693, -842214, 124703876},
			{-170783, 112969, 0, -176730, 252505, 0, 780693, -842214, 1073741824}
		},
		{
			{81920, 0, 0, 0, 73728, 0, 6569983, 5292032, 1073741824},
			{8217982, 1487444, 1512780, -98163, 7527334, -1533191, -416498, -94829, 32898141},
			{10272478, 1859305, 1890975, -110433, 8468251, -1724840, 815509410, 756853630, 1073741824}
		},
		{
			{42787, -239518, 0, 4159821, -847040, 0, -4482, -2519880, 1073741824},
			{32768, 0, 0, 0, 32768, 0, 0, 0, 1073741824},
			{21394, -119759, 0, 2079911, -423520, 0, -2241, -1259940, 1073741824}
		},
		{
			{212926, -829, 64866, 602480, -170227, -923774, 2613576, 970283, 81134036},
			{-207833, 62937, -1817619, 556455, 235717, -955680, 3551617, 563776, 114912121},
			{-682072, 201534, -5886400, -3359057, -34163, -14326105, 3501743, 6563575, 81134036}
		},
		{
			{51328, -2162153, 0, 187814, -26659, 0, -263089, -243358, -50107715},
			{-459007, 67165, 0, -7175058, -1094844, 0, -106563, -6356845, 15369911},
			{236358845, 36173518, 0, 1603270, 637847, 0, 28379574, -2560936, -50107715}
		},
		{
			{6318811, 1183150, 15508, -73975, -4397897, -1433885, -101305, 53753, 5886319},
			{65536, 0, 0, 0, -65536, 0, 0, 7864320, 1073741824},
			{6318811, -1183036, 15508, -73975, 4387395, -1433885, -101305, 7810567, 5886319}
		},
		{
			{737988, -256307, 0, 2848877, -203266, 0, 55013, -189503, 128679727},
			{-8717, 25315, 80829, -930974, 226596, -962019, 3471125, 648032, -44405189},
			{3542818, -601135, 4672592, 2508570, 397645, 6497461, 6155800, 14060, 128679727}
		},
		{
			{38713, -2639431, -1887779, -87399, -33284, -1786083, -345054, -168500, -32467713},
			{-48677, 33507, 1566792, -578341, 151121, 1963762, 758272, 724202, 1073741824},
			{23262320, -6067806, -80051828, 357379, -122640, -4872904, 2501538, 159236, -32467713}
		},
		{
			{310098, 152922, 1507464, -6192315, -984646, -46363, 29997, 3308127, 72437739},
			{-1324299, -480776, 0, 63275, -209061, 0, -259609, 51826, -23972829},
			{-6118930, -2762648, -33656, 124178677, 48568228, 1035, 2328232, -10721218, 72437739}
		},
		{
			{-3281777, -496363, 1529532, 25690, 3519543, -94927, 67096, 1501, 98750394},
			{-434117, 138037, -1854275, 2406009, -771489, -1299059, -60899, -2409647, 9435794},
			{3515863, -1072587, 102706951, 129042053, -41377695, -70492325, -450244, -2285994, 98750394}
		},
		{
			{-192458, 78425, -1823388, 238068, 190395, 1022525, 5376033, -860505, 89140227},
			{-18585, -2967223, -954569, -181902, 3356, 684363, -665121, -170383, -120799212},
			{-161970, 8718078, 3827354, -596606, -10769233, -1594423, 198740, -243620954, 89140227}
		},
		};

		for (uint i = 0; i < ARRAYSIZE(kRows); i++) {
			QuickTime::Matrix result;
			QuickTimeLegacy::concatMatrix(result, matrixOf(kRows[i].first), matrixOf(kRows[i].second), math);
			TS_ASSERT(sameMatrix(result, kRows[i].expected));
		}
	}

	void test_a_matrix_can_be_concatenated_into_one_of_its_sources() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		const int32 firstValues[9] = {0x18000, 0x4000, 0, 0x2000, 0x10000, 0, 0x50000, -0x30000, 0x40000000};
		const int32 secondValues[9] = {0x20000, 0, 0, 0x8000, 0x30000, 0, -0x10000, 0x70000, 0x40000000};
		QuickTime::Matrix first = matrixOf(firstValues);
		QuickTime::Matrix second = matrixOf(secondValues);
		QuickTime::Matrix expected;
		QuickTimeLegacy::concatMatrix(expected, first, second, math);

		QuickTime::Matrix intoFirst = first;
		QuickTimeLegacy::concatMatrix(intoFirst, intoFirst, second, math);
		TS_ASSERT(matrixOf(firstValues).m[0][0] != 0);
		TS_ASSERT_EQUALS(memcmp(&intoFirst, &expected, sizeof(expected)), 0);

		QuickTime::Matrix intoSecond = second;
		QuickTimeLegacy::concatMatrix(intoSecond, first, intoSecond, math);
		TS_ASSERT_EQUALS(memcmp(&intoSecond, &expected, sizeof(expected)), 0);
	}

	void test_the_corners_of_a_track_are_placed_by_its_matrix() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		const int32 translate[9] = {0x10000, 0, 0, 0, 0x10000, 0, 30 << 16, 20 << 16, 0x40000000};
		QuickTime::Matrix corners;
		QuickTimeLegacy::trackCornersMatrix(corners, 160 << 16, 120 << 16, matrixOf(translate), math);

		// the track matrix of matrix_track_translate: a 160 x 120 track moved by (30, 20); the
		// first corner is the origin, the second the far corner
		const int32 expected[9] = {1966080, 1310720, 0x40000000, 12451840, 9175040, 0x40000000, 1966080, 1310720, 0x40000000};
		TS_ASSERT(sameMatrix(corners, expected));
	}

	void test_the_box_of_a_track() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		const int32 identity[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
		const int32 translate[9] = {0x10000, 0, 0, 0, 0x10000, 0, 30 << 16, 20 << 16, 0x40000000};
		const int32 half[9] = {0x8000, 0, 0, 0, 0x8000, 0, 0, 0, 0x40000000};
		const int32 twice[9] = {0x20000, 0, 0, 0, 0x20000, 0, 0, 0, 0x40000000};
		const int32 skew[9] = {0x10000, 0, 0, 0x4CCD, 0x10000, 0, 0, 0, 0x40000000};
		const int32 flip[9] = {-0x10000, 0, 0, 0, 0x10000, 0, 160 << 16, 0, 0x40000000};
		const int32 outside[9] = {0x10000, 0, 0, 0, 0x10000, 0, -10 * 0x10000, -20 * 0x10000, 0x40000000};
		QuickTime::Matrix none = matrixOf(identity);

		TS_ASSERT_EQUALS(boxOfTrack(160, 120, none, none, math), rectOf(0, 0, 160, 120));
		TS_ASSERT_EQUALS(boxOfTrack(160, 120, matrixOf(translate), none, math), rectOf(30, 20, 190, 140));
		TS_ASSERT_EQUALS(boxOfTrack(160, 120, matrixOf(half), none, math), rectOf(0, 0, 80, 60));
		TS_ASSERT_EQUALS(boxOfTrack(160, 120, none, matrixOf(twice), math), rectOf(0, 0, 320, 240));
		TS_ASSERT_EQUALS(boxOfTrack(160, 120, matrixOf(half), matrixOf(translate), math), rectOf(30, 20, 110, 80));
		TS_ASSERT_EQUALS(boxOfTrack(160, 120, matrixOf(outside), none, math), rectOf(-10, -20, 150, 100));

		// the box holds the two corners only: a shear widens it by the shear of the other side,
		// rounded
		TS_ASSERT_EQUALS(boxOfTrack(160, 120, matrixOf(skew), none, math), rectOf(0, 0, 196, 120));

		// a flip gives an inverted rectangle that the legacy releases cannot draw
		Common::Rect flipped = boxOfTrack(160, 120, matrixOf(flip), none, math);
		TS_ASSERT(sameRect(flipped, 160, 0, 0, 120));
		TS_ASSERT(flipped.isEmpty());
	}

	void test_the_boxes_of_the_original() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		static const BoxRow kRows[] = {
		{
			160, 120,
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{0, 0, 160, 120}, {0, 0, 160, 120}
		},
		{
			128, 96,
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{65536, 19661, 0, 0, 65536, 0, 0, 0, 1073741824},
			{0, 0, 128, 134}, {0, 0, 128, 134}
		},
		{
			161, 121,
			{32768, 0, 0, 0, 32768, 0, 0, 0, 1073741824},
			{0, 65536, 0, -65536, 0, 0, 7864320, 0, 1073741824},
			{120, 0, 60, 81}, {120, 0, 65596, 81}
		},
		{
			160, 120,
			{131072, 0, 0, 0, 131072, 0, 0, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, -688128, 1327104, 1073741824},
			{-10, 20, 310, 260}, {65526, 20, 65846, 260}
		},
		{
			640, 480,
			{98304, 0, 0, 0, 98304, 0, 0, 0, 1073741824},
			{98304, 0, 0, 0, 98304, 0, 0, 0, 1073741824},
			{0, 0, 1440, 1080}, {0, 0, 1440, 1080}
		},
		{
			97, 67,
			{104858, 0, 0, 0, 174763, 0, 0, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{0, 0, 155, 179}, {0, 0, 155, 179}
		},
		{
			160, 120,
			{104858, 0, 0, 0, 174763, 0, 0, 0, 1073741824},
			{21845, 0, 0, 0, 9362, 0, 74565, 144470, 1073741824},
			{1, 2, 86, 48}, {1, 2, 86, 48}
		},
		{
			640, 480,
			{65536, 0, 0, 0, 65536, 0, 1966080, 1310720, 1073741824},
			{0, 65536, 0, -65536, 0, 0, 7864320, 0, 1073741824},
			{100, 30, -380, 670}, {100, 30, 65156, 670}
		},
		{
			97, 67,
			{65536, 0, 0, 0, 65536, 0, -655360, -1310720, 1073741824},
			{65536, 0, 0, 0, 65536, 0, -688128, 1327104, 1073741824},
			{-20, 0, 77, 67}, {65516, 0, 65613, 67}
		},
		{
			80, 60,
			{65536, 0, 0, 0, 65536, 0, -688128, 1327104, 1073741824},
			{104858, 0, 0, 0, 174763, 0, 0, 0, 1073741824},
			{-17, 54, 111, 214}, {65519, 54, 65647, 214}
		},
		{
			1, 1,
			{-65536, 0, 0, 0, 65536, 0, 10485760, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, 0, 0, 1073741824},
			{160, 0, 159, 1}, {160, 0, 65695, 1}
		},
		{
			97, 67,
			{-65536, 0, 0, 0, 65536, 0, 10485760, 0, 1073741824},
			{21845, 0, 0, 0, 9362, 0, 74565, 144470, 1073741824},
			{54, 2, 22, 12}, {54, 2, 65558, 12}
		},
		{
			80, 60,
			{65536, 0, 0, 0, -65536, 0, 0, 7864320, 1073741824},
			{0, 65536, 0, 65536, 0, 0, 0, 0, 1073741824},
			{120, 0, 60, 80}, {120, 0, 65596, 80}
		},
		{
			1, 1,
			{0, 65536, 0, -65536, 0, 0, 7864320, 0, 1073741824},
			{65536, 0, 0, 0, 65536, 0, -688128, 1327104, 1073741824},
			{110, 20, 109, 21}, {110, 20, 65645, 21}
		},
		{
			33, 17,
			{0, 65536, 0, 65536, 0, 0, 0, 0, 1073741824},
			{104858, 0, 0, 0, 174763, 0, 0, 0, 1073741824},
			{0, 0, 27, 88}, {0, 0, 27, 88}
		},
		{
			320, 240,
			{-65536, 0, 0, 0, -65536, 0, 10485760, 7864320, 1073741824},
			{32768, 0, 0, 0, 32768, 0, 0, 0, 1073741824},
			{80, 60, -80, -60}, {80, 60, 65456, 65476}
		},
		{
			1, 1,
			{-65536, 0, 0, 0, -65536, 0, 10485760, 7864320, 1073741824},
			{21845, 0, 0, 0, 9362, 0, 74565, 144470, 1073741824},
			{54, 19, 54, 19}, {54, 19, 54, 19}
		},
		{
			33, 17,
			{65536, 19661, 0, 0, 65536, 0, 0, 0, 1073741824},
			{0, 65536, 0, 65536, 0, 0, 0, 0, 1073741824},
			{0, 0, 27, 33}, {0, 0, 27, 33}
		},
		{
			320, 240,
			{21845, 0, 0, 0, 9362, 0, 74565, 144470, 1073741824},
			{-65536, 0, 0, 0, 65536, 0, 10485760, 0, 1073741824},
			{159, 2, 52, 36}, {159, 2, 65588, 36}
		},
		{
			128, 96,
			{81920, 0, 0, 0, 73728, 0, 6569983, 5292032, 1073741824},
			{104858, 0, 0, 0, 174763, 0, 0, 0, 1073741824},
			{160, 215, 416, 503}, {160, 215, 416, 503}
		},
		{
			161, 121,
			{65536, 0, 4096, 0, 65536, 8192, 0, 0, 1073742080},
			{32768, 0, 0, 0, 32768, 0, 0, 0, 1073741824},
			{0, 0, 81, 61}, {0, 0, 81, 61}
		},
		{
			320, 240,
			{65536, 0, 4096, 0, 65536, 8192, 0, 0, 1073742080},
			{81920, 0, 0, 0, 73728, 0, 6569983, 5292032, 1073741824},
			{100, 81, 500, 351}, {100, 81, 500, 351}
		},
		};

		for (uint i = 0; i < ARRAYSIZE(kRows); i++) {
			Common::Rect box = boxOfTrack(kRows[i].width, kRows[i].height, matrixOf(kRows[i].track), matrixOf(kRows[i].movie), math);
			TS_ASSERT(sameRect(box, kRows[i].box16[0], kRows[i].box16[1], kRows[i].box16[2], kRows[i].box16[3]));
			// the 32 bit box of 2.12 holds the same numbers modulo 65536 and a Common::Rect holds
			// 16 bits
			TS_ASSERT(sameRect(box, kRows[i].box32[0], kRows[i].box32[1], kRows[i].box32[2], kRows[i].box32[3]));
		}
	}

	void test_the_fractions_of_a_rectangle_in_a_base() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		QuickTimeLegacy::RectFractions fractions;

		// the quarters of a base are exact
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(40, 30, 120, 90), math));
		TS_ASSERT_EQUALS(fractions.left, 0x4000);
		TS_ASSERT_EQUALS(fractions.right, 0xC000);
		TS_ASSERT_EQUALS(fractions.top, 0x4000);
		TS_ASSERT_EQUALS(fractions.bottom, 0xC000);

		// the origin of the base is subtracted, and a rectangle may reach outside the base; a
		// negative fraction is the one's complement of its magnitude, so a quarter before the base
		// is -0x4001 and not -0x4000
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(100, 80, 260, 200), rectOf(60, 50, 260, 200), math));
		TS_ASSERT_EQUALS(fractions.left, -0x4001);
		TS_ASSERT_EQUALS(fractions.right, 0x10000);
		TS_ASSERT_EQUALS(fractions.top, -0x4001);
		TS_ASSERT_EQUALS(fractions.bottom, 0x10000);

		// 116 / 160 of 65536 is 47513.6: 2.x rounds it half up and the 1.1 division cuts it
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(20, 20, 116, 92), math));
		TS_ASSERT_EQUALS(fractions.left, 8192);
		TS_ASSERT_EQUALS(fractions.right, 47514);
		QuickTimeLegacy::FixMath truncating = mathOf(QuickTime::kVersion1_1);
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(20, 20, 116, 92), truncating));
		TS_ASSERT_EQUALS(fractions.right, 47513);
	}

	void test_an_empty_rectangle_has_no_fractions_and_a_flat_base_gives_zero() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		QuickTimeLegacy::RectFractions fractions;
		fractions.left = 1;
		fractions.right = 2;
		fractions.top = 3;
		fractions.bottom = 4;

		TS_ASSERT(!QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(10, 10, 10, 50), math));
		TS_ASSERT(!QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(30, 40, 20, 50), math));
		TS_ASSERT(!QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(10, 10, 50, 10), math));
		TS_ASSERT_EQUALS(fractions.left, 1);
		TS_ASSERT_EQUALS(fractions.right, 2);
		TS_ASSERT_EQUALS(fractions.top, 3);
		TS_ASSERT_EQUALS(fractions.bottom, 4);

		// a base without width has no horizontal fractions, one without height no vertical ones
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 0, 120), rectOf(10, 10, 50, 60), math));
		TS_ASSERT_EQUALS(fractions.left, 0);
		TS_ASSERT_EQUALS(fractions.right, 0);
		TS_ASSERT_EQUALS(fractions.top, 5461); // 10 / 120 of 65536 is 5461.33
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 0), rectOf(10, 10, 50, 60), math));
		TS_ASSERT_EQUALS(fractions.top, 0);
		TS_ASSERT_EQUALS(fractions.bottom, 0);
		TS_ASSERT_EQUALS(fractions.left, 4096); // 10 / 160 of 65536
	}

	void test_a_box_scales_with_the_movie_box() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		QuickTimeLegacy::RectFractions fractions;
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(40, 30, 120, 90), math));

		// twice the size, and the same size
		TS_ASSERT_EQUALS(QuickTimeLegacy::rectOfFractions(rectOf(0, 0, 320, 240), fractions, math), rectOf(80, 60, 240, 180));
		TS_ASSERT_EQUALS(QuickTimeLegacy::rectOfFractions(rectOf(0, 0, 160, 120), fractions, math), rectOf(40, 30, 120, 90));

		// an odd size: every edge is rounded half up on its own
		TS_ASSERT_EQUALS(QuickTimeLegacy::rectOfFractions(rectOf(0, 0, 161, 97), fractions, math), rectOf(40, 24, 121, 73));

		// the origin of the new box is added
		TS_ASSERT_EQUALS(QuickTimeLegacy::rectOfFractions(rectOf(10, 5, 330, 245), fractions, math), rectOf(90, 65, 250, 185));

		// a track that fills the movie box fills every box
		TS_ASSERT(QuickTimeLegacy::fractionsOf(fractions, rectOf(0, 0, 160, 120), rectOf(0, 0, 160, 120), math));
		const int32 sizes[][2] = {{320, 240}, {200, 150}, {161, 97}, {100, 100}, {80, 60}, {400, 300}, {33, 17}, {1, 1}, {7, 3000}};
		for (uint i = 0; i < ARRAYSIZE(sizes); i++) {
			Common::Rect box = rectOf(0, 0, sizes[i][0], sizes[i][1]);
			TS_ASSERT_EQUALS(QuickTimeLegacy::rectOfFractions(box, fractions, math), box);
		}
	}

	void test_the_rectangles_and_fractions_of_the_original() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		static const FractionRow kFractions[] = {
		{{0, 0, 160, 120}, {0, 0, 160, 120}, {0, 65536, 0, 65536}, 65536},
		{{40, 30, 120, 90}, {40, 30, 120, 90}, {0, 65536, 0, 65536}, 65536},
		{{0, 0, 80, 60}, {0, 0, 80, 60}, {0, 65536, 0, 65536}, 65536},
		{{20, 20, 116, 92}, {20, 20, 116, 92}, {0, 65536, 0, 65536}, 65536},
		{{100, 80, 260, 200}, {100, 80, 260, 200}, {0, 65536, 0, 65536}, 65536},
		{{-10, -20, 150, 100}, {-10, -20, 150, 100}, {0, 65536, 0, 65536}, 65536},
		{{0, 0, 33, 17}, {0, 0, 33, 17}, {0, 65536, 0, 65536}, 65536},
		{{5, 3, 161, 121}, {5, 3, 161, 121}, {0, 65536, 0, 65536}, 65536},
		{{1, 1, 2, 2}, {1, 1, 2, 2}, {0, 65536, 0, 65536}, 65536},
		{{0, 0, 0, 0}, {0, 0, 0, 0}, {286331153, 572662306, 858993459, 1145324612}, 1},
		{{10, 10, 10, 20}, {10, 10, 10, 20}, {286331153, 572662306, 858993459, 1145324612}, 1},
		{{30, 40, 20, 50}, {30, 40, 20, 50}, {286331153, 572662306, 858993459, 1145324612}, 1},
		{{0, 0, 1000, 1}, {0, 0, 1000, 1}, {0, 65536, 0, 65536}, 65536},
		{{-100, -50, 500, 600}, {-100, -50, 500, 600}, {0, 65536, 0, 65536}, 65536},
		{{7, 7, 97, 67}, {7, 7, 97, 67}, {0, 65536, 0, 65536}, 65536},
		{{0, 0, 7, 11}, {0, 0, 7, 11}, {0, 65536, 0, 65536}, 65536},
		};

		static const RectRow kRects[] = {
		{{0, 0, 160, 120}, {0, 65536, 0, 65536}, {0, 0, 160, 120}},
		{{20, 20, 116, 92}, {-32769, 98304, -32769, 98304}, {-28, -16, 164, 128}},
		{{0, 0, 33, 17}, {0, 131072, 0, 131072}, {0, 0, 66, 34}},
		{{0, 0, 0, 0}, {-13654, 95573, -18205, 91022}, {0, 0, 0, 0}},
		{{0, 0, 1000, 1}, {-40961, 24576, -43692, 21845}, {-625, -1, 375, 0}},
		{{0, 0, 7, 11}, {4096, 69632, 10923, 76459}, {0, 2, 7, 13}},
		{{0, 0, 160, 120}, {79438, 238313, 115652, 346955}, {194, 212, 582, 635}},
		{{20, 20, 116, 92}, {14704, 48312, 14996, 48319}, {42, 36, 91, 73}},
		{{0, 0, 33, 17}, {2555904, 7798784, 1900544, 5832704}, {1287, 493, 3927, 1513}},
		{{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
		{{0, 0, 1000, 1}, {0, 0, 131072, 524288}, {0, 2, 0, 8}},
		{{0, 0, 7, 11}, {0, 0, -65537, 327680}, {0, -11, 0, 55}},
		{{0, 0, 160, 120}, {0, 5243, 0, 3932160}, {0, 0, 13, 7200}},
		{{20, 20, 116, 92}, {10923, 19661, 5041, 11091}, {36, 26, 49, 32}},
		{{0, 0, 33, 17}, {-5098, 53157, -7647, 57890}, {-3, -2, 27, 15}},
		{{0, 0, 0, 0}, {0, 748983, 0, 357469}, {0, 0, 0, 0}},
		};

		for (uint i = 0; i < ARRAYSIZE(kFractions); i++) {
			QuickTimeLegacy::RectFractions fractions;
			bool made = QuickTimeLegacy::fractionsOf(fractions, rectOf(kFractions[i].base), rectOf(kFractions[i].rect), math);
			Common::Rect rect = rectOf(kFractions[i].rect);

			TS_ASSERT_EQUALS(made, !rect.isEmpty());
			if (made) {
				QuickTimeLegacy::RectFractions expected = fractionsOfRegion(kFractions[i].region);
				TS_ASSERT_EQUALS(fractions.left, expected.left);
				TS_ASSERT_EQUALS(fractions.right, expected.right);
				TS_ASSERT_EQUALS(fractions.top, expected.top);
				TS_ASSERT_EQUALS(fractions.bottom, expected.bottom);
			}
		}

		for (uint i = 0; i < ARRAYSIZE(kRects); i++) {
			Common::Rect rect = QuickTimeLegacy::rectOfFractions(rectOf(kRects[i].base), fractionsOfRegion(kRects[i].region), math);
			TS_ASSERT(sameRect(rect, kRects[i].rect[0], kRects[i].rect[1], kRects[i].rect[2], kRects[i].rect[3]));
		}
	}

	void test_two_visual_tracks_keep_their_proportions_when_the_box_changes() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		Composition movie;
		movie.load(rectOf(0, 0, 160, 120), rectOf(20, 10, 100, 50), math);
		TS_ASSERT_EQUALS(movie.movieBox, rectOf(0, 0, 160, 120));

		// the text is at 1/8 to 5/8 of the width and 1/12 to 5/12 of the height, whatever the size
		// of the box
		Common::Rect video, text;
		movie.setBox(3, rectOf(0, 0, 320, 240), video, text, math);
		TS_ASSERT_EQUALS(video, rectOf(0, 0, 320, 240));
		TS_ASSERT_EQUALS(text, rectOf(40, 20, 200, 100));

		// 161 * 1/8 = 20.1, 161 * 5/8 = 100.6, 97 * 1/12 = 8.08 and 97 * 5/12 = 40.4, with the
		// fractions that the original keeps and rounds half up
		movie.setBox(3, rectOf(0, 0, 161, 97), video, text, math);
		TS_ASSERT_EQUALS(video, rectOf(0, 0, 161, 97));
		TS_ASSERT_EQUALS(text, rectOf(20, 8, 101, 40));

		// the box has its own origin
		movie.setBox(3, rectOf(50, 30, 370, 270), video, text, math);
		TS_ASSERT_EQUALS(video, rectOf(50, 30, 370, 270));
		TS_ASSERT_EQUALS(text, rectOf(90, 50, 250, 130));
	}

	void test_a_disabled_track_changes_the_box_that_the_others_scale_in() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		Composition movie;
		movie.load(rectOf(0, 0, 160, 120), rectOf(20, 10, 100, 50), math);

		// With the text alone enabled the new box is the box of the text: the movie box, 160 x 120,
		// is 1.6 times the width and 2.4 times the height of the text box (0, 0, 100, 50) once that
		// is grown to the origin, and the video is scaled so, the way the original does it
		Common::Rect video, text;
		movie.setBox(2, rectOf(0, 0, 320, 240), video, text, math);
		TS_ASSERT_EQUALS(video, rectOf(0, 0, 512, 576));
		TS_ASSERT_EQUALS(text, rectOf(64, 48, 320, 240));

		// With the video alone enabled the box of the video is the movie box
		movie.setBox(1, rectOf(0, 0, 320, 240), video, text, math);
		TS_ASSERT_EQUALS(video, rectOf(0, 0, 320, 240));
		TS_ASSERT_EQUALS(text, rectOf(40, 20, 200, 100));
	}

	void test_the_union_of_two_boxes_leaves_out_an_empty_one() {
		TS_ASSERT_EQUALS(QuickTimeLegacy::unionOfBoxes(rectOf(0, 0, 10, 10), rectOf(5, 5, 20, 8)), rectOf(0, 0, 20, 10));
		TS_ASSERT_EQUALS(QuickTimeLegacy::unionOfBoxes(rectOf(30, 40, 50, 60), rectOf(-5, -6, 0, 1)), rectOf(-5, -6, 50, 60));
		TS_ASSERT_EQUALS(QuickTimeLegacy::unionOfBoxes(rectOf(7, 7, 7, 30), rectOf(5, 5, 20, 8)), rectOf(5, 5, 20, 8));
		TS_ASSERT_EQUALS(QuickTimeLegacy::unionOfBoxes(rectOf(5, 5, 20, 8), rectOf(9, 9, 3, 3)), rectOf(5, 5, 20, 8));
		TS_ASSERT_EQUALS(QuickTimeLegacy::unionOfBoxes(rectOf(7, 7, 7, 30), rectOf(0, 8, 8, 0)), rectOf(0, 0, 0, 0));
	}

	void test_a_box_grows_to_hold_a_point() {
		Common::Rect box = rectOf(10, 10, 20, 20);

		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 0, 0), rectOf(0, 0, 20, 20));
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 30, 40), rectOf(10, 10, 30, 40));
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 15, 15), box);
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 20, 20), box); // the right and bottom edges are not part of the box
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 10, 10), box);
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 21, 5), rectOf(10, 5, 21, 20));
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 5, 21), rectOf(5, 10, 20, 21));
		TS_ASSERT_EQUALS(QuickTimeLegacy::boxIncludingPoint(box, 21, 21), rectOf(10, 10, 21, 21));
	}

	void test_the_movie_box_of_the_composition_movies_of_the_corpus() {
		// the box that the original makes of the video track of each movie (QuickTime 1.1, 2.01 and
		// 2.12 agree; the last two keep an inverted box of a flipped track only in a 32 bit word
		// that the 16 bit box cuts to the same numbers)
		static const MovieBox kBoxes[] = {
			{"composition/clip_and_matte.mov", 0, 0, 120, 160},
			{"composition/clip_rect.mov", 0, 0, 120, 160},
			{"composition/gfx_blend.mov", 30, 40, 90, 120},
			{"composition/gfx_composition_dither.mov", 30, 40, 90, 120},
			{"composition/gfx_copy.mov", 30, 40, 90, 120},
			{"composition/gfx_dither_copy.mov", 30, 40, 90, 120},
			{"composition/gfx_premul_black_alpha.mov", 30, 40, 90, 120},
			{"composition/gfx_premul_white_alpha.mov", 30, 40, 90, 120},
			{"composition/gfx_straight_alpha.mov", 30, 40, 90, 120},
			{"composition/gfx_straight_alpha_blend.mov", 30, 40, 90, 120},
			{"composition/gfx_transparent.mov", 30, 40, 90, 120},
			{"composition/layers_negative_positive.mov", 20, 20, 92, 116},
			{"composition/matrix_movie_and_track.mov", 0, 180, 240, 0},
			{"composition/matrix_movie_scale_2x.mov", 0, 0, 240, 320},
			{"composition/matrix_track_flip_h.mov", 0, 160, 120, 0},
			{"composition/matrix_track_flip_v.mov", 120, 0, 0, 160},
			{"composition/matrix_track_rot180.mov", 120, 160, 0, 0},
			{"composition/matrix_track_rot90.mov", 0, 120, 160, 0},
			{"composition/matrix_track_scale_2x.mov", 0, 0, 240, 320},
			{"composition/matrix_track_scale_half.mov", 0, 0, 60, 80},
			{"composition/matrix_track_skew.mov", 0, 0, 120, 196},
			{"composition/matrix_track_translate.mov", 20, 30, 140, 190},
			{"composition/matte_soft_circle.mov", 0, 0, 120, 160},
			{"composition/track_partly_outside.mov", 80, 100, 200, 260},
			{"composition/two_tracks_matrix_layers.mov", 60, 100, 120, 180},
		};

		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		QuickTimeLegacyReference::System system;
		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTimeLegacy::FixMath math(version);
		uint checked = 0;

		for (uint i = 0; i < ARRAYSIZE(kBoxes); i++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(folder + "/" + kBoxes[i].name, bytes))
				continue;

			Common::MemoryReadStream stream(bytes.data(), bytes.size());
			QuickTime::MovieInfo info;
			if (!QuickTime::parse(&stream, version, info))
				continue;

			QuickTime::TrackSelection selection;
			QuickTime::selectTracks(info, version, QuickTime::SelectionHints(), selection);
			if (selection.video < 0)
				continue;

			const QuickTime::TrackInfo &track = info.tracks[selection.video];
			Common::Rect box = QuickTimeLegacy::trackBox(track.width, track.height, track.matrix, info.matrix, math);
			TS_ASSERT(sameRect(box, kBoxes[i].left, kBoxes[i].top, kBoxes[i].right, kBoxes[i].bottom));
			checked++;
		}

		TS_ASSERT(checked > 0);
	}

	void test_the_reference_file_of_matrices_and_boxes() {
		QuickTimeLegacyReference::System system;
		QuickTimeLegacyReference::Table table;
		if (!table.open("timemath_geometry.tsv"))
			return;

		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
		Composition composition;
		Common::Rect video, text;
		uint checked = 0;
		while (table.next()) {
			if (table.is(0, "cat")) {
				int32 first[9], second[9], expected[9];
				for (uint i = 0; i < 9; i++) {
					first[i] = table.number32(1 + i);
					second[i] = table.number32(10 + i);
					expected[i] = table.number32(19 + i);
				}

				QuickTime::Matrix result;
				QuickTimeLegacy::concatMatrix(result, matrixOf(first), matrixOf(second), math);
				TS_ASSERT(sameMatrix(result, expected));
			} else if (table.is(0, "box16") || table.is(0, "box32")) {
				int32 track[9], movie[9];
				for (uint i = 0; i < 9; i++) {
					track[i] = table.number32(3 + i);
					movie[i] = table.number32(12 + i);
				}

				Common::Rect box = boxOfTrack(table.number32(1), table.number32(2), matrixOf(track), matrixOf(movie), math);
				TS_ASSERT(sameRect(box, table.number32(21), table.number32(22), table.number32(23), table.number32(24)));
			} else if (table.is(0, "r2f")) {
				int32 base[4], rect[4], region[4];
				for (uint i = 0; i < 4; i++) {
					base[i] = table.number32(1 + i);
					rect[i] = table.number32(5 + i);
					region[i] = table.number32(9 + i);
				}

				QuickTimeLegacy::RectFractions fractions;
				if (QuickTimeLegacy::fractionsOf(fractions, rectOf(base), rectOf(rect), math)) {
					QuickTimeLegacy::RectFractions expected = fractionsOfRegion(region);
					TS_ASSERT_EQUALS(fractions.left, expected.left);
					TS_ASSERT_EQUALS(fractions.right, expected.right);
					TS_ASSERT_EQUALS(fractions.top, expected.top);
					TS_ASSERT_EQUALS(fractions.bottom, expected.bottom);
				} else {
					TS_ASSERT(rectOf(rect).isEmpty());
				}
			} else if (table.is(0, "f2r")) {
				int32 base[4], region[4], rect[4];
				for (uint i = 0; i < 4; i++) {
					base[i] = table.number32(1 + i);
					region[i] = table.number32(5 + i);
					rect[i] = table.number32(9 + i);
				}

				Common::Rect result = QuickTimeLegacy::rectOfFractions(rectOf(base), fractionsOfRegion(region), math);
				TS_ASSERT(sameRect(result, rect[0], rect[1], rect[2], rect[3]));
			} else if (table.is(0, "cmp")) {
				video = rectOf(table.number32(1), table.number32(2), table.number32(3), table.number32(4));
				text = rectOf(table.number32(5), table.number32(6), table.number32(7), table.number32(8));
				composition.load(video, text, math);
				TS_ASSERT(sameRect(composition.movieBox, table.number32(10), table.number32(11), table.number32(12), table.number32(13)));
			} else if (table.is(0, "set")) {
				Common::Rect newVideo, newText;
				composition.setBox(table.number32(1), rectOf(0, 0, table.number32(2), table.number32(3)), newVideo, newText, math);
				TS_ASSERT(sameRect(newVideo, table.number32(4), table.number32(5), table.number32(6), table.number32(7)));
				TS_ASSERT(sameRect(newText, table.number32(8), table.number32(9), table.number32(10), table.number32(11)));
			} else {
				TS_FAIL("unknown row of the geometry reference file");
				return;
			}

			checked++;
		}

		TS_ASSERT(checked > 0);
	}
};
