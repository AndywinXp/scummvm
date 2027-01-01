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
#include "graphics/managed_surface.h"

#include "test/video/quicktime/vr_cubic_reference_support.h"
#include "test/video/quicktime/vr_cubic_refs.h"
#include "video/quicktime/vr/cubic.h"
#include "video/quicktime/vr/numerics.h"

// Where a point of the picture is on the faces: against the original engine, which says for random
// points the face and the pixel of it that they show, and through the view, which reads the hot
// spot ids from faces of its own.
class QuickTimeVrCubicProjectTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrCubicTest::Generator Generator;

	static float pick(Generator &generator, double low, double high) {
		return (float)(low + (high - low) * (double)(generator.next() % 100001) / 100000.0);
	}

	static QuickTimeVr::CubicFace randomOrientation(Generator &generator) {
		QuickTimeVr::CubicFace orientation;

		orientation.w = pick(generator, -1.0, 1.0);
		orientation.x = pick(generator, -1.0, 1.0);
		orientation.y = pick(generator, -1.0, 1.0);
		orientation.z = pick(generator, -1.0, 1.0);
		orientation.centerX = pick(generator, -0.3, 0.3);
		orientation.centerY = pick(generator, -0.3, 0.3);
		orientation.aspect = pick(generator, 0.5, 2.0);
		orientation.skew = pick(generator, -0.2, 0.2);
		return orientation;
	}

	// The faces of noise, as pictures of the colours of the display and as pictures of hot spots.
	class NoiseFaces : public QuickTimeVr::TileDecoder {
	public:
		NoiseFaces(int width, int height) : _width(width), _height(height) {}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			tile.create(_width, _height, format);
			for (int y = 0; y < _height; y++) {
				for (int x = 0; x < _width; x++) {
					byte *pixel = (byte *)tile.getBasePtr(x, y);

					for (int c = 0; c < format.bytesPerPixel; c++)
						pixel[c] = QuickTimeVrCubicTest::texel((int)sample, x, y, c);
				}
			}

			return true;
		}

	private:
		int _width;
		int _height;
	};

	static Graphics::PixelFormat pictureFormat() {
		return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
	}

public:
	void testPointsShowTheFacesOfTheOriginal() {
		using namespace QuickTimeVrCubicRefs;
		using namespace QuickTimeVrCubicTest;

		for (uint g = 0; g < ARRAYSIZE(kProjectionGeometries); g++) {
			const ProjectionGeometry &geometry = kProjectionGeometries[g];
			Cube cube(QuickTimeVr::kPixelBgra32, geometry.viewWidth, geometry.viewHeight, geometry.faceWidth, geometry.faceHeight);
			Generator generator(geometry.seed);

			for (int n = 0; n < geometry.count; n++) {
				double panDegrees = (double)((int)(generator.next() % 144001) - 72000) / 100.0;
				double tiltDegrees = (double)((int)(generator.next() % 18001) - 9000) / 100.0;
				double fovDegrees = 1.0 + (double)(generator.next() % 17000) / 100.0;

				if (geometry.orientations) {
					for (int face = 0; face < 6; face++)
						cube.setOrientation(face, randomOrientation(generator));
				}

				cube.camera().setView(radians(panDegrees), radians(tiltDegrees), radians(fovDegrees));

				uint64 chain = 0xcbf29ce484222325ull;

				for (int i = 0; i < 12; i++) {
					int x = (int)(generator.next() % (uint32)(geometry.viewWidth + 20)) - 10;
					int y = (int)(generator.next() % (uint32)(geometry.viewHeight + 20)) - 10;
					int face;
					float faceX = 0.0f;
					float faceY = 0.0f;
					bool found = cube.project((float)x, (float)y, face, faceX, faceY);
					uint32 record[5] = {found ? 1u : 0u, (uint32)face, found ? bitsOf(faceX) : 0u, found ? bitsOf(faceY) : 0u, 0};

					// the byte of the pixel that the original reads at the address it answers
					if (found)
						record[4] = texel(face, QuickTimeVr::ftol32(faceX), QuickTimeVr::ftol32(faceY), 0);

					chain = hashBytes((const byte *)record, sizeof(record), chain);
				}

				TS_ASSERT_EQUALS(chain, geometry.chains[n]);
			}
		}
	}

	// The view finds the same faces and pixels, and reads the hot spot of that pixel.
	void testViewReadsTheHotSpotsOfTheFacesItProjectsTo() {
		using namespace QuickTimeVrCubicRefs;
		using namespace QuickTimeVrCubicTest;

		QuickTime::Version version = QuickTime::kVersion5_02;

		for (uint g = 0; g < ARRAYSIZE(kProjectionGeometries); g++) {
			const ProjectionGeometry &geometry = kProjectionGeometries[g];
			Cube cube(QuickTimeVr::kPixelBgra32, geometry.viewWidth, geometry.viewHeight, geometry.faceWidth, geometry.faceHeight);
			Generator generator(geometry.seed);

			for (int n = 0; n < geometry.count; n++) {
				double panDegrees = (double)((int)(generator.next() % 144001) - 72000) / 100.0;
				double tiltDegrees = (double)((int)(generator.next() % 18001) - 9000) / 100.0;
				double fovDegrees = 1.0 + (double)(generator.next() % 17000) / 100.0;
				QuickTimeVr::NodeData node;
				QuickTimeVr::PanoramaSample &sample = node.panorama;

				sample.cubic = true;
				sample.panoramaType = MKTAG('c', 'u', 'b', 'e');
				sample.minPan = 0.0f;
				sample.maxPan = 6.2831855f;
				sample.minTilt = -1.5707964f;
				sample.maxTilt = 1.5707964f;
				sample.minFieldOfView = 0.017453292f;
				sample.maxFieldOfView = 3.0f;
				sample.defaultFieldOfView = 1.0f;
				sample.scene.trackId = 1;
				sample.scene.tileWidth = geometry.faceWidth;
				sample.scene.tileHeight = geometry.faceHeight;
				sample.hotSpots.trackId = 2;
				sample.hotSpots.tileWidth = geometry.faceWidth;
				sample.hotSpots.tileHeight = geometry.faceHeight;

				if (geometry.orientations) {
					for (int face = 0; face < 6; face++) {
						QuickTimeVr::CubicFace orientation = randomOrientation(generator);

						cube.setOrientation(face, orientation);
						sample.faces.push_back(orientation);
					}
				}

				cube.camera().setView(radians(panDegrees), radians(tiltDegrees), radians(fovDegrees));

				NoiseFaces decoder(geometry.faceWidth, geometry.faceHeight);
				QuickTimeVr::CubicView view(version, node);

				TS_ASSERT(view.load(decoder, pictureFormat()));
				view.setViewSize(geometry.viewWidth, geometry.viewHeight);
				view.setFieldOfView(radians(fovDegrees));
				view.setTilt(radians(tiltDegrees));
				view.setPan(radians(panDegrees));

				for (int i = 0; i < 12; i++) {
					int x = (int)(generator.next() % (uint32)(geometry.viewWidth + 20)) - 10;
					int y = (int)(generator.next() % (uint32)(geometry.viewHeight + 20)) - 10;
					int face;
					float faceX = 0.0f;
					float faceY = 0.0f;
					bool found = cube.project((float)x, (float)y, face, faceX, faceY);
					uint viewFace = 99;
					Common::Point facePoint;
					bool viewFound = view.projectToFace(Common::Point(x, y), viewFace, facePoint);

					TS_ASSERT_EQUALS(viewFound, found);
					if (found && viewFound) {
						TS_ASSERT_EQUALS((int)viewFace, face);
						TS_ASSERT_EQUALS(facePoint.x, QuickTimeVr::ftol32(faceX));
						TS_ASSERT_EQUALS(facePoint.y, QuickTimeVr::ftol32(faceY));
					}

					uint32 expected = found ? texel(face, QuickTimeVr::ftol32(faceX), QuickTimeVr::ftol32(faceY), 0) : 0;

					TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(x, y)), expected);
				}
			}
		}
	}
};
