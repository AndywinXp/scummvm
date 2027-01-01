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

#include "test/video/quicktime/vr_cubic_reference_support.h"
#include "video/quicktime/vr/cubic_camera.h"
#include "video/quicktime/vr/cubic_math.h"
#include "video/quicktime/vr/cubic_raster.h"

// The parts that draw a cube, with answers that can be worked out by hand: the clipper, the choice
// of the way to take a pixel, the run of pixels of a row, and a cube that is looked at straight on,
// which shows its face as it is.
class QuickTimeVrCubicRasterTestSuite : public CxxTest::TestSuite {
	// A row of texels of one byte each, and a run of pixels over it that moves a fixed step of the
	// position at every pixel.
	static void drawRun(const QuickTimeVr::CubicKernel &kernel, const byte *texels, int width, int32 firstPosition, int32 step, int count, byte *out) {
		QuickTimeVr::CubicSpan span;

		span.source = texels;
		span.rowBytes = width * kernel.bytes;
		span.textureWidth = width;
		span.textureHeight = 1;
		span.spanScale = 0;
		span.bias = kernel.bias;
		span.dest = out;
		span.pixelsLeft = count;
		span.dudx = step;
		span.u = firstPosition;
		span.dvdx = 0;
		span.v = 0;
		span.dwdx = 0;
		span.w = 0x1000000;
		span.segmentLength = 0;
		QuickTimeVr::cubicDrawSpan(kernel, span);
	}

public:
	void testKernelsByLayoutAndSampling() {
		using namespace QuickTimeVr;

		CubicKernel kernel;

		// Every layout copies the nearest pixel, rounded to the nearest.
		static const PixelKind kinds[] = {kPixelRgb555Le, kPixelRgb565Le, kPixelRgb555Be, kPixelRgb24, kPixelBgr24,
		                                  kPixelBgra32, kPixelRgba32, kPixelArgb32, kPixelAbgr32};

		for (uint i = 0; i < ARRAYSIZE(kinds); i++) {
			TS_ASSERT(cubicChooseKernel(kinds[i], kSamplingNearest, kernel));
			TS_ASSERT_EQUALS(kernel.bytes, bytesPerPixel(kinds[i]));
			TS_ASSERT(!kernel.blend);
			TS_ASSERT_EQUALS(kernel.bias, 0x8000);

			// At the quality that blends, the pixel is taken a thirty-second early so that a weight
			// rounds to the nearest sixteenth.
			TS_ASSERT(cubicChooseKernel(kinds[i], kSamplingBilinear, kernel));
			TS_ASSERT(kernel.blend);
			TS_ASSERT_EQUALS(kernel.bias, 2048);
		}

		// An indexed layout has nothing to blend and no other rounding.
		for (int sampling = kSamplingNearest; sampling <= kSamplingNearestHigh; sampling++) {
			TS_ASSERT(cubicChooseKernel(kPixelIndexed8, (CubicSampling)sampling, kernel));
			TS_ASSERT(!kernel.blend);
			TS_ASSERT_EQUALS(kernel.bias, 0x8000);
			TS_ASSERT_EQUALS(kernel.bytes, 1);
		}

		// The highest quality copies with the rounding of a hundred and twenty-eighth, except for
		// the layouts that the original has no copy for.
		TS_ASSERT(cubicChooseKernel(kPixelBgra32, kSamplingNearestHigh, kernel));
		TS_ASSERT(!kernel.blend);
		TS_ASSERT_EQUALS(kernel.bias, 512);
		TS_ASSERT(cubicChooseKernel(kPixelRgb565Le, kSamplingNearestHigh, kernel));
		TS_ASSERT_EQUALS(kernel.bias, 512);
		TS_ASSERT(!cubicChooseKernel(kPixelArgb32, kSamplingNearestHigh, kernel));
		TS_ASSERT(!cubicChooseKernel(kPixelAbgr32, kSamplingNearestHigh, kernel));
		TS_ASSERT(!cubicChooseKernel(kPixelRgb565Be, kSamplingNearest, kernel));
		TS_ASSERT(!cubicChooseKernel(kPixelNone, kSamplingNearest, kernel));
	}

	// A run that is too short to be cut places every pixel at its exact position.
	void testNearestPixelIsTheRoundedPosition() {
		using namespace QuickTimeVr;

		const byte texels[8] = {10, 20, 30, 40, 50, 60, 70, 80};
		byte out[4];
		CubicKernel kernel;

		cubicChooseKernel(kPixelIndexed8, kSamplingNearest, kernel);

		// The positions 0.4, 0.9, 1.4 and 1.9 of a texel are the texels 0, 1, 1 and 2: a position
		// is the middle of its texel plus a half.
		drawRun(kernel, texels, 8, 0x6666, 0x8000, 4, out);
		TS_ASSERT_EQUALS(out[0], 10);
		TS_ASSERT_EQUALS(out[1], 20);
		TS_ASSERT_EQUALS(out[2], 20);
		TS_ASSERT_EQUALS(out[3], 30);

		// The rounding of the highest quality is a hundred and twenty-eighth of a texel, not a
		// half.
		cubicChooseKernel(kPixelRgb24, kSamplingNearestHigh, kernel);
		TS_ASSERT_EQUALS(kernel.bias, 512);
		byte rgb[12];
		byte texels24[24];

		for (int i = 0; i < 24; i++)
			texels24[i] = (byte)(10 * (i / 3 + 1) + i % 3);

		drawRun(kernel, texels24, 8, 0x8000, 0x10000, 4, rgb);
		TS_ASSERT_EQUALS(rgb[0], 10);
		TS_ASSERT_EQUALS(rgb[3], 20);
		TS_ASSERT_EQUALS(rgb[6], 30);
		TS_ASSERT_EQUALS(rgb[9], 40);
	}

	// Two sixteenths of the way to the next pixel: (14 * a + 2 * b + 8) / 16 for every channel of a
	// layout whose channels are bytes.
	void testBlendWeightsAreSixteenths() {
		using namespace QuickTimeVr;

		const byte texels[8] = {0, 255, 0, 0, 200, 100, 0, 0};
		byte out[4];
		CubicKernel kernel;

		cubicChooseKernel(kPixelBgra32, kSamplingBilinear, kernel);

		// The position 2/16 of a texel, less the bias that is added back: the blend weight is the
		// sixteenths of the position.
		byte texels32[16];

		for (int i = 0; i < 16; i++)
			texels32[i] = texels[i % 8];

		// first pixel (0, 255, 0, 0) and second (200, 100, 0, 0): row of 2 pixels, only one row in
		// the picture
		byte row[12] = {0, 255, 0, 0, 200, 100, 0, 0, 0, 0, 0, 0};

		drawRun(kernel, row, 3, 0x2000 - kernel.bias, 0, 1, out);
		TS_ASSERT_EQUALS(out[0], (14 * 0 + 2 * 200 + 8) / 16);
		TS_ASSERT_EQUALS(out[1], (14 * 255 + 2 * 100 + 8) / 16);
		TS_ASSERT_EQUALS(out[2], 0);
		TS_ASSERT_EQUALS(out[3], 0);

		// the weight 8/16 is the mean, rounded up from a half
		drawRun(kernel, row, 3, 0x8000 - kernel.bias, 0, 1, out);
		TS_ASSERT_EQUALS(out[0], 100);
		TS_ASSERT_EQUALS(out[1], 178);
	}

	void testClipKeepsAPolygonThatIsInside() {
		using namespace QuickTimeVr;

		CubicVertex vertices[kCubicMaxVertices];
		int count = 4;

		vertices[0].x = 2.0f;
		vertices[0].y = 2.0f;
		vertices[1].x = 2.0f;
		vertices[1].y = 8.0f;
		vertices[2].x = 8.0f;
		vertices[2].y = 8.0f;
		vertices[3].x = 8.0f;
		vertices[3].y = 2.0f;
		for (int i = 0; i < 4; i++)
			vertices[i].w = 1.0f;

		cubicClipPolygon(vertices, count, 10, 10);
		TS_ASSERT_EQUALS(count, 4);
		TS_ASSERT_DELTA(vertices[0].x, 2.0f, 1e-5f);
		TS_ASSERT_DELTA(vertices[2].y, 8.0f, 1e-5f);

		// a polygon beyond the picture is gone
		count = 4;
		for (int i = 0; i < 4; i++) {
			vertices[i].x += 20.0f;
			vertices[i].w = 1.0f;
		}

		vertices[0].x = 22.0f;
		vertices[1].x = 22.0f;
		vertices[2].x = 28.0f;
		vertices[3].x = 28.0f;
		cubicClipPolygon(vertices, count, 10, 10);
		TS_ASSERT_EQUALS(count, 0);
	}

	// The picture is the rectangle from -0.5 to the width less a half: a polygon that goes past a
	// side is cut there.
	void testClipCutsAtTheSidesOfThePicture() {
		using namespace QuickTimeVr;

		CubicVertex vertices[kCubicMaxVertices];
		int count = 4;

		vertices[0].x = 2.0f;
		vertices[0].y = 2.0f;
		vertices[1].x = 2.0f;
		vertices[1].y = 8.0f;
		vertices[2].x = 14.0f;
		vertices[2].y = 8.0f;
		vertices[3].x = 14.0f;
		vertices[3].y = 2.0f;
		for (int i = 0; i < 4; i++)
			vertices[i].w = 1.0f;

		cubicClipPolygon(vertices, count, 10, 10);
		TS_ASSERT_EQUALS(count, 4);

		float largest = -100.0f;

		for (int i = 0; i < count; i++) {
			TS_ASSERT_DELTA(vertices[i].w, 1.0f, 1e-5f);
			largest = MAX(largest, vertices[i].x / vertices[i].w);
		}

		TS_ASSERT_DELTA(largest, 9.5f, 1e-4f);

		// a corner of the polygon goes into the picture from behind the eye: the corners with a
		// negative w are cut away
		count = 4;
		vertices[0].x = 1.0f;
		vertices[0].y = 1.0f;
		vertices[0].w = 1.0f;
		vertices[1].x = 1.0f;
		vertices[1].y = 8.0f;
		vertices[1].w = 1.0f;
		vertices[2].x = -8.0f;
		vertices[2].y = 8.0f;
		vertices[2].w = -1.0f;
		vertices[3].x = -8.0f;
		vertices[3].y = 1.0f;
		vertices[3].w = -1.0f;
		cubicClipPolygon(vertices, count, 10, 10);
		TS_ASSERT(count >= 3);
		for (int i = 0; i < count; i++)
			TS_ASSERT(vertices[i].w > 0.0f);
	}

	// A face that is seen as the picture shows it, at the 90 degrees that it spans, has two edges
	// that run from the top of the picture to its bottom.
	void testAFaceThatFillsThePictureHasTwoEdges() {
		using namespace QuickTimeVr;

		QuickTimeVrCubicTest::Cube cube(kPixelBgra32, 64, 64, 64, 64);

		cube.camera().setView(0.0f, 0.0f, QuickTimeVrCubicTest::radians(90.0));

		CubicMatrix view;

		cube.camera().viewMatrix(view);

		CubicFace orientation;
		CubicMatrix inverse;
		CubicMatrix projection;

		cubicFaceMatrix(64, 64, orientation, inverse);
		cubicMultiply(inverse, view, projection);

		// the matrix maps a pixel of the picture to the same pixel of the face
		static const float identity[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};

		for (int i = 0; i < 9; i++)
			TS_ASSERT_DELTA(projection.m[i], identity[i], 1e-5f);

		CubicTexture texture;
		CubicFaceSetup setup;
		CubicEdge edges[kCubicMaxVertices];
		byte pixels[65 * 65 * 4] = {0};

		texture.pixels = pixels;
		texture.rowBytes = 65 * 4;
		texture.width = 64;
		texture.height = 64;

		int count = cubicBuildEdges(texture, projection, 64, 64, 3, setup, edges);

		TS_ASSERT_EQUALS(count, 2);
		for (int i = 0; i < count; i++) {
			TS_ASSERT_EQUALS(edges[i].owner, 3);
			TS_ASSERT_EQUALS(edges[i].row, 0);
			TS_ASSERT_EQUALS(edges[i].endRow, 64);
		}

		// one runs down the left side and the other down the right one, at the last pixel of the
		// face
		int left = edges[0].x < edges[1].x ? 0 : 1;

		TS_ASSERT_EQUALS(edges[left].x, 0);
		TS_ASSERT_EQUALS(edges[left].dx, 0);
		TS_ASSERT_EQUALS(edges[1 - left].x >> 16, 63);
		TS_ASSERT_EQUALS(edges[1 - left].dx, 0);

		// a face behind the camera is not drawn
		cube.camera().setView(QuickTimeVrCubicTest::radians(180.0), 0.0f, QuickTimeVrCubicTest::radians(90.0));
		cube.camera().viewMatrix(view);
		cubicMultiply(inverse, view, projection);
		TS_ASSERT_EQUALS(cubicBuildEdges(texture, projection, 64, 64, 0, setup, edges), 0);
	}

	// A cube that is looked at along a pan of a quarter turn at the 90 degrees that a face spans
	// shows that face as it is, pixel for pixel, whatever the layout, with the faces in the order
	// that goes round: the front, the one on the right (pan 90), the back and the one on the left
	// (pan 270). The pixels on the edges of the picture lie on the ridges between two faces and are
	// drawn by either, so only the others are compared.
	void testViewsAlongTheAxesShowTheFaces() {
		using namespace QuickTimeVr;
		using namespace QuickTimeVrCubicTest;

		static const PixelKind kinds[] = {kPixelBgra32, kPixelRgb555Le, kPixelRgb565Le, kPixelRgb24, kPixelBgr24, kPixelRgba32, kPixelIndexed8};
		static const int panDegrees[4] = {0, 90, 180, 270};
		static const int faceOfPan[4] = {0, 3, 2, 1};

		for (uint k = 0; k < ARRAYSIZE(kinds); k++) {
			int bytes = bytesPerPixel(kinds[k]);
			Cube cube(kinds[k], 48, 48, 48, 48);

			for (int p = 0; p < 4; p++) {
				for (int sampling = kSamplingNearest; sampling <= kSamplingNearestHigh; sampling++) {
					Common::Array<byte> picture;

					cube.camera().setView(radians(panDegrees[p]), 0.0f, radians(90.0));
					if (!cube.draw((CubicSampling)sampling, picture)) {
						TS_ASSERT_EQUALS(sampling, (int)kSamplingNearestHigh);
						continue;
					}

					int wrong = 0;

					for (int y = 1; y < 47; y++) {
						for (int x = 1; x < 47; x++) {
							for (int c = 0; c < bytes; c++) {
								// the top bit of a word of 5-5-5 bits is not a colour and a blend
								// does not keep it
								byte mask = (kinds[k] == kPixelRgb555Le && c == 1) ? 0x7F : 0xFF;

								if ((picture[(uint)((y * 48 + x) * bytes + c)] & mask) != (texel(faceOfPan[p], x, y, c) & mask))
									wrong++;
							}
						}
					}

					TS_ASSERT_EQUALS(wrong, 0);
				}
			}
		}
	}

	// Cameras and faces of any kind give a picture and touch nothing outside it: sizes of a pixel,
	// faces that are turned, scaled and sheared beyond reason, and views at any angle. The memory
	// checks of the runner are what answer for the picture; the colours here only have to be what a
	// face has.
	void testAnyCubeIsDrawnInsideTheMemoryOfThePicture() {
		using namespace QuickTimeVr;
		using namespace QuickTimeVrCubicTest;

		static const PixelKind kinds[] = {kPixelIndexed8, kPixelRgb555Le, kPixelRgb565Le, kPixelRgb555Be, kPixelRgb24, kPixelBgra32, kPixelArgb32};
		Generator generator(77);

		for (int n = 0; n < 300; n++) {
			PixelKind kind = kinds[generator.next() % ARRAYSIZE(kinds)];
			int viewWidth = 1 + (int)(generator.next() % 24);
			int viewHeight = 1 + (int)(generator.next() % 24);
			int faceWidth = 1 + (int)(generator.next() % 20);
			int faceHeight = 1 + (int)(generator.next() % 20);
			Cube cube(kind, viewWidth, viewHeight, faceWidth, faceHeight);
			int bytes = bytesPerPixel(kind);

			for (int face = 0; face < 6; face++) {
				CubicFace orientation;
				double scale = (double)(generator.next() % 2000) / 100.0;

				orientation.w = (float)(((int)(generator.next() % 2001) - 1000) / 1000.0 * scale);
				orientation.x = (float)(((int)(generator.next() % 2001) - 1000) / 1000.0 * scale);
				orientation.y = (float)(((int)(generator.next() % 2001) - 1000) / 1000.0 * scale);
				orientation.z = (float)(((int)(generator.next() % 2001) - 1000) / 1000.0 * scale);
				orientation.centerX = (float)(((int)(generator.next() % 2001) - 1000) / 100.0);
				orientation.centerY = (float)(((int)(generator.next() % 2001) - 1000) / 100.0);
				orientation.aspect = (float)((int)(generator.next() % 2001) / 100.0);
				orientation.skew = (float)(((int)(generator.next() % 2001) - 1000) / 100.0);
				cube.setOrientation(face, orientation);
			}

			for (int view = 0; view < 4; view++) {
				float pan = (float)(((int)(generator.next() % 200001) - 100000) / 100.0);
				float tilt = (float)(((int)(generator.next() % 2001) - 1000) / 100.0);
				float fov = (float)((int)(generator.next() % 700) / 100.0);
				Common::Array<byte> picture;

				cube.camera().setView(pan, tilt, fov);
				for (int sampling = kSamplingNearest; sampling <= kSamplingNearestHigh; sampling++) {
					cube.draw((CubicSampling)sampling, picture);
					TS_ASSERT_EQUALS(picture.size(), (uint)(viewWidth * viewHeight * bytes));
				}
			}
		}
	}

	void testNothingIsDrawnWithoutAPicture() {
		using namespace QuickTimeVr;

		CubicTarget target;
		CubicMatrix matrix;

		cubicIdentity(matrix);
		target.kind = kPixelBgra32;
		TS_ASSERT(!cubicRenderFaces(nullptr, &matrix, 0, kSamplingNearest, target));

		byte pixels[16];

		target.pixels = pixels;
		target.rowBytes = 16;
		target.width = 4;
		target.height = 1;
		target.kind = kPixelRgb565Be;
		TS_ASSERT(!cubicRenderFaces(nullptr, &matrix, 0, kSamplingNearest, target));
		target.kind = kPixelBgra32;
		TS_ASSERT(cubicRenderFaces(nullptr, &matrix, 0, kSamplingNearest, target));
	}

	void testSpanLengthOfAFaceSeenStraightOn() {
		// a gradient of the perspective division of zero gives the longest run, and the longer the
		// gradient the shorter the run
		TS_ASSERT_EQUALS(QuickTimeVr::cubicSpanLength(0.5f, 0.25f, 0.0f), 32767.0);
		TS_ASSERT(QuickTimeVr::cubicSpanLength(0.5f, 0.25f, 0.1f) > QuickTimeVr::cubicSpanLength(1.0f, 0.5f, 0.1f));
		TS_ASSERT(QuickTimeVr::cubicSpanLength(1.0f, 0.5f, 0.1f) > 0.0);
	}
};
