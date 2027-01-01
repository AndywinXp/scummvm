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

#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/api.h"
#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/matrix.h"

namespace QuickTimeApiIcmTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;

// The runtime of a release and its layer.
struct Release {
	Runtime *runtime;

	explicit Release(Version version) {
		Options options;
		options.display = DisplayModel::forDepth(32);
		runtime = Runtime::create(version, options);
	}

	~Release() { delete runtime; }

	Api &api() { return runtime->api(); }

	// a codec of the fake speed, which the manager owns
	ComponentID addCodec(OSType type, OSType subType, uint16 speed, IcmFakeCodec **made = nullptr) {
		IcmFakeCodec *codec = new IcmFakeCodec(speed);
		if (made)
			*made = codec;

		ComponentInfo info;
		info.name = "fake";
		return runtime->components().registerComponent(ComponentDescription(type, subType, 0), info, codec, kRegisterOwned);
	}
};

Matrix identity() {
	Matrix matrix;
	matrixIdentity(matrix);
	return matrix;
}

Matrix translation(int x, int y) {
	Matrix matrix = identity();
	matrixTranslate(matrix, x << 16, y << 16);
	return matrix;
}

Matrix scaling(Fixed x, Fixed y) {
	Matrix matrix = identity();
	matrixScale(matrix, x, y, 0, 0);
	return matrix;
}

// a matrix that turns a point a quarter of a turn
Matrix turn() {
	Matrix matrix = identity();
	matrix.m[0][0] = 0;
	matrix.m[0][1] = 0x10000;
	matrix.m[1][0] = -0x10000;
	matrix.m[1][1] = 0;
	return matrix;
}

} // End of namespace QuickTimeApiIcmTest

// The Image Compression Manager calls of the layer: the codecs, the pixel formats and the matrices.
class QuickTimeApiIcmTestSuite : public CxxTest::TestSuite {
	QuickTimeVrGlueTest::GlueWorld *_world;

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void test_the_version_of_the_image_compression_manager() {
		using namespace QuickTimeApiIcmTest;
		static const Version releases[] = {kVersion3_0, kVersion4_12, kVersion5_02};
		static const int32 expected[] = {19, 19, 20};
		for (uint r = 0; r < 3; r++) {
			Release release(releases[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			int32 version = 0;
			TS_ASSERT_EQUALS(release.api().codecManagerVersion(&version), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(version, expected[r]);
			TS_ASSERT_EQUALS(release.api().codecManagerVersion(nullptr), (OSErr)kNoErr);
		}
	}

	void test_a_codec_tells_what_it_is() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			CodecInfo info;
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, MKTAG('z', 'z', 'c', 'd'), 0), (OSErr)kNoCodecErr);
			TS_ASSERT_EQUALS(api.getCodecInfo(nullptr, MKTAG('z', 'z', 'c', 'd'), 0), (OSErr)kParamErr);

			IcmFakeCodec *codec = nullptr;
			const ComponentID id = release.addCodec(kImageCodecComponentType, MKTAG('z', 'z', 'c', 'd'), 77, &codec);
			TS_ASSERT(id != 0);
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, MKTAG('z', 'z', 'c', 'd'), 0), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(info.decompressionSpeed, 77u);

			// the instance that answered is closed again
			TS_ASSERT_EQUALS(codec->opened(), 1);
			TS_ASSERT_EQUALS(codec->closed(), 1);

			// the component may be named; a type of 0 names no codec
			info.decompressionSpeed = 0;
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, MKTAG('z', 'z', 'c', 'd'), id), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(info.decompressionSpeed, 77u);
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, 0, 0), (OSErr)kNoCodecErr);

			// a codec that fails to answer: the search goes on as a compressor and finds none, and
			// the named component is asked again
			codec->setInfoResult(kCodecErr);
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, MKTAG('z', 'z', 'c', 'd'), 0), (OSErr)kNoCodecErr);
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, MKTAG('z', 'z', 'c', 'd'), id), (OSErr)kCodecErr);
		}
	}

	void test_a_compressor_answers_when_there_is_no_decompressor() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			TS_ASSERT(release.addCodec(MKTAG('i', 'm', 'c', 'o'), MKTAG('z', 'z', 'c', 'o'), 33) != 0);
			CodecInfo info;
			TS_ASSERT_EQUALS(api.getCodecInfo(&info, MKTAG('z', 'z', 'c', 'o'), 0), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(info.decompressionSpeed, 33u);
		}
	}

	void test_the_compressor_and_the_decompressor_of_a_codec_type_are_found() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			const OSType cType = MKTAG('z', 'z', 'f', 'c');
			ComponentID compressor = 1;
			ComponentID decompressor = 1;
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, &compressor, &decompressor), (OSErr)kNoCodecErr);
			TS_ASSERT_EQUALS(compressor, 0u);
			TS_ASSERT_EQUALS(decompressor, 0u);

			// the decompressor alone is a codec that is found
			const ComponentID decoder = release.addCodec(kImageCodecComponentType, cType, 10);
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, &compressor, &decompressor), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(compressor, 0u);
			TS_ASSERT_EQUALS(decompressor, decoder);

			// with no decompressor to ask for, the compressor decides
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, nullptr, &decompressor), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, &compressor, nullptr), (OSErr)kNoCodecErr);
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, nullptr, nullptr), (OSErr)kNoCodecErr);

			const ComponentID encoder = release.addCodec(MKTAG('i', 'm', 'c', 'o'), cType, 10);
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, &compressor, &decompressor), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(compressor, encoder);
			TS_ASSERT_EQUALS(decompressor, decoder);
			TS_ASSERT_EQUALS(api.findCodec(cType, 0, &compressor, nullptr), (OSErr)kNoErr);

			// a codec that is named is the one that the search goes on from: there is no other after it
			TS_ASSERT_EQUALS(api.findCodec(cType, decoder, &compressor, &decompressor), (OSErr)kNoCodecErr);
			TS_ASSERT_EQUALS(decompressor, 0u);
			TS_ASSERT_EQUALS(compressor, 0u);
		}
	}

	void test_the_depth_of_a_pixel_format_of_the_release() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel32ARGB), 32);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel24RGB), 24);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel16BE555), 16);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel8Indexed), 8);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel1Mono), 1);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(MKTAG('n', 'o', 'n', 'e')), 0);

			// the tables of the releases differ in three formats
			const bool modern = modernAt(r) >= kVersion4_12;
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel2vuy), modern ? 16 : 0);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel16BE5551), modern ? 16 : 0);
			TS_ASSERT_EQUALS(api.qtGetPixelSize(kPixel32Cmyk), modern ? 0 : 32);
		}
	}

	void test_a_matrix_takes_a_quadrilateral_onto_another() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 1; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			const Fixed square[8] = {0, 0, 16 << 16, 0, 16 << 16, 16 << 16, 0, 16 << 16};
			const Fixed moved[8] = {10 << 16, 20 << 16, 26 << 16, 20 << 16, 26 << 16, 36 << 16, 10 << 16, 36 << 16};
			Matrix matrix = identity();
			TS_ASSERT_EQUALS(api.quadToQuadMatrix(square, moved, &matrix), (OSErr)kNoErr);

			Matrix expected;
			matrixFromQuads(expected, square, moved);
			TS_ASSERT(matrixEqual(matrix, expected));

			// the corners of the first quadrilateral go to the corners of the second one
			Fixed corners[8];
			for (uint i = 0; i < 8; i++)
				corners[i] = square[i];

			TS_ASSERT_EQUALS(api.transformFixedPoints(&matrix, corners, 4), (OSErr)0);
			for (uint i = 0; i < 8; i++)
				TS_ASSERT(corners[i] - moved[i] > -0x100 && corners[i] - moved[i] < 0x100);

			TS_ASSERT_EQUALS(api.quadToQuadMatrix(nullptr, moved, &matrix), (OSErr)kParamErr);
			TS_ASSERT_EQUALS(api.quadToQuadMatrix(square, nullptr, &matrix), (OSErr)kParamErr);
			TS_ASSERT_EQUALS(api.quadToQuadMatrix(square, moved, nullptr), (OSErr)kParamErr);
		}
	}

	void test_the_type_of_a_matrix() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < kTestedReleases(); r++) {
			Release release(releaseAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			Matrix matrix;
			api.setIdentityMatrix(&matrix);
			TS_ASSERT(matrixEqual(matrix, identity()));
			TS_ASSERT_EQUALS(api.getMatrixType(&matrix), 0);
			TS_ASSERT_EQUALS(api.getMatrixType(nullptr), 0);

			api.translateMatrix(&matrix, 3 << 16, 4 << 16);
			TS_ASSERT_EQUALS(api.getMatrixType(&matrix), 1);
			TS_ASSERT_EQUALS(matrix.m[2][0], 3 << 16);
			TS_ASSERT_EQUALS(matrix.m[2][1], 4 << 16);

			api.scaleMatrix(&matrix, 0x20000, 0x20000, 0, 0);
			TS_ASSERT_EQUALS(api.getMatrixType(&matrix), 3);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x20000);
			TS_ASSERT_EQUALS(matrix.m[2][0], 6 << 16);
			TS_ASSERT_EQUALS(matrix.m[2][1], 8 << 16);

			Matrix scaled = identity();
			api.scaleMatrix(&scaled, 0x20000, 0x30000, 0, 0);
			TS_ASSERT_EQUALS(api.getMatrixType(&scaled), 2);

			Matrix skewed = identity();
			api.skewMatrix(&skewed, 0x8000, 0, 0, 0);
			TS_ASSERT_EQUALS(api.getMatrixType(&skewed), 4);
			TS_ASSERT_EQUALS(skewed.m[1][0], 0x8000);
			api.translateMatrix(&skewed, 1 << 16, 1 << 16);
			TS_ASSERT_EQUALS(api.getMatrixType(&skewed), 5);

			Matrix perspective = identity();
			perspective.m[0][2] = 0x100000;
			TS_ASSERT_EQUALS(api.getMatrixType(&perspective), 6);

			// a scale about a point keeps the point where it is
			Matrix about = identity();
			api.scaleMatrix(&about, 0x20000, 0x20000, 5 << 16, 5 << 16);
			TS_ASSERT_EQUALS(about.m[2][0], -(5 << 16));
			TS_ASSERT_EQUALS(about.m[2][1], -(5 << 16));

			// a null matrix is left alone
			api.translateMatrix(nullptr, 1, 1);
			api.scaleMatrix(nullptr, 1, 1, 0, 0);
			api.skewMatrix(nullptr, 1, 1, 0, 0);
		}
	}

	void test_matrices_are_copied_and_compared() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < kTestedReleases(); r++) {
			Release release(releaseAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			const Matrix moved = translation(7, 9);
			Matrix copy = identity();
			TS_ASSERT(!api.equalMatrix(&moved, &copy));
			api.copyMatrix(&moved, &copy);
			TS_ASSERT(api.equalMatrix(&moved, &copy));
			api.copyMatrix(&copy, &copy);
			TS_ASSERT(api.equalMatrix(&moved, &copy));

			// a matrix that is not there is the identity
			const Matrix one = identity();
			TS_ASSERT(api.equalMatrix(nullptr, &one));
			TS_ASSERT(api.equalMatrix(&one, nullptr));
			TS_ASSERT(api.equalMatrix(nullptr, nullptr));
			TS_ASSERT(!api.equalMatrix(nullptr, &moved));
			TS_ASSERT(!api.equalMatrix(&moved, nullptr));
		}
	}

	void test_points_go_through_a_matrix() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			Fixed points[4] = {1 << 16, 2 << 16, 3 << 16, 4 << 16};
			const Matrix moved = translation(10, 20);
			TS_ASSERT_EQUALS(api.transformFixedPoints(&moved, points, 2), (OSErr)0);
			TS_ASSERT_EQUALS(points[0], 11 << 16);
			TS_ASSERT_EQUALS(points[1], 22 << 16);
			TS_ASSERT_EQUALS(points[2], 13 << 16);
			TS_ASSERT_EQUALS(points[3], 24 << 16);

			// the whole points: the scale of one and a half rounds the half up
			Common::Point whole[2] = {Common::Point(3, 4), Common::Point(1, 1)};
			const Matrix scaled = scaling(0x18000, 0x20000);
			TS_ASSERT_EQUALS(api.transformPoints(&scaled, whole, 2), (OSErr)0);
			TS_ASSERT_EQUALS(whole[0].x, 5);
			TS_ASSERT_EQUALS(whole[0].y, 8);
			TS_ASSERT_EQUALS(whole[1].x, 2);
			TS_ASSERT_EQUALS(whole[1].y, 2);

			// a perspective matrix that puts a point behind the viewer fails
			Matrix perspective = identity();
			perspective.m[2][2] = 0;
			Fixed point[2] = {1 << 16, 1 << 16};
			TS_ASSERT_EQUALS(api.transformFixedPoints(&perspective, point, 1), (OSErr)-1);
			Common::Point whole1(1, 1);
			TS_ASSERT_EQUALS(api.transformPoints(&perspective, &whole1, 1), (OSErr)-1);
			TS_ASSERT_EQUALS(api.transformPoints(&perspective, &whole1, 0), (OSErr)0);
		}
	}

	void test_a_rectangle_goes_through_a_matrix() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < kTestedReleases(); r++) {
			Release release(releaseAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			Common::Rect rect(0, 0, 10, 20);
			const Matrix moved = translation(5, 6);
			TS_ASSERT(api.transformRect(&moved, &rect, nullptr));
			TS_ASSERT(rect == Common::Rect(5, 6, 15, 26));

			rect = Common::Rect(1, 2, 11, 22);
			const Matrix stretched = scaling(0x20000, 0x8000);
			TS_ASSERT(api.transformRect(&stretched, &rect, nullptr));
			TS_ASSERT(rect == Common::Rect(2, 1, 22, 11));

			// a scale by a negative number: the releases before 3.0 keep the corners in their order,
			// 3.0 and later answer the rectangle that bounds the corners
			rect = Common::Rect(2, 0, 10, 20);
			const Matrix mirrored = scaling(-0x10000, 0x10000);
			api.transformRect(&mirrored, &rect, nullptr);
			if (isLegacy(releaseAt(r))) {
				TS_ASSERT_EQUALS(rect.left, -2);
				TS_ASSERT_EQUALS(rect.right, -10);
			} else {
				TS_ASSERT_EQUALS(rect.left, -10);
				TS_ASSERT_EQUALS(rect.right, -2);
			}

			TS_ASSERT_EQUALS(rect.top, 0);
			TS_ASSERT_EQUALS(rect.bottom, 20);
		}
	}

	void test_a_rectangle_that_turns_is_not_the_rectangle_that_was_asked() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			Fixed corners[8];
			Common::Rect rect(0, 0, 10, 20);
			const Matrix turned = turn();
			TS_ASSERT(!api.transformRect(&turned, &rect, corners));
			Common::Rect expected(0, 0, 10, 20);
			Fixed expectedCorners[8];
			TS_ASSERT(!transformRect(turned, expected, expectedCorners));
			TS_ASSERT(rect == expected);
			for (uint i = 0; i < 8; i++)
				TS_ASSERT_EQUALS(corners[i], expectedCorners[i]);
		}
	}

	void test_matrices_concatenate_and_invert() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < kTestedReleases(); r++) {
			Release release(releaseAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();

			// a point goes through the second matrix after the first one: the scale, then the move
			Matrix matrix = scaling(0x20000, 0x20000);
			const Matrix moved = translation(1, 2);
			api.concatMatrix(&moved, &matrix);
			TS_ASSERT_EQUALS(api.getMatrixType(&matrix), 3);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x20000);
			TS_ASSERT_EQUALS(matrix.m[2][0], 1 << 16);
			TS_ASSERT_EQUALS(matrix.m[2][1], 2 << 16);

			// the identity is the matrix that changes nothing
			Matrix same = matrix;
			const Matrix one = identity();
			api.concatMatrix(&one, &same);
			TS_ASSERT(matrixEqual(same, matrix));
		}
	}

	void test_the_inverse_of_a_matrix() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			Matrix inverse = identity();
			const Matrix moved = translation(3, 4);
			TS_ASSERT(api.inverseMatrix(&moved, &inverse));
			TS_ASSERT_EQUALS(inverse.m[2][0], -(3 << 16));
			TS_ASSERT_EQUALS(inverse.m[2][1], -(4 << 16));

			const Matrix stretched = scaling(0x20000, 0x40000);
			TS_ASSERT(api.inverseMatrix(&stretched, &inverse));
			TS_ASSERT_EQUALS(inverse.m[0][0], 0x8000);
			TS_ASSERT_EQUALS(inverse.m[1][1], 0x4000);

			// a matrix that turns comes back to where it was
			Matrix turned = turn();
			TS_ASSERT(api.inverseMatrix(&turned, &inverse));
			api.concatMatrix(&turned, &inverse);
			TS_ASSERT(matrixEqual(inverse, identity()));

			// the answer of a perspective matrix is the one of the library
			Matrix perspective = identity();
			perspective.m[0][2] = 0x100000;
			Matrix expected;
			const bool answer = matrixInverse(perspective, expected) != 0;
			TS_ASSERT_EQUALS(api.inverseMatrix(&perspective, &inverse), answer);
			TS_ASSERT(matrixEqual(inverse, expected));
		}
	}

	void test_matrices_that_map_a_rectangle_onto_another() {
		using namespace QuickTimeApiIcmTest;
		for (uint r = 0; r < 3; r++) {
			Release release(modernAt(r));
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			Matrix matrix;
			const Common::Rect small(0, 0, 10, 10);
			const Common::Rect large(0, 0, 20, 30);
			api.rectMatrix(&matrix, &small, &large);
			TS_ASSERT_EQUALS(api.getMatrixType(&matrix), 2);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x20000);
			TS_ASSERT_EQUALS(matrix.m[1][1], 0x30000);

			// mapping goes on from the matrix that was there
			Matrix moved = translation(1, 1);
			const Common::Rect whole(0, 0, 100, 100);
			const Common::Rect part(10, 10, 60, 60);
			api.mapMatrix(&moved, &whole, &part);
			TS_ASSERT_EQUALS(api.getMatrixType(&moved), 3);
			TS_ASSERT_EQUALS(moved.m[0][0], 0x8000);
			TS_ASSERT_EQUALS(moved.m[1][1], 0x8000);
			TS_ASSERT_EQUALS(moved.m[2][0], (10 << 16) + 0x8000);
			TS_ASSERT_EQUALS(moved.m[2][1], (10 << 16) + 0x8000);

			Matrix expected = translation(1, 1);
			matrixMap(expected, whole, part);
			TS_ASSERT(matrixEqual(moved, expected));
		}
	}

private:
	static uint kTestedReleases() { return 6; }

	static QuickTime::Version modernAt(uint index) {
		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return releases[index];
	}

	static QuickTime::Version releaseAt(uint index) {
		static const QuickTime::Version releases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12, QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return releases[index];
	}
};
