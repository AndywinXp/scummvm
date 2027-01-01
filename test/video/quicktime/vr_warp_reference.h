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

#include "common/array.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/stream.h"
#include "graphics/managed_surface.h"

#include "test/system/null_osystem.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

#include "test/video/quicktime/vr_warp_scene.h"
#include "video/quicktime/vr/warp.h"
#include "video/quicktime/vr/warp_quad.h"

// The panorama warps against the original engine. In the folder that QUICKTIME_VR_WARP_REFS names,
// the files warp_r3.tsv, warp_r4.tsv and warp_r5.tsv, with the ones of the same names that end in
// _more or _large for the scenes of other seeds and for large pictures, list, for the releases 3.0,
// 4.1.2 and 5.02, one scene per line: the release, the layout of the pixels, the quality, the seed
// that makes the scene (see vr_warp_scene.h), the answer of the original, and three md5 of the
// picture that it drew: of the picture, of the picture without its last row, and of the picture
// without the first byte of every row but the first. A dash in their place says that the picture
// depended on memory that the original had not set.
//
// The tests make every scene again, draw it and compare the md5 of the picture. They pass at once
// when the folder is not set.
//
// What the original did and the warps do not:
// - A 24-bit pixel was stored with four bytes. Where the rows of the picture follow one another,
//   that overwrote the first byte of the row below, so such a picture is compared without those
//   bytes. In the first image of a tilted view it spread to the picture in a way that cannot be
//   undone, and those pictures are left out.
// - A picture so small that its pixels are further apart than a piece of the fit of the projection
//   is wide was drawn from whatever the stack held, and is left out.
class QuickTimeVrWarpReferenceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrWarpScene::Scene Scene;

	struct Tally {
		uint compared;
		uint differ;
		uint firstByteOverwritten;
		uint imageOverwritten;
		uint unfilledPieces;
		Common::String report;

		Tally() : compared(0), differ(0), firstByteOverwritten(0), imageOverwritten(0), unfilledPieces(0) {}
	};

	static bool available() {
		const char *folder = getenv("QUICKTIME_VR_WARP_REFS");
		return folder && *folder;
	}

	class System {
	public:
		System() : _installed(false) {
#if NULL_OSYSTEM_IS_AVAILABLE
			if (available()) {
				Common::install_null_g_system();
				_installed = true;
			}
#endif
		}

		~System() {
#if NULL_OSYSTEM_IS_AVAILABLE
			if (_installed)
				Common::uninstall_null_g_system();
#endif
		}

	private:
		bool _installed;
	};

	static QuickTimeVr::PixelKind kindOf(int layout) {
		using namespace QuickTimeVr;
		static const PixelKind kinds[] = {kPixelIndexed8, kPixelRgb555Be, kPixelRgb555Le, kPixelRgb565Be, kPixelRgb565Le, kPixelRgb24,
		                                  kPixelBgr24, kPixelArgb32, kPixelAbgr32, kPixelBgra32, kPixelRgba32};
		return kinds[layout];
	}

	// A surface of pixels of the size of the layout: the warps only need to know how many bytes a
	// pixel has
	static Graphics::PixelFormat formatOf(int bytes) {
		switch (bytes) {
		case 1:
			return Graphics::PixelFormat::createFormatCLUT8();
		case 2:
			return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		case 3:
			return Graphics::PixelFormat(3, 8, 8, 8, 0, 16, 8, 0, 0);
		default:
			return Graphics::PixelFormat(4, 8, 8, 8, 8, 24, 16, 8, 0);
		}
	}

	static void fillPacket(QuickTimeVr::PanoWarpPacket &packet, const Scene &scene, const byte *canvas) {
		packet.canvas = canvas;
		packet.canvasRowBytes = scene.rowBytes;
		packet.canvasKind = kindOf(scene.layout);
		packet.canvasExtentX = scene.extentX;
		packet.canvasExtentY = scene.extentY;
		packet.tileOffsetX = scene.tileOffsetX;
		packet.tileOffsetY = scene.tileOffsetY;
		packet.imageWidth = scene.imageWidth;
		packet.imageHeight = scene.imageHeight;
		packet.imagingQuality = scene.quality;
		packet.projectionKind = scene.projectionKind;
		packet.fullCircle = scene.fullCircle != 0;
		packet.panPixelsPerTwoPi = scene.panPixelsPerTwoPi;
		packet.projectionHeight = scene.projectionHeight;
		packet.zoom = scene.zoom;
		packet.halfTiltRange = scene.halfTiltRange;
		packet.tiltCenter = scene.tiltCenter;
		packet.panRangeMin = scene.panRangeMin;
		packet.panRangeMax = scene.panRangeMax;
		packet.tanHalfTiltRange = scene.tanHalfTiltRange;
		packet.maxTiltForFieldOfView = scene.maxTiltForFieldOfView;
		packet.verticalScale = scene.verticalScale;
		packet.horizontalScale = scene.horizontalScale;
		packet.verticalOffset = scene.verticalOffset;
		packet.panLimitPixels = scene.panLimitPixels;
		packet.pan = scene.pan;
		packet.tilt = scene.tilt;
		packet.halfFieldOfView = scene.halfFieldOfView;
		packet.focalLength = scene.focalLength;
		packet.halfHorizontalFieldOfView = scene.halfHorizontalFieldOfView;
		packet.tanTop = scene.tanTop;
		packet.tanBottom = scene.tanBottom;
		packet.visibleHalfWidth = scene.visibleHalfWidth;
		packet.panPixel = scene.panPixel;
	}

	// The picture of a scene, as the warp of a release draws it: the bytes of its rows one after
	// the other
	static bool pictureOf(QuickTimeVr::WarpEngine &engine, const Scene &scene, Common::Array<byte> &picture) {
		Common::Array<byte> canvas;
		canvas.resize((uint)scene.rows * (uint)scene.rowBytes);
		QuickTimeVrWarpScene::fillCanvas(scene, &canvas[0]);

		QuickTimeVr::PanoWarpPacket packet;
		fillPacket(packet, scene, &canvas[0]);

		Graphics::ManagedSurface surface;
		surface.create(scene.destWidth + scene.destPadBytes / scene.bytes, scene.destHeight, formatOf(scene.bytes));
		memset(surface.getBasePtr(0, 0), 0x5A, (size_t)surface.pitch * surface.h);

		if (!engine.render(packet, surface, Common::Rect(0, 0, scene.destWidth, scene.destHeight)))
			return false;

		picture.clear();
		for (int y = 0; y < scene.destHeight; y++) {
			const byte *row = (const byte *)surface.getBasePtr(0, y);
			for (int i = 0; i < scene.destWidth * scene.bytes; i++)
				picture.push_back(row[i]);
		}

		return true;
	}

	static Common::String md5Of(const Common::Array<byte> &bytes) {
		Common::MemoryReadStream stream(&bytes[0], bytes.size());
		return Common::computeStreamMD5AsString(stream);
	}

	// The lines of a file of the folder of the original's answers
	static bool readLines(const char *name, Common::Array<Common::String> &lines) {
		if (!available())
			return false;

		Common::FSNode node(Common::Path(Common::String(getenv("QUICKTIME_VR_WARP_REFS"))).appendComponent(name));
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		const int64 size = stream->size();
		Common::Array<char> bytes;
		bytes.resize((uint)size + 1);
		const uint32 got = size ? stream->read(&bytes[0], (uint32)size) : 0;
		delete stream;
		bytes[(uint)size] = 0;
		if (got != (uint32)size)
			return false;

		const char *cursor = &bytes[0];
		while (*cursor) {
			const char *end = cursor;
			while (*end && *end != '\n')
				end++;

			if (end > cursor)
				lines.push_back(Common::String(cursor, end));

			cursor = *end ? end + 1 : end;
		}

		return true;
	}

	static void split(const Common::String &line, Common::Array<Common::String> &fields) {
		Common::String field;
		for (uint c = 0; c <= line.size(); c++) {
			if (c == line.size() || line[c] == ' ') {
				fields.push_back(field);
				field.clear();
			} else {
				field += line[c];
			}
		}
	}

	// Draw every scene of a table and count the pictures that differ from the original's
	static void compareTable(QuickTime::Version version, const char *name, bool large, Tally &tally) {
		System system;
		Common::Array<Common::String> lines;
		if (!readLines(name, lines))
			return;

		Common::ScopedPtr<QuickTimeVr::WarpEngine> engine(QuickTimeVr::createWarpEngine(version >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), version));
		TS_ASSERT(engine.get() != nullptr);
		if (!engine)
			return;

		const bool rotated = version < QuickTime::kVersion4_12;
		QuickTimeVr::QuadWarp *quadEngine = rotated ? nullptr : static_cast<QuickTimeVr::QuadWarp *>(engine.get());

		for (uint i = 0; i < lines.size(); i++) {
			// release layout quality seed answer md5 md5-without-the-last-row
			// md5-without-the-first-bytes
			Common::Array<Common::String> fields;
			split(lines[i], fields);
			if (fields.size() < 8 || fields[5] == "-" || fields[5] == "!")
				continue;

			const int layout = atoi(fields[1].c_str());
			const uint32 quality = (uint32)strtoul(fields[2].c_str(), nullptr, 10);
			const uint32 seed = (uint32)strtoul(fields[3].c_str(), nullptr, 10);

			Scene scene;
			if (!QuickTimeVrWarpScene::makeScene(scene, seed, layout, quality, rotated, large)) {
				tally.differ++;
				tally.report += Common::String::format("seed %u is not a scene any more\n", seed);
				continue;
			}

			tally.compared++;
			Common::Array<byte> picture;
			const uint32 unfilledBefore = quadEngine ? quadEngine->unfilledPiecesUsed() : 0;
			bool equal = pictureOf(*engine, scene, picture) && md5Of(picture) == fields[5];

			if (quadEngine && quadEngine->unfilledPiecesUsed() != unfilledBefore) {
				tally.unfilledPieces++;
				continue;
			}

			const bool twoPasses = rotated && scene.projectionKind == 2 && !(fabs((double)scene.tilt) < 0.001);
			if (!equal && scene.bytes == 3 && twoPasses && scene.destWidth % 4 == 0) {
				tally.imageOverwritten++;
				continue;
			}

			if (!equal && picture.size() && scene.bytes == 3 && scene.destPadBytes == 0) {
				const uint rowSize = (uint)(scene.destWidth * scene.bytes);
				for (int row = 1; row < scene.destHeight; row++)
					picture[row * rowSize] = 0;

				equal = md5Of(picture) == fields[7];
				if (equal)
					tally.firstByteOverwritten++;
			}

			if (!equal) {
				tally.differ++;
				if (tally.report.size() < 1500) {
					tally.report += Common::String::format("layout %d quality %x seed %u kind %d full %d %dx%d\n", layout, quality, seed,
					                                       scene.projectionKind, scene.fullCircle, scene.destWidth, scene.destHeight);
				}
			}
		}

		tally.report += Common::String::format("compared %u, first byte overwritten %u, first image overwritten %u, unfilled pieces %u\n",
		                                       tally.compared, tally.firstByteOverwritten, tally.imageOverwritten, tally.unfilledPieces);
	}

public:
	void test_the_column_warp_draws_what_the_original_drew() {
		Tally tally;
		compareTable(QuickTime::kVersion3_0, "warp_r3.tsv", false, tally);
		compareTable(QuickTime::kVersion3_0, "warp_r3_more.tsv", false, tally);
		compareTable(QuickTime::kVersion3_0, "warp_r3_large.tsv", true, tally);
		TSM_ASSERT_EQUALS(tally.report.c_str(), tally.differ, 0u);
	}

	void test_the_quad_warp_draws_what_the_original_of_4_1_2_drew() {
		Tally tally;
		compareTable(QuickTime::kVersion4_12, "warp_r4.tsv", false, tally);
		compareTable(QuickTime::kVersion4_12, "warp_r4_more.tsv", false, tally);
		compareTable(QuickTime::kVersion4_12, "warp_r4_large.tsv", true, tally);
		TSM_ASSERT_EQUALS(tally.report.c_str(), tally.differ, 0u);
	}

	void test_the_quad_warp_draws_what_the_original_of_5_02_drew() {
		Tally tally;
		compareTable(QuickTime::kVersion5_02, "warp_r5.tsv", false, tally);
		compareTable(QuickTime::kVersion5_02, "warp_r5_more.tsv", false, tally);
		compareTable(QuickTime::kVersion5_02, "warp_r5_large.tsv", true, tally);
		TSM_ASSERT_EQUALS(tally.report.c_str(), tally.differ, 0u);
	}
};
