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

// Real panoramas drawn by the view at the three releases against the pictures that the original
// engine drew: the hash of the pixels of the first picture and of three set views. Only the movies
// whose tiles are decoded the same way by every decoder are in the table. QUICKTIME_VR_MOVIES names
// the folder of the real samples; without it the test passes at once.

#include <cxxtest/TestSuite.h>

#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "common/array.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/str.h"
#include "common/system.h"
#include "graphics/managed_surface.h"
#include "image/codecs/codec.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"

#include "video/quicktime/display.h"
#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/panorama.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/world.h"

// Reaches the graphics manager of the null system of the tests: Cinepak asks the screen format of
// the system when it is created
class QuickTimeVrPanoramaPicturesGraphicsSlot : public ModularGraphicsBackend {
public:
	static GraphicsManager *&slot(ModularGraphicsBackend *backend) { return backend->*(&QuickTimeVrPanoramaPicturesGraphicsSlot::_graphicsManager); }
};

namespace QuickTimeVrPanoramaPicturesTest {

/**
 * The hashes of the four pictures that the original drew of a movie at one
 * release; an empty one is not compared.
 */
struct Pictures {
	const char *hashes[4];
};

/** A real panorama, the size of its picture, and what each release drew. */
struct Movie {
	const char *name;
	const char *path;
	int width;
	int height;
	Pictures releases[3];
};

// The views are the default one, then the pan, tilt and field of view 45, 5 and 35 degrees, then
// only the tilt, -3, then 300, 2 and 25.
const Movie kMovies[] = {
	{"qtvr_example", "qt3.0_cd_mac/qtvr_example.mov", 172, 151, {
		{{"e292745ab2df67a6c2121536582e8fd9", "dbea14435c866bf90e9a1ce6b9eddb6c", "9e0a3d72dd89b8d85f33ceb7c6d21bf9", "3f1feabb77c8dd2c5ddab5f2910b4a0a"}},
		{{"91f0036384bae0ef02dcd3fd6690242e", "c8e93538d5e29f218c42bb2967f464cb", "f14ddbbf28af4956c1a6c9090ce0d352", "26afe5b81570d244f774442154f591a1"}},
		{{"91f0036384bae0ef02dcd3fd6690242e", "097e537579505d09315dd51663c6fe89", "724d2c0bb7bb35ae0fb75fb408f7f544", "26afe5b81570d244f774442154f591a1"}}}},
	{"Sir_Real", "qt3.0_cd_mac/Sir_Real.mov", 320, 240, {
		{{"0f7ff23b4f19297b75c032b520060ac1", "a3a0ae2992b2f8a0990a14e060a2a955", "948c53e1fd0c6fb21061faaddeea2b27", "f11461806a56aa7a05b31ea4936214f2"}},
		{{"07c60dc68df5da0348963b2904cc71b4", "6e38815e48c3127043c25e75ce672fb2", "2c03dcadb5e62730bf555791fa0f3546", "56f9c2c5ba21c4ee1780dcfc79defc20"}},
		{{"f30b8bbca25edefe7c204b2ff550b013", "10e88841acc4bce743d3ee45720a87d9", "2e2ea18b9fb2a93db04e9aa69a78225f", "ed3f22cd89449e50b0653c92a9b2fcfe"}}}},
	{"Tropical_Paradise", "qt3.0_cd_mac/Tropical_Paradise.mov", 320, 240, {
		{{"29fb457001189a9c66992f81a6dc3fc2", "a782fe3a6c7f27beb26412d3f3ef36b7", "6b893103a674fd96e0bd890010507543", "01ce9a7f942d2d808473a4b2d2a12778"}},
		{{"e2950fb320e5273e25cae57765ea4cf5", "", "", "46aebba00504fa9055574162d3fb79fc"}},
		{{"9c425b69ea21f7777ea7d9983c114805", "", "", "e3271a769ac00f532f32c3117516eb77"}}}},
	{"jpi_interior_vr", "qt3.0_cd_mac/jpi_interior_vr.mov", 320, 240, {
		{{"6f3ad8f779aaf3203d840e8f3b4c1333", "f0a9be40cc22c3b03b3b847fc406599e", "6881ecfe8e0aa616f712100673147283", "10ce565ff412cafaef451fa401fc765d"}},
		{{"7deeea68bac07f1a12be1455be5c0882", "1d4a5c562ff09b936a151eefa646a26d", "d5e017de1c646c4687bae57d58a5e2f3", "0383685ef14af917c5db7ad9acdb0e7c"}},
		{{"0c48069cb537639e876ee90e4d4d41e0", "612aba9e641806b367884e5b5304a3b1", "d98032f66897cf3af467b36c6055d0ac", "d87b0bb659271af024fae26518d0dd19"}}}},
	{"interior", "qt2.12_qtvr32/interior.mov", 160, 120, {
		{{"346dfe6b2b31827c4ab1446597529bed", "140180456990676f27478a5d3022f418", "b32977109598194cbb6e11e543f532a1", "3f9b23a5f4deb43ccce29b14569c9db0"}},
		{{"e44b7b8fa32e03ba5e0b252a01288051", "877deaaa224334593f0420d0fb04dc92", "d22a5de944a092b2934b62bda3f643ef", "12bd9deb0a3eef3a89ca3c2064396a12"}},
		{{"0d8a589ecaae76f3782252617770e56f", "b22ef9f6033b8c9413dc32bcb98278a4", "ebdb25438c4b2da74ad1604d025e59eb", "12bd9deb0a3eef3a89ca3c2064396a12"}}}}
};

/**
 * Decodes the tiles of a movie with the codecs of the image library, one codec
 * for each description of each track.
 */
class Decoder : public QuickTimeVr::TileDecoder {
public:
	explicit Decoder(QuickTimeVr::MovieSource &source) : _source(source) {}

	~Decoder() override {
		for (uint i = 0; i < _codecs.size(); i++)
			delete _codecs[i].codec;
	}

	bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
		const QuickTime::TrackInfo *track = _source.info().trackById(trackId);
		QuickTime::ChunkInfo chunk;

		if (!track || !track->media.samples.chunkOfSample(sample, chunk))
			return false;

		const QuickTime::SampleDescription *description = track->media.samples.description(chunk.descriptionId);

		if (!description || description->kind != QuickTime::kMediaVideo)
			return false;

		Image::Codec *codec = codecFor(trackId, chunk.descriptionId, *description);
		Common::Array<byte> data;

		if (!codec || !_source.readSample(*track, sample, data))
			return false;

		Common::MemoryReadStream stream(data.data(), data.size());
		const Graphics::Surface *surface = codec->decodeFrame(stream);

		if (!surface || surface->w <= 0 || surface->h <= 0)
			return false;

		// An indexed picture that a true color layout asks for is shown through the palette of its
		// description
		byte palette[256 * 3];

		memset(palette, 0, sizeof(palette));

		const byte *use = nullptr;

		if (surface->format.bytesPerPixel == 1) {
			const QuickTime::ColorTable &table = description->video.colorTable;

			for (uint i = 0; i < table.entries.size() && i < 256; i++) {
				palette[i * 3] = (byte)(table.entries[i].red >> 8);
				palette[i * 3 + 1] = (byte)(table.entries[i].green >> 8);
				palette[i * 3 + 2] = (byte)(table.entries[i].blue >> 8);
			}

			use = codec->containsPalette() ? codec->getPalette() : palette;
		}

		Graphics::Surface *converted = surface->format == format ? nullptr : surface->convertTo(format, use);
		const Graphics::Surface *source = converted ? converted : surface;

		if (!source)
			return false;

		tile.create(source->w, source->h, format);
		for (int y = 0; y < source->h; y++)
			memcpy(tile.getBasePtr(0, y), source->getBasePtr(0, y), source->w * format.bytesPerPixel);

		if (converted) {
			converted->free();
			delete converted;
		}

		return true;
	}

private:
	struct Entry {
		uint32 trackId;
		uint32 descriptionId;
		Image::Codec *codec;
	};

	Image::Codec *codecFor(uint32 trackId, uint32 descriptionId, const QuickTime::SampleDescription &description) {
		for (uint i = 0; i < _codecs.size(); i++) {
			if (_codecs[i].trackId == trackId && _codecs[i].descriptionId == descriptionId)
				return _codecs[i].codec;
		}

		Entry entry;

		entry.trackId = trackId;
		entry.descriptionId = descriptionId;
		entry.codec = Image::createQuickTimeCodec(description.format, description.video.width, description.video.height, description.video.depth);
		_codecs.push_back(entry);
		return entry.codec;
	}

	QuickTimeVr::MovieSource &_source;
	Common::Array<Entry> _codecs;
};

/** The hash of the red, green and blue bytes of the picture, row after row. */
Common::String hashOf(const Graphics::ManagedSurface &surface, int width, int height) {
	Common::Array<byte> rgb;

	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			byte r;
			byte g;
			byte b;

			surface.format.colorToRGB(*(const uint32 *)surface.getBasePtr(x, y), r, g, b);
			rgb.push_back(r);
			rgb.push_back(g);
			rgb.push_back(b);
		}
	}

	Common::MemoryReadStream stream(rgb.data(), rgb.size());

	return Common::computeStreamMD5AsString(stream);
}

} // End of namespace QuickTimeVrPanoramaPicturesTest

class QuickTimeVrPanoramaPicturesTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeVrPanoramaPicturesTestSuite() : _systemInstalled(false), _graphics(nullptr) {}

	void setUp() {
		_systemInstalled = false;
#if NULL_OSYSTEM_IS_AVAILABLE
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		Common::install_null_g_system();
		_graphics = new NullGraphicsManager();

		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();

		_graphics->initSize(16, 16, &format);
		QuickTimeVrPanoramaPicturesGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = _graphics;
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled) {
			QuickTimeVrPanoramaPicturesGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = nullptr;
			delete _graphics;
			_graphics = nullptr;
			Common::uninstall_null_g_system();
		}
#endif
		_systemInstalled = false;
	}

	// Every picture that the table has is the one of the original, to the last pixel: the default
	// view and three set views, at 3.0, 4.1.2 and 5.02.
	void testPicturesAgainstTheOriginal() {
		using namespace QuickTimeVrPanoramaPicturesTest;

		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");

		if (folder.empty() || !_systemInstalled)
			return;

		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		static const float kViews[3][3] = {{45.0f, 5.0f, 35.0f}, {-1000.0f, -3.0f, -1000.0f}, {300.0f, 2.0f, 25.0f}};
		const Graphics::PixelFormat format = QuickTime::DisplayModel::forDepth(32).frameFormat();

		for (uint m = 0; m < ARRAYSIZE(kMovies); m++) {
			const Movie &movie = kMovies[m];
			Common::Array<byte> bytes;

			if (!QuickTimeAtomsFiles::readWholeFile(folder + "/" + movie.path, bytes))
				continue;

			Common::MemoryReadStream stream(bytes.data(), bytes.size());
			QuickTime::MovieInfo info;
			QuickTime::Version parseVersion = QuickTime::kVersion2_12;

			TS_ASSERT(QuickTime::parse(&stream, parseVersion, info));

			QuickTimeVr::StreamMovieSource source(info, &stream);

			for (int r = 0; r < 3; r++) {
				QuickTime::Version version = kReleases[r];
				const bool folded = version >= QuickTime::kVersion5_02;
				Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(source, version));

				TS_ASSERT(world.get() != nullptr);
				if (!world)
					continue;

				QuickTimeVr::NodeData data;

				TS_ASSERT_EQUALS(world->loadNode(world->defaultNodeId(), data), (int32)QuickTimeVr::kErrNone);

				QuickTimeVr::PanoramaView view(version, data);
				Decoder decoder(source);

				view.setViewSize(movie.width, movie.height);
				TS_ASSERT(view.load(decoder, format));

				Graphics::ManagedSurface surface(movie.width, movie.height, format);
				const Common::Rect area(0, 0, movie.width, movie.height);

				for (int v = -1; v < 3; v++) {
					if (v >= 0) {
						if (kViews[v][0] > -999.0f)
							view.setPan(QuickTimeVr::degreesToRadians(kViews[v][0], folded));

						if (kViews[v][1] > -999.0f)
							view.setTilt(QuickTimeVr::degreesToRadians(kViews[v][1], folded));

						if (kViews[v][2] > -999.0f)
							view.setFieldOfView(QuickTimeVr::degreesToRadians(kViews[v][2], folded));
					}

					const char *expected = movie.releases[r].hashes[v + 1];

					if (!*expected)
						continue;

					surface.fillRect(area, 0);
					TS_ASSERT(view.draw(surface, area, QuickTimeVr::kImagingStatic));

					const Common::String what = Common::String::format("%s, release %d, picture %d", movie.name, r + 3, v + 1);

					TSM_ASSERT_EQUALS(what.c_str(), hashOf(surface, movie.width, movie.height), Common::String(expected));
				}
			}
		}
	}

private:
	bool _systemInstalled;
	NullGraphicsManager *_graphics;
};
