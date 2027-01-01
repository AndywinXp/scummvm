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
#include "video/quicktime/common/matrix.h"

class QuickTimePixelMatrixTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		_files.install(false);
	}

	void tearDown() {
		_files.remove();
	}

	void test_types() {
		QuickTime::Matrix m;
		QuickTime::matrixIdentity(m);
		TS_ASSERT_EQUALS(QuickTime::matrixType(m), QuickTime::kMatrixIdentity);

		m.m[2][0] = 0x50000;
		TS_ASSERT_EQUALS(QuickTime::matrixType(m), QuickTime::kMatrixTranslate);

		m.m[0][0] = 0x20000;
		TS_ASSERT_EQUALS(QuickTime::matrixType(m), QuickTime::kMatrixScaleTranslate);

		m.m[0][1] = 0x1000;
		TS_ASSERT_EQUALS(QuickTime::matrixType(m), QuickTime::kMatrixRotateTranslate);

		m.m[0][2] = 5;
		TS_ASSERT_EQUALS(QuickTime::matrixType(m), QuickTime::kMatrixPerspective);
	}

	void test_a_box_mapped_onto_another() {
		QuickTime::Matrix m;
		QuickTime::matrixFromRects(m, Common::Rect(10, 20, 110, 70), Common::Rect(0, 0, 200, 150));

		Common::Rect rect(10, 20, 110, 70);
		TS_ASSERT(QuickTime::transformRect(m, rect));
		TS_ASSERT_EQUALS(rect, Common::Rect(0, 0, 200, 150));

		Common::Rect centre(60, 45, 61, 46);
		QuickTime::transformRect(m, centre);
		TS_ASSERT_EQUALS(centre, Common::Rect(100, 75, 102, 78));
	}

	void test_inverse_undoes_scale_and_translation() {
		QuickTime::Matrix m;
		QuickTime::matrixIdentity(m);
		QuickTime::matrixScale(m, 0x20000, 0x30000, 0, 0);
		QuickTime::matrixTranslate(m, 0x100000, -0x80000);

		QuickTime::Matrix inverse;
		TS_ASSERT_EQUALS(QuickTime::matrixInverse(m, inverse), 1);

		QuickTime::Fixed point[2] = { 0x120000, 0x340000 };
		QuickTime::transformPoints(m, point, 1);
		QuickTime::transformPoints(inverse, point, 1);
		TS_ASSERT_DELTA(point[0], 0x120000, 0x40);
		TS_ASSERT_DELTA(point[1], 0x340000, 0x80);
	}

	void test_concatenation_passes_the_destination_first() {
		QuickTime::Matrix scale, move;
		QuickTime::matrixIdentity(scale);
		QuickTime::matrixScale(scale, 0x20000, 0x20000, 0, 0);
		QuickTime::matrixIdentity(move);
		QuickTime::matrixTranslate(move, 0x50000, 0);

		// Scale first, then move
		QuickTime::Matrix both = scale;
		QuickTime::matrixConcat(move, both);

		QuickTime::Fixed point[2] = { 0x30000, 0x10000 };
		QuickTime::transformPoints(both, point, 1);
		TS_ASSERT_EQUALS(point[0], 0xB0000);
		TS_ASSERT_EQUALS(point[1], 0x20000);
	}

	// matrix.bin in the folder fixmath of the references holds the results of the original
	// for random matrices of every type. Each record starts with the number of the
	// operation, followed by its arguments and its results as 32 bit words (matrices row by row).
	void test_against_the_reference_vectors() {
		if (!_files.installed())
			return;

		Common::FSNode file(Common::Path(QuickTimePixelFiles::referenceFolder() + "/fixmath/matrix.bin", '/'));
		Common::SeekableReadStream *stream = file.createReadStream();
		if (!stream)
			return;

		uint checked[kOperations] = { 0 };
		uint failed[kOperations] = { 0 };
		while (!stream->eos()) {
			uint32 operation = stream->readUint32LE();
			if (stream->eos())
				break;

			if (operation >= kOperations) {
				TS_FAIL("unknown record in matrix.bin");
				break;
			}

			checked[operation]++;
			if (!checkRecord(operation, stream))
				failed[operation]++;
		}

		delete stream;

		uint failures = 0;
		for (uint i = 1; i < kOperations; i++) {
			failures += failed[i];
			if (failed[i])
				TS_WARN(Common::String::format("matrix operation %u: %u of %u records differ from the reference", i, failed[i], checked[i]).c_str());
		}

		TS_ASSERT_EQUALS(failures, 0u);
		TS_ASSERT(checked[kType] > 0 && checked[kConcat] > 0 && checked[kInverse] > 0);
	}

	// matrix_legacy.bin: the product of the legacy releases for random matrices. Each record is the
	// release (120 for 1.1, 121 for 2.01, 122 for 2.12), the two matrices, their product and the
	// product when it is written over the first matrix.
	void test_legacy_product_against_the_reference_vectors() {
		if (!_files.installed())
			return;

		Common::FSNode file(Common::Path(QuickTimePixelFiles::referenceFolder() + "/fixmath/matrix_legacy.bin", '/'));
		Common::SeekableReadStream *stream = file.createReadStream();
		if (!stream)
			return;

		uint checked[3] = { 0 }, failed[3] = { 0 };
		while (!stream->eos()) {
			uint32 release = stream->readUint32LE() - 120;
			if (stream->eos() || release >= 3)
				break;

			QuickTime::Matrix first = readMatrix(stream);
			QuickTime::Matrix second = readMatrix(stream);
			QuickTime::Matrix expected = readMatrix(stream);
			QuickTime::Matrix expectedOverFirst = readMatrix(stream);

			QuickTime::Matrix product;
			QuickTime::matrixMultiply(product, first, second);
			QuickTime::Matrix overFirst = first;
			QuickTime::matrixMultiply(overFirst, overFirst, second);

			checked[release]++;
			if (!QuickTime::matrixEqual(product, expected) || !QuickTime::matrixEqual(overFirst, expectedOverFirst))
				failed[release]++;
		}

		delete stream;
		for (int i = 0; i < 3; i++) {
			TS_ASSERT(checked[i] > 0);
			TS_ASSERT_EQUALS(failed[i], 0u);
		}
	}

private:
	enum Operation {
		kType = 1,
		kConcat,
		kInverse,
		kPoints,
		kRect,
		kTranslate,
		kScale,
		kSkew,
		kMap,
		kUnused,
		kEqual,
		kOperations
	};

	QuickTimePixelFiles::FileSystem _files;

	static QuickTime::Matrix readMatrix(Common::SeekableReadStream *stream) {
		QuickTime::Matrix m;
		for (int row = 0; row < 3; row++) {
			for (int column = 0; column < 3; column++)
				m.m[row][column] = (QuickTime::Fixed)stream->readUint32LE();
		}

		return m;
	}

	static int16 readInt16(Common::SeekableReadStream *stream) {
		return (int16)stream->readUint32LE();
	}

	static bool checkRecord(uint32 operation, Common::SeekableReadStream *stream) {
		switch (operation) {
		case kType: {
			QuickTime::Matrix matrix = readMatrix(stream);
			return (uint32)QuickTime::matrixType(matrix) == stream->readUint32LE();
		}
		case kConcat: {
			QuickTime::Matrix source = readMatrix(stream);
			QuickTime::Matrix destination = readMatrix(stream);
			QuickTime::Matrix expected = readMatrix(stream);
			QuickTime::matrixConcat(source, destination);
			return QuickTime::matrixEqual(destination, expected);
		}
		case kInverse: {
			QuickTime::Matrix source = readMatrix(stream);
			int32 status = (int32)stream->readUint32LE();
			QuickTime::Matrix expected = readMatrix(stream);
			QuickTime::Matrix inverse;
			memset(&inverse, 0, sizeof(inverse));
			int result = QuickTime::matrixInverse(source, inverse);
			return result == status && QuickTime::matrixEqual(inverse, expected);
		}
		case kPoints:
			return checkPoints(stream);
		case kRect:
			return checkRect(stream);
		case kTranslate: {
			QuickTime::Matrix matrix = readMatrix(stream);
			QuickTime::Fixed horizontal = (QuickTime::Fixed)stream->readUint32LE();
			QuickTime::Fixed vertical = (QuickTime::Fixed)stream->readUint32LE();
			QuickTime::Matrix expected = readMatrix(stream);
			QuickTime::matrixTranslate(matrix, horizontal, vertical);
			return QuickTime::matrixEqual(matrix, expected);
		}
		case kScale:
		case kSkew: {
			QuickTime::Matrix matrix = readMatrix(stream);
			QuickTime::Fixed first = (QuickTime::Fixed)stream->readUint32LE();
			QuickTime::Fixed second = (QuickTime::Fixed)stream->readUint32LE();
			QuickTime::Fixed aboutX = (QuickTime::Fixed)stream->readUint32LE();
			QuickTime::Fixed aboutY = (QuickTime::Fixed)stream->readUint32LE();
			QuickTime::Matrix expected = readMatrix(stream);
			if (operation == kScale)
				QuickTime::matrixScale(matrix, first, second, aboutX, aboutY);
			else
				QuickTime::matrixSkew(matrix, first, second, aboutX, aboutY);

			return QuickTime::matrixEqual(matrix, expected);
		}
		case kMap: {
			QuickTime::Matrix matrix = readMatrix(stream);
			int16 left = readInt16(stream), top = readInt16(stream), right = readInt16(stream), bottom = readInt16(stream);
			Common::Rect source(left, top, right, bottom);
			left = readInt16(stream), top = readInt16(stream), right = readInt16(stream), bottom = readInt16(stream);
			Common::Rect destination(left, top, right, bottom);
			QuickTime::Matrix mapped = readMatrix(stream);
			QuickTime::Matrix fromRects = readMatrix(stream);

			QuickTime::matrixMap(matrix, source, destination);
			QuickTime::Matrix built;
			QuickTime::matrixFromRects(built, source, destination);
			return QuickTime::matrixEqual(matrix, mapped) && QuickTime::matrixEqual(built, fromRects);
		}
		case kEqual: {
			QuickTime::Matrix first = readMatrix(stream);
			QuickTime::Matrix second = readMatrix(stream);
			bool expected = (stream->readUint32LE() & 0xFF) != 0;
			return QuickTime::matrixEqual(first, second) == expected;
		}
		default:
			return true;
		}
	}

	static bool checkPoints(Common::SeekableReadStream *stream) {
		QuickTime::Matrix matrix = readMatrix(stream);
		uint32 count = stream->readUint32LE();
		QuickTime::Fixed points[8], expected[8];
		for (int i = 0; i < 8; i++)
			points[i] = (QuickTime::Fixed)stream->readUint32LE();

		int16 status = (int16)stream->readUint32LE();
		for (int i = 0; i < 8; i++)
			expected[i] = (QuickTime::Fixed)stream->readUint32LE();

		int result = QuickTime::transformPoints(matrix, points, count);
		return (int16)result == status && memcmp(points, expected, sizeof(points)) == 0;
	}

	static bool checkRect(Common::SeekableReadStream *stream) {
		QuickTime::Matrix matrix = readMatrix(stream);
		int16 left = readInt16(stream), top = readInt16(stream), right = readInt16(stream), bottom = readInt16(stream);
		bool exact = (stream->readUint32LE() & 0xFF) != 0;
		int16 expectedLeft = readInt16(stream), expectedTop = readInt16(stream);
		int16 expectedRight = readInt16(stream), expectedBottom = readInt16(stream);
		QuickTime::Fixed expectedQuad[8], quad[8];
		for (int i = 0; i < 8; i++)
			expectedQuad[i] = (QuickTime::Fixed)stream->readUint32LE();

		Common::Rect rect(left, top, right, bottom);
		memset(quad, 0, sizeof(quad));
		bool result = QuickTime::transformRect(matrix, rect, quad);
		return result == exact && rect.left == expectedLeft && rect.top == expectedTop && rect.right == expectedRight &&
			rect.bottom == expectedBottom && memcmp(quad, expectedQuad, sizeof(quad)) == 0;
	}
};
