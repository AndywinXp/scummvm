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
#include "video/quicktime/vr/cubic_faces.h"

// The faces of a cube and the view that shows them, by what a person can work out: which face is
// where, what a face that cannot be read looks like, what the calls of the view answer, and what
// the hot spots of a cube are.
class QuickTimeVrCubicFacesTestSuite : public CxxTest::TestSuite {
	// Faces of one colour for every face, or of one hot spot id for a picture of hot spots; the
	// faces in the list are refused.
	class SolidFaces : public QuickTimeVr::TileDecoder {
	public:
		SolidFaces(int width, int height) : _width(width), _height(height), _refusals(0) {
			for (int i = 0; i < 8; i++)
				_refused[i] = false;
		}

		void refuse(uint face) {
			_refused[face] = true;
		}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			if (_refused[sample]) {
				_refusals++;
				return false;
			}

			// the face of the sample has a size of its own when it is the seventh
			int width = sample == 6 ? _width + 4 : _width;

			tile.create(width, _height, format);
			if (format.bytesPerPixel == 1)
				tile.fillRect(Common::Rect(0, 0, width, _height), sample + 1);
			else
				tile.fillRect(Common::Rect(0, 0, width, _height), format.RGBToColor(colorOf(sample)[0], colorOf(sample)[1], colorOf(sample)[2]));

			return true;
		}

		static const byte *colorOf(uint face) {
			static const byte kColors[8][3] = {{220, 40, 40}, {40, 180, 60}, {40, 80, 230}, {240, 220, 30},
			                                  {220, 40, 220}, {30, 210, 220}, {10, 10, 10}, {250, 250, 250}};

			return kColors[face];
		}

		int refusals() const { return _refusals; }

	private:
		int _width;
		int _height;
		bool _refused[8];
		int _refusals;
	};

	// A first face that is blank, and the other faces cannot be read.
	class FirstFaceOnly : public QuickTimeVr::TileDecoder {
	public:
		FirstFaceOnly(int width, int height) : _width(width), _height(height) {}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			if (sample != 0)
				return false;

			tile.create(_width, _height, format);
			return true;
		}

	private:
		int _width;
		int _height;
	};

	// Faces of noise: the pixels next to a pixel differ from it.
	class NoiseFaces : public QuickTimeVr::TileDecoder {
	public:
		explicit NoiseFaces(int size) : _size(size) {}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			tile.create(_size, _size, format);
			for (int y = 0; y < _size; y++) {
				for (int x = 0; x < _size; x++) {
					byte *pixel = (byte *)tile.getBasePtr(x, y);

					for (int c = 0; c < format.bytesPerPixel; c++)
						pixel[c] = QuickTimeVrCubicTest::texel((int)sample, x, y, c);
				}
			}

			return true;
		}

	private:
		int _size;
	};

	static Graphics::PixelFormat pictureFormat() {
		return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
	}

	static QuickTimeVr::TileSetInfo setOf(uint32 track, int size) {
		QuickTimeVr::TileSetInfo set;

		set.trackId = track;
		set.tileWidth = size;
		set.tileHeight = size;
		return set;
	}

	static void fillNode(QuickTimeVr::NodeData &node, int faceSize, bool hotSpots) {
		QuickTimeVr::PanoramaSample &sample = node.panorama;

		sample.cubic = true;
		sample.panoramaType = MKTAG('c', 'u', 'b', 'e');
		sample.minPan = 0.0f;
		sample.maxPan = 6.2831855f;
		sample.minTilt = -1.5707964f;
		sample.maxTilt = 1.5707964f;
		sample.minFieldOfView = 0.017453292f;
		sample.maxFieldOfView = 3.0f;
		sample.defaultFieldOfView = 1.5707964f;
		sample.scene = setOf(1, faceSize);
		if (hotSpots)
			sample.hotSpots = setOf(2, faceSize);
	}

	static uint32 pixelOf(const Graphics::ManagedSurface &surface, int x, int y) {
		return *(const uint32 *)surface.getBasePtr(x, y) & 0xFFFFFF;
	}

	static uint32 colorValue(uint face) {
		const byte *c = SolidFaces::colorOf(face);

		return ((uint32)c[0] << 16) | ((uint32)c[1] << 8) | c[2];
	}

public:
	void testFacesThatCannotBeReadShowAGrid() {
		SolidFaces decoder(32, 32);
		QuickTimeVr::CubicFaceSet set;
		Common::Array<QuickTimeVr::CubicFace> orientations;
		Common::Array<QuickTimeVr::CubicTexture> textures;

		decoder.refuse(2);
		decoder.refuse(5);
		TS_ASSERT(set.load(decoder, setOf(1, 32), 6, pictureFormat(), orientations));
		TS_ASSERT_EQUALS(set.count(), 6u);
		TS_ASSERT_EQUALS(decoder.refusals(), 2);
		set.textures(textures);

		// a face that was read: its colour, and a row and a column more that are zero
		const byte *face = textures[0].pixels;

		TS_ASSERT_EQUALS(textures[0].rowBytes, 33 * 4);
		TS_ASSERT_EQUALS(face[0], 40);
		TS_ASSERT_EQUALS(face[2], 220);
		TS_ASSERT_EQUALS(face[32 * 4], 0);
		TS_ASSERT_EQUALS(face[32 * textures[0].rowBytes + 8], 0);

		// the grid: the lines are four pixels apart and one pixel wide, grey on black
		const byte *grid = textures[2].pixels;

		TS_ASSERT_EQUALS(grid[0], 0xA4);
		TS_ASSERT_EQUALS(grid[1 * textures[2].rowBytes + 1 * 4 + 1], 0);
		TS_ASSERT_EQUALS(grid[1 * textures[2].rowBytes + 4 * 4 + 1], 0xA4);
		TS_ASSERT_EQUALS(grid[4 * textures[2].rowBytes + 1 * 4 + 1], 0xA4);
		TS_ASSERT_EQUALS(grid[5 * textures[2].rowBytes + 5 * 4 + 2], 0);

		// a picture of hot spots has no hot spot where a face is missing
		QuickTimeVr::CubicFaceSet hotSpots;

		TS_ASSERT(hotSpots.load(decoder, setOf(2, 32), 6, Graphics::PixelFormat::createFormatCLUT8(), orientations));
		TS_ASSERT_EQUALS(hotSpots.pixelAt(0, 5, 5), 1);
		TS_ASSERT_EQUALS(hotSpots.pixelAt(2, 5, 5), 0);
		TS_ASSERT_EQUALS(hotSpots.pixelAt(2, 0, 0), 0);
		TS_ASSERT_EQUALS(hotSpots.pixelAt(3, 40, 5), 0);
	}

	// The picture of a face that cannot be read, as the original draws it: black, with a grey grid
	// whose lines are a square pen wide. The hashes are those of the colour bytes of what the
	// original draws, in the layouts of a little endian host.
	void testPictureOfAFaceThatCannotBeReadIsTheOneOfTheOriginal() {
#ifdef SCUMM_LITTLE_ENDIAN
		using QuickTimeVrCubicTest::hashBytes;

		for (uint n = 0; n < ARRAYSIZE(QuickTimeVrCubicRefs::kPlaceholders); n++) {
			const QuickTimeVrCubicRefs::PlaceholderCase &reference = QuickTimeVrCubicRefs::kPlaceholders[n];
			Graphics::PixelFormat format;
			int alphaByte = -1;

			switch (reference.format) {
			case 0x42475241u:
				format = Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
				alphaByte = 3;
				break;

			case 0x4C353535u:
				format = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
				break;

			case 0x4C353635u:
				format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
				break;

			default:
				format = Graphics::PixelFormat::createFormatRGB24();
				break;
			}

			FirstFaceOnly decoder(reference.width, reference.height);
			QuickTimeVr::TileSetInfo info;
			QuickTimeVr::CubicFaceSet set;
			Common::Array<QuickTimeVr::CubicFace> orientations;
			Common::Array<QuickTimeVr::CubicTexture> textures;

			info.trackId = 1;
			info.tileWidth = reference.width;
			info.tileHeight = reference.height;
			TS_ASSERT(set.load(decoder, info, 6, format, orientations));
			set.textures(textures);
			TS_ASSERT_EQUALS(textures.size(), 6u);
			if (textures.size() != 6)
				continue;

			int bytes = format.bytesPerPixel;
			uint64 hash = 0xcbf29ce484222325ull;

			for (int y = 0; y < reference.height; y++) {
				for (int x = 0; x < reference.width; x++) {
					for (int c = 0; c < bytes; c++) {
						if (c != alphaByte)
							hash = hashBytes(textures[1].pixels + y * textures[1].rowBytes + x * bytes + c, 1, hash);
					}
				}
			}

			TS_ASSERT_EQUALS(hash, reference.hash);

			// every face that cannot be read has the same picture, and the extra row and column are
			// zero
			for (uint face = 2; face < 6; face++) {
				for (int y = 0; y <= reference.height; y++) {
					for (int x = 0; x <= reference.width * bytes - 1 + bytes; x++) {
						TS_ASSERT_EQUALS(textures[face].pixels[y * textures[face].rowBytes + x], textures[1].pixels[y * textures[1].rowBytes + x]);
					}
				}
			}

			for (int y = 0; y <= reference.height; y++) {
				for (int c = 0; c < bytes; c++)
					TS_ASSERT_EQUALS(textures[1].pixels[y * textures[1].rowBytes + reference.width * bytes + c], 0);
			}

			for (int x = 0; x < (reference.width + 1) * bytes; x++)
				TS_ASSERT_EQUALS(textures[1].pixels[reference.height * textures[1].rowBytes + x], 0);
		}
#endif
	}

	void testFacesNeedAPictureOfTheRightSize() {
		SolidFaces decoder(32, 32);
		QuickTimeVr::CubicFaceSet set;
		Common::Array<QuickTimeVr::CubicFace> orientations;

		// the seventh sample is wider than the others: it is not a face
		TS_ASSERT(set.load(decoder, setOf(1, 32), 7, pictureFormat(), orientations));
		TS_ASSERT_EQUALS(set.count(), 7u);
		TS_ASSERT_EQUALS(set.width(6), 32);

		// nothing can be read
		for (uint i = 0; i < 6; i++)
			decoder.refuse(i);

		TS_ASSERT(!set.load(decoder, setOf(1, 32), 6, pictureFormat(), orientations));
		TS_ASSERT(set.isEmpty());
		TS_ASSERT(!set.load(decoder, setOf(0, 32), 6, pictureFormat(), orientations));
	}

	void testViewNeedsAnImageForTheCube() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;
		SolidFaces decoder(16, 16);

		fillNode(node, 16, false);

		QuickTimeVr::CubicView view(version, node);
		Graphics::ManagedSurface picture(40, 40, pictureFormat());

		TS_ASSERT(!view.draw(picture, Common::Rect(0, 0, 40, 40), QuickTimeVr::kImagingStatic));
		TS_ASSERT(!view.load(decoder, Graphics::PixelFormat::createFormatCLUT8()));

		// a view whose faces cannot be read has nothing to show
		SolidFaces refusing(16, 16);

		for (uint i = 0; i < 6; i++)
			refusing.refuse(i);

		QuickTimeVr::CubicView refused(version, node);

		TS_ASSERT(!refused.load(refusing, pictureFormat()));
		TS_ASSERT(!refused.draw(picture, Common::Rect(0, 0, 40, 40), QuickTimeVr::kImagingStatic));
		TS_ASSERT(view.load(decoder, pictureFormat()));

		// the area has to lie in the surface
		TS_ASSERT(!view.draw(picture, Common::Rect(0, 0, 41, 40), QuickTimeVr::kImagingStatic));
		TS_ASSERT(!view.draw(picture, Common::Rect(10, 10, 10, 20), QuickTimeVr::kImagingStatic));

		// the layout of the surface has to be the one of the faces
		Graphics::ManagedSurface other(40, 40, Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0));

		TS_ASSERT(!view.draw(other, Common::Rect(0, 0, 40, 40), QuickTimeVr::kImagingStatic));

		// a node that is not a cube, and a release without cubes
		node.panorama.cubic = false;

		QuickTimeVr::CubicView notACube(version, node);

		TS_ASSERT(!notACube.load(decoder, pictureFormat()));
		node.panorama.cubic = true;

		QuickTime::Version older = QuickTime::kVersion4_12;
		QuickTimeVr::CubicView oldView(older, node);

		TS_ASSERT(!oldView.load(decoder, pictureFormat()));
	}

	// Faces of noise in each layout of a display are shown pixel for pixel when the view looks at
	// the front face from the middle of the cube, and the field of view is the one that the face
	// spans.
	void testViewShowsTheFrontFaceInEveryLayout() {
		static const Graphics::PixelFormat formats[4] = {
			Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24),
			Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0),
			Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0),
			Graphics::PixelFormat::createFormatRGB24()
		};

		QuickTime::Version version = QuickTime::kVersion5_02;

		for (uint f = 0; f < ARRAYSIZE(formats); f++) {
			QuickTimeVr::NodeData node;
			NoiseFaces decoder(32);

			fillNode(node, 32, false);

			QuickTimeVr::CubicView view(version, node);
			Graphics::ManagedSurface picture(32, 32, formats[f]);
			int bytes = formats[f].bytesPerPixel;

			TS_ASSERT(view.load(decoder, formats[f]));
			view.setViewSize(32, 32);
			view.setFieldOfView(QuickTimeVrCubicTest::radians(90.0));
			view.setImaging(QuickTimeVr::kImagingStatic, QuickTimeVr::kPropertyQuality, 0x2FF);
			TS_ASSERT(view.draw(picture, Common::Rect(0, 0, 32, 32), QuickTimeVr::kImagingStatic));

			int wrong = 0;

			for (int y = 1; y < 31; y++) {
				const byte *row = (const byte *)picture.getBasePtr(0, y);

				for (int x = 1; x < 31; x++) {
					for (int c = 0; c < bytes; c++)
						wrong += row[x * bytes + c] != QuickTimeVrCubicTest::texel(0, x, y, c);
				}
			}

			TS_ASSERT_EQUALS(wrong, 0);
		}
	}

	void testPictureIsDrawnInTheAreaOnly() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;
		SolidFaces decoder(16, 16);

		fillNode(node, 16, false);

		QuickTimeVr::CubicView view(version, node);
		Graphics::ManagedSurface picture(60, 50, pictureFormat());

		picture.fillRect(Common::Rect(0, 0, 60, 50), 0x123456);
		TS_ASSERT(view.load(decoder, pictureFormat()));
		TS_ASSERT(view.needsDraw());
		TS_ASSERT(view.draw(picture, Common::Rect(10, 5, 50, 45), QuickTimeVr::kImagingStatic));
		TS_ASSERT(!view.needsDraw());

		// the view looks at the front face at the start: red in the middle, untouched outside the
		// area
		TS_ASSERT_EQUALS(pixelOf(picture, 30, 25), colorValue(0));
		TS_ASSERT_EQUALS(pixelOf(picture, 9, 25), 0x123456u);
		TS_ASSERT_EQUALS(pixelOf(picture, 50, 25), 0x123456u);
		TS_ASSERT_EQUALS(pixelOf(picture, 30, 4), 0x123456u);
		TS_ASSERT_EQUALS(pixelOf(picture, 30, 45), 0x123456u);

		// a move makes the picture old again
		view.setPan(1.5707964f);
		TS_ASSERT(view.needsDraw());
		TS_ASSERT(view.draw(picture, Common::Rect(10, 5, 50, 45), QuickTimeVr::kImagingStatic));
		TS_ASSERT_EQUALS(pixelOf(picture, 30, 25), colorValue(3));
		view.setImaging(QuickTimeVr::kImagingStatic, QuickTimeVr::kPropertyQuality, 0x100);
		TS_ASSERT(view.needsDraw());
	}

	// What the view answers to the calls that move it.
	void testViewKeepsItselfInsideItsLimits() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;

		fillNode(node, 16, false);

		QuickTimeVr::CubicView view(version, node);
		float minimum;
		float maximum;

		view.setViewSize(100, 80);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, 1.5707964f);

		// the pan goes round: seven radians are 0.7168 past a turn, and that is no constraint
		TS_ASSERT_EQUALS(view.setPan(7.0f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_DELTA(view.viewState().pan, 7.0f - 6.2831855f, 1e-5f);

		// the tilt stops at the pole, and the call says so
		TS_ASSERT_EQUALS(view.setTilt(2.0f), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().tilt, 1.5707964f);
		TS_ASSERT_EQUALS(view.constraintStatus(), 0x4u);
		TS_ASSERT_EQUALS(view.setTilt(-0.5f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(view.constraintStatus(), 0x0u);

		// the field of view stops at its limits
		TS_ASSERT_EQUALS(view.setFieldOfView(3.5f), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, 3.0f);
		TS_ASSERT_EQUALS(view.constraintStatus(), 0x20u);
		TS_ASSERT_EQUALS(view.setFieldOfView(0.001f), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, 0.017453292f);
		TS_ASSERT_EQUALS(view.constraintStatus(), 0x10u);

		// the limits that the file allows, and the ones that the view keeps inside them
		TS_ASSERT_EQUALS(view.getLimits(QuickTimeVr::kViewTilt, minimum, maximum), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(minimum, -1.5707964f);
		TS_ASSERT_EQUALS(view.getLimits(QuickTimeVr::kViewFieldOfView, minimum, maximum), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(minimum, 0.017453292f);
		TS_ASSERT_EQUALS(maximum, 3.0f);
		TS_ASSERT_EQUALS(view.getLimits(QuickTimeVr::kViewCenterH, minimum, maximum), (int32)QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(view.getConstraints(QuickTimeVr::kViewCenterV, minimum, maximum), (int32)QuickTimeVr::kErrUnimplemented);

		// narrowing the constraints keeps the tilt away from the top by what the field of view
		// needs
		TS_ASSERT_EQUALS(view.setConstraints(QuickTimeVr::kViewTilt, -0.5f, 0.5f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(view.getConstraints(QuickTimeVr::kViewTilt, minimum, maximum), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(minimum, -0.5f);
		TS_ASSERT_EQUALS(maximum, 0.5f);
		view.setFieldOfView(1.0f);
		TS_ASSERT_EQUALS(view.setTilt(1.0f), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_DELTA(view.viewState().tilt, 0.0f, 1e-6f);
		TS_ASSERT_EQUALS(view.setConstraints(QuickTimeVr::kViewCenterH, 0.0f, 1.0f), (int32)QuickTimeVr::kErrUnimplemented);

		// nothing converts a point to angles on a cube
		float pan;
		float tilt;
		Common::Point point;

		TS_ASSERT(!view.pointToAngles(Common::Point(10, 10), pan, tilt));
		TS_ASSERT(!view.anglesToPoint(0.0f, 0.0f, point));
		TS_ASSERT_EQUALS(view.setViewCenter(1.0f, 1.0f), (int32)QuickTimeVr::kErrUnimplemented);
	}

	// A value is put inside the limits without the view moving.
	void testWrapAndConstrainLeavesTheViewAlone() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;

		fillNode(node, 16, false);

		QuickTimeVr::CubicView view(version, node);
		float result = 0.0f;

		view.setViewSize(100, 80);
		view.setPan(1.0f);
		view.setTilt(0.5f);

		QuickTimeVr::ViewState before = view.viewState();
		uint32 flags = view.constraintStatus();

		TS_ASSERT_EQUALS(view.wrapAndConstrain(QuickTimeVr::kViewPan, 7.0f, result), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_DELTA(result, 7.0f - 6.2831855f, 1e-5f);
		TS_ASSERT_EQUALS(view.wrapAndConstrain(QuickTimeVr::kViewTilt, 2.0f, result), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(result, 1.5707964f);
		TS_ASSERT_EQUALS(view.wrapAndConstrain(QuickTimeVr::kViewFieldOfView, 4.0f, result), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(result, 3.0f);
		TS_ASSERT_EQUALS(view.wrapAndConstrain(QuickTimeVr::kViewCenterH, 1.0f, result), (int32)QuickTimeVr::kErrUnimplemented);

		TS_ASSERT_EQUALS(view.viewState().pan, before.pan);
		TS_ASSERT_EQUALS(view.viewState().tilt, before.tilt);
		TS_ASSERT_EQUALS(view.viewState().fieldOfView, before.fieldOfView);
		TS_ASSERT_EQUALS(view.constraintStatus(), flags);
	}

	// At the quality of the blend the view and the quality that stops blending give different
	// pictures of a view between two faces; the quality for a view in motion is a nearest pixel.
	void testQualityChangesHowPixelsAreTaken() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;
		NoiseFaces decoder(32);

		fillNode(node, 32, false);

		QuickTimeVr::CubicView view(version, node);
		Graphics::ManagedSurface blended(64, 48, pictureFormat());
		Graphics::ManagedSurface nearest(64, 48, pictureFormat());
		Graphics::ManagedSurface motion(64, 48, pictureFormat());

		TS_ASSERT(view.load(decoder, pictureFormat()));
		view.setViewSize(64, 48);
		view.setPan(0.7f);
		view.setTilt(0.3f);
		view.setFieldOfView(1.2f);
		TS_ASSERT(view.draw(blended, Common::Rect(0, 0, 64, 48), QuickTimeVr::kImagingStatic));
		view.setImaging(QuickTimeVr::kImagingStatic, QuickTimeVr::kPropertyQuality, 0x2FF);
		TS_ASSERT(view.draw(nearest, Common::Rect(0, 0, 64, 48), QuickTimeVr::kImagingStatic));

		// the default quality of a view in motion is the nearest pixel too
		TS_ASSERT(view.draw(motion, Common::Rect(0, 0, 64, 48), QuickTimeVr::kImagingMotion));

		int different = 0;
		int same = 0;

		for (int y = 0; y < 48; y++) {
			for (int x = 0; x < 64; x++) {
				different += pixelOf(blended, x, y) != pixelOf(nearest, x, y);
				same += pixelOf(motion, x, y) == pixelOf(nearest, x, y);
			}
		}

		// the faces are noise: blending four pixels gives other colours than taking one of them
		TS_ASSERT(different > 64 * 48 / 2);
		TS_ASSERT_EQUALS(same, 64 * 48);

		// the highest quality takes the nearest pixel with another rounding, so other pixels
		view.setImaging(QuickTimeVr::kImagingAll, QuickTimeVr::kPropertyQuality, 0x3FF);
		TS_ASSERT(view.draw(motion, Common::Rect(0, 0, 64, 48), QuickTimeVr::kImagingMotion));

		int rounded = 0;

		for (int y = 0; y < 48; y++) {
			for (int x = 0; x < 64; x++)
				rounded += pixelOf(motion, x, y) != pixelOf(nearest, x, y);
		}

		TS_ASSERT(rounded > 0);
	}

	// The hot spots of a cube are read from faces of ids that are seen through the same camera as
	// the faces of colours.
	void testHotSpotsAreTheIdsOfTheFacesThatAreSeen() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;
		SolidFaces decoder(32, 32);

		fillNode(node, 32, true);

		QuickTimeVr::CubicView view(version, node);
		Common::Array<uint32> ids;
		QuickTime::Region region;

		TS_ASSERT(view.load(decoder, pictureFormat()));
		view.setViewSize(60, 80);

		// a view that is 80 degrees high and narrower than it is high sees the front face and
		// nothing else
		view.setFieldOfView(QuickTimeVrCubicTest::radians(80.0));
		TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(30, 40)), 1u);
		TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(2, 2)), 1u);
		view.visibleHotSpots(ids);
		TS_ASSERT_EQUALS(ids.size(), 1u);
		TS_ASSERT_EQUALS(ids[0], 1u);
		TS_ASSERT(view.hotSpotRegion(1, region));
		TS_ASSERT(region.isRect());
		TS_ASSERT(region.bounds() == Common::Rect(0, 0, 60, 80));
		TS_ASSERT(!view.hotSpotRegion(2, region));
		TS_ASSERT(region.isEmpty());
		TS_ASSERT(!view.hotSpotRegion(0, region));
		TS_ASSERT(!view.hotSpotRegion(256, region));

		// between the front and the next face, which is on the left of the picture: both are seen,
		// in ascending order, and together they cover the view
		view.setFieldOfView(QuickTimeVrCubicTest::radians(100.0));
		view.setPan(QuickTimeVrCubicTest::radians(45.0));
		view.visibleHotSpots(ids);
		TS_ASSERT(ids.size() >= 2);
		for (uint i = 1; i < ids.size(); i++)
			TS_ASSERT(ids[i - 1] < ids[i]);

		TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(5, 40)), 4u);
		TS_ASSERT_EQUALS(view.hotSpotAt(Common::Point(55, 40)), 1u);

		int area = 0;

		for (uint i = 0; i < ids.size(); i++) {
			TS_ASSERT(view.hotSpotRegion(ids[i], region));

			Common::Rect box = region.bounds();

			for (int y = box.top; y < box.bottom; y++) {
				for (int x = box.left; x < box.right; x++)
					area += region.contains(x, y);
			}
		}

		TS_ASSERT_EQUALS(area, 60 * 80);

		// a node without hot spots has none
		QuickTimeVr::NodeData bare;

		fillNode(bare, 32, false);

		QuickTimeVr::CubicView plain(version, bare);

		TS_ASSERT(plain.load(decoder, pictureFormat()));
		plain.setViewSize(60, 80);
		TS_ASSERT_EQUALS(plain.hotSpotAt(Common::Point(30, 40)), 0u);
		plain.visibleHotSpots(ids);
		TS_ASSERT(ids.empty());
		TS_ASSERT(!plain.hotSpotRegion(1, region));
	}

	// The first size starts the node again at that size, and keeps a view that was set before it.
	void testViewKeepsWhatWasSetBeforeItsSize() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;

		fillNode(node, 16, false);
		node.panorama.defaultPan = 1.0f;

		QuickTimeVr::CubicView view(version, node);

		TS_ASSERT_EQUALS(view.viewState().pan, 1.0f);
		view.setTilt(0.25f);
		view.setViewSize(200, 100);
		TS_ASSERT_EQUALS(view.viewState().tilt, 0.25f);

		QuickTimeVr::CubicView untouched(version, node);

		untouched.setViewSize(200, 100);
		TS_ASSERT_EQUALS(untouched.viewState().pan, 1.0f);
		untouched.setViewSize(300, 100);
		TS_ASSERT_EQUALS(untouched.viewState().pan, 1.0f);
		untouched.setPan(2.0f);
		untouched.resetToDefaults();
		TS_ASSERT_EQUALS(untouched.viewState().pan, 1.0f);
	}
};
