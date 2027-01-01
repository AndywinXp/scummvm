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

#include "common/fs.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/video/quicktime/pixelfiles.h"
#include "video/quicktime/common/fixmath.h"

class QuickTimePixelFixmathTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		_files.install(false);
	}

	void tearDown() {
		_files.remove();
	}

	void test_16_16_products_and_quotients() {
		TS_ASSERT_EQUALS(QuickTime::fixMul(0x20000, 0x30000), 0x60000);
		TS_ASSERT_EQUALS(QuickTime::fixMul(-0x18000, 0x20000), -0x30000);
		TS_ASSERT_EQUALS(QuickTime::fixMul(0x00008000, 0x00000001), 0);
		TS_ASSERT_EQUALS(QuickTime::fixMul(0x7FFFFFFF, 0x7FFFFFFF), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTime::fixMul(0x40000000, -0x40000000), (int32)0x80000000);
		TS_ASSERT_EQUALS(QuickTime::fixDiv(0x30000, 0x20000), 0x18000);
		TS_ASSERT_EQUALS(QuickTime::fixDiv(1, 0), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTime::fixDiv(-1, 0), (int32)0x80000000);
		TS_ASSERT_EQUALS(QuickTime::fixRatio(1, 4), 0x4000);
		TS_ASSERT_EQUALS(QuickTime::fixRatio(-3, 2), -0x18000);
	}

	void test_2_30_numbers() {
		// 1.0 is 0x40000000
		TS_ASSERT_EQUALS(QuickTime::fracMul(0x40000000, 0x50000), 0x50000);
		TS_ASSERT_EQUALS(QuickTime::fracMul(0x20000000, 0x50000), 0x28000);
		TS_ASSERT_EQUALS(QuickTime::fracDiv(1, 2), 0x20000000);
		TS_ASSERT_EQUALS(QuickTime::fracDiv(0x10000, 0x10000), 0x40000000);
		TS_ASSERT_EQUALS(QuickTime::fix2Frac(0x10000), 0x40000000);
		TS_ASSERT_EQUALS(QuickTime::frac2Fix(0x40000000), 0x10000);
	}

	void test_rounding_to_integers() {
		TS_ASSERT_EQUALS(QuickTime::fixRound(0x18000), 2);
		TS_ASSERT_EQUALS(QuickTime::fixRound(0x17FFF), 1);
		TS_ASSERT_EQUALS(QuickTime::fixRound(-0x18000), -1);
		TS_ASSERT_EQUALS(QuickTime::fixRound(0x7FFFFFFF), 0x7FFF);
		TS_ASSERT_EQUALS(QuickTime::fix2Long(0x7FFFFFFF), 0x8000);
		TS_ASSERT_EQUALS(QuickTime::long2Fix(5), 0x50000);
		TS_ASSERT_EQUALS(QuickTime::long2Fix(40000), 0x7FFFFFFF);
	}

	void test_legacy_toolbox_arithmetic() {
		// Rounded half up in the 2.x releases, truncated in 1.1; a negative result is the one's
		// complement of its magnitude
		TS_ASSERT_EQUALS(QuickTime::mulDiv(7, 3, 2, true), 11);
		TS_ASSERT_EQUALS(QuickTime::mulDiv(7, 3, 2, false), 10);
		TS_ASSERT_EQUALS(QuickTime::mulDiv(-7, 3, 2, false), ~10);
		TS_ASSERT_EQUALS(QuickTime::mulDiv(1, 1, 0, true), (int32)0x80000000);
		TS_ASSERT_EQUALS(QuickTime::mulFixed16(0x18000, 0x18000), 0x24000);
		TS_ASSERT_EQUALS(QuickTime::mulFixed30(0x40000000, 0x40000000), 0x40000000);
		TS_ASSERT_EQUALS(QuickTime::mulFixed16TowardZero(-0x18000, 0x18001), -0x24001);
	}

	// The vectors of the original are in the folder fixmath of the references. Each
	// record of fixmath.bin has four words (function, a, b, result), and each record of
	// fixmath_legacy.bin five (function, a, b, c, result). The functions 100 to 102 are mulDiv of
	// 1.1, 2.01 and 2.12, and 1.1 truncates the quotient.
	void test_against_the_reference_vectors() {
		if (!_files.installed())
			return;

		Common::String base = QuickTimePixelFiles::referenceFolder() + "/fixmath";
		Common::FSNode file(Common::Path(base + "/fixmath.bin", '/'));
		Common::SeekableReadStream *stream = file.createReadStream();
		if (!stream)
			return;

		uint checked = 0, failures = 0;
		while (!stream->eos()) {
			uint32 function = stream->readUint32LE();
			int32 a = (int32)stream->readUint32LE();
			int32 b = (int32)stream->readUint32LE();
			int32 expected = (int32)stream->readUint32LE();
			if (stream->eos())
				break;

			int32 result = 0;
			switch (function) {
			case 1:
				result = QuickTime::fixMul(a, b);
				break;
			case 2:
				result = QuickTime::fixDiv(a, b);
				break;
			case 3:
				result = QuickTime::fracMul(a, b);
				break;
			case 4:
				result = QuickTime::fracDiv(a, b);
				break;
			case 5:
				result = QuickTime::fixRatio((int16)a, (int16)b);
				break;
			case 6:
				result = QuickTime::fix2Frac(a);
				break;
			case 7:
				result = QuickTime::frac2Fix(a);
				break;
			case 8:
				result = QuickTime::fixRound(a);
				break;
			case 9:
				result = QuickTime::fix2Long(a);
				break;
			case 10:
				result = QuickTime::long2Fix(a);
				break;
			default:
				continue;
			}

			checked++;
			if (result != expected && failures++ < 8)
				TS_FAIL(Common::String::format("function %u (%d, %d) gives %d, the reference %d", function, a, b, result, expected).c_str());
		}

		delete stream;
		TS_ASSERT(checked > 0);
		TS_ASSERT_EQUALS(failures, 0u);

		Common::FSNode legacyFile(Common::Path(base + "/fixmath_legacy.bin", '/'));
		stream = legacyFile.createReadStream();
		if (!stream)
			return;

		checked = failures = 0;
		while (!stream->eos()) {
			uint32 function = stream->readUint32LE();
			int32 a = (int32)stream->readUint32LE();
			int32 b = (int32)stream->readUint32LE();
			int32 c = (int32)stream->readUint32LE();
			int32 expected = (int32)stream->readUint32LE();
			if (stream->eos())
				break;

			int32 result = 0;
			switch (function) {
			case 100:
				result = QuickTime::mulDiv(a, b, c, false);
				break;
			case 101:
			case 102:
				result = QuickTime::mulDiv(a, b, c, true);
				break;
			case 110:
				result = QuickTime::mulFixed16(a, b);
				break;
			case 111:
				result = QuickTime::mulFixed30(a, b);
				break;
			case 112:
				result = QuickTime::mulFixed16TowardZero(a, b);
				break;
			default:
				continue;
			}

			checked++;
			if (result != expected && failures++ < 8)
				TS_FAIL(Common::String::format("legacy function %u (%d, %d, %d) gives %d, the reference %d", function, a, b, c, result, expected).c_str());
		}

		delete stream;
		TS_ASSERT(checked > 0);
		TS_ASSERT_EQUALS(failures, 0u);
	}

private:
	QuickTimePixelFiles::FileSystem _files;
};
