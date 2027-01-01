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

// Real panoramas under the real bar: the player of a movie draws the picture, the hot spots when
// the button of the bar asks for them, and the bar, as the original drew them for the same presses
// of the mouse at the same times. The pictures and the bars are compared by their hashes at the
// three releases and at 32 and 15 bits. QUICKTIME_VR_MOVIES names the folder of the movies and
// QUICKTIME_RESOURCE_PACK the resource pack; without either the test passes at once.

#include <cxxtest/TestSuite.h>

#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "common/array.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/str.h"
#include "common/system.h"
#include "graphics/managed_surface.h"
#include "image/codecs/codec.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/vr_bar_pixels_data.h"
#include "test/video/quicktime/vr_bar_support.h"
#include "test/video/quicktime/vr_overlay_movies_data.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/display.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/vr/bar.h"
#include "video/quicktime/vr/player.h"
#include "video/quicktime/vr/source.h"

// Reaches the graphics manager of the null system of the tests: Cinepak asks the screen format of
// the system when it is created
class QuickTimeVrOverlayMoviesGraphicsSlot : public ModularGraphicsBackend {
public:
	static GraphicsManager *&slot(ModularGraphicsBackend *backend) { return backend->*(&QuickTimeVrOverlayMoviesGraphicsSlot::_graphicsManager); }
};

namespace QuickTimeVrOverlayMoviesTest {

/**
 * Decodes the tiles of a movie with the codecs of the image library, one codec
 * for each description of each track.
 */
class MovieDecoder : public QuickTimeVr::TileDecoder {
public:
	explicit MovieDecoder(QuickTimeVr::MovieSource &source) : _source(source) {}

	~MovieDecoder() override {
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

// A host with a clock in milliseconds that the test sets; the player reads sixtieths of a second
// from it
class ClockHost : public QuickTimeVr::PlayerHost {
public:
	ClockHost() : now(1000), modifierFlags(0) {}

	uint32 ticks() const override { return 3u * (now / 5u) / 10u; }
	uint64 microseconds() const override { return (uint64)now * 1000u; }
	int modifiers() const override { return modifierFlags; }

	uint32 now;
	int modifierFlags;
};

} // End of namespace QuickTimeVrOverlayMoviesTest

class QuickTimeVrOverlayMoviesTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeVrOverlayMoviesTestSuite() : _systemInstalled(false), _graphics(nullptr), _compared(0) {}

	void setUp() {
		_systemInstalled = false;
#if NULL_OSYSTEM_IS_AVAILABLE
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty() || QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK").empty())
			return;

		Common::install_null_g_system();
		_graphics = new NullGraphicsManager();

		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();

		_graphics->initSize(16, 16, &format);
		QuickTimeVrOverlayMoviesGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = _graphics;
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled) {
			QuickTimeVrOverlayMoviesGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = nullptr;
			delete _graphics;
			_graphics = nullptr;
			Common::uninstall_null_g_system();
		}
#endif
		_systemInstalled = false;
	}

	// The pictures with the hot spots shown, and the bars, are those of the original, to the last
	// pixel, for the movies whose tiles every decoder reads the same way; the other movies are
	// compared by their bars.
	void testPicturesAndBarsAgainstTheOriginal() {
		using namespace QuickTimeVrOverlayMoviesTest;

		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");

		if (folder.empty() || !_systemInstalled)
			return;

		Common::Array<byte> packBytes;

		if (!QuickTimeAtomsFiles::readWholeFile(QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK"), packBytes))
			return;

		Common::MemoryReadStream packStream(packBytes.data(), packBytes.size());
		Common::ScopedPtr<QuickTime::ResourcePack> pack(QuickTime::ResourcePack::open(packStream));

		TS_ASSERT(pack.get() != nullptr);

		if (!pack)
			return;

		_compared = 0;

		for (uint m = 0; m < ARRAYSIZE(kPictureSamples); m++)
			checkMovie(kPictureSamples[m], folder, *pack);

		// Five panoramas, three releases and five states of the picture at 32 bits, minus the
		// picture that is left out
		TS_ASSERT_EQUALS(_compared, 5 * 3 * 5 - 2);
	}

private:
	// The pictures that a release draws of a movie from a script of presses that the original ran
	void checkMovie(const QuickTimeVrOverlayMoviesTest::PictureSample &movie, const Common::String &folder, QuickTime::ResourcePack &pack) {
		using namespace QuickTimeVrOverlayMoviesTest;

		Common::Array<byte> bytes;

		if (!QuickTimeAtomsFiles::readWholeFile(folder + "/" + movie.path, bytes))
			return;

		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		static const int kDepths[2] = {32, 15};
		const QuickTimeVrBarPixelsTest::BarSample *barSample = nullptr;

		for (uint i = 0; i < ARRAYSIZE(QuickTimeVrBarPixelsTest::kBarSamples); i++) {
			if (Common::String(QuickTimeVrBarPixelsTest::kBarSamples[i].name) == movie.name)
				barSample = &QuickTimeVrBarPixelsTest::kBarSamples[i];
		}

		TS_ASSERT(barSample != nullptr);

		if (!barSample)
			return;

		for (int r = 0; r < 3; r++) {
			for (int d = 0; d < 2; d++) {
				Common::MemoryReadStream stream(bytes.data(), bytes.size());
				QuickTime::MovieInfo info;
				QuickTime::Version parseVersion = QuickTime::kVersion2_12;

				TS_ASSERT(QuickTime::parse(&stream, parseVersion, info));

				QuickTimeVr::StreamMovieSource source(info, &stream);
				QuickTime::Version version = kReleases[r];
				const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(kDepths[d]);
				ClockHost host;
				MovieDecoder decoder(source);
				QuickTimeVr::PlayerOptions options;

				options.version = version;
				options.source = &source;
				options.tiles = &decoder;
				options.host = &host;
				options.display = &display;
				options.resources = &pack;

				Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createPlayer(options));

				TS_ASSERT(player.get() != nullptr);

				if (!player)
					continue;

				const Common::String what = Common::String::format("%s, release %d, %d bits", movie.name, (int)kReleases[r], kDepths[d]);

				runScript(*player, host, movie, *barSample, r, d, display.frameFormat(), kDepths[d], version, pack, what);
			}
		}
	}

	// What the original was made to do, with the same clock: the same presses at the same moments
	void runScript(QuickTimeVr::Player &player, QuickTimeVrOverlayMoviesTest::ClockHost &host, const QuickTimeVrOverlayMoviesTest::PictureSample &movie,
		const QuickTimeVrBarPixelsTest::BarSample &barSample, int r, int d, const Graphics::PixelFormat &format, int bits, QuickTime::Version version,
		const QuickTime::ResourcePack &pack, const Common::String &what) {
		using namespace QuickTimeVrOverlayMoviesTest;

		const bool newest = version >= QuickTime::kVersion5_02;
		const Common::Rect strip = player.barRect();

		TS_ASSERT_EQUALS(strip, Common::Rect(0, movie.height, movie.width, movie.height + QuickTimeVr::kBarHeight));

		Graphics::ManagedSurface surface(movie.width, movie.height + QuickTimeVr::kBarHeight, format);

		surface.fillRect(Common::Rect(movie.width, movie.height + QuickTimeVr::kBarHeight), 0);

		// The middle of the buttons that the script presses. A bar too narrow for the button of the
		// hot spots has none, and the original pressed the middle of an empty rectangle, which is
		// left of the bar.
		QuickTimeVrBarTest::FakeHost layoutHost;
		QuickTimeVr::Bar layoutBar(version, layoutHost, pack);

		const QuickTimeVr::BarRects rects = layoutBar.layout(movie.width);
		const Common::Rect &hotRect = rects.part[QuickTimeVr::kBarHotSpots];
		const Common::Rect &zoomRect = rects.part[QuickTimeVr::kBarZoomIn];
		const Common::Point hot(hotRect.isEmpty() ? -2 : (hotRect.left + hotRect.right) / 2, movie.height + 8);
		const Common::Point zoom((zoomRect.left + zoomRect.right) / 2, movie.height + 8);

		host.now = 1000;
		player.idle();
		draw(player, surface, strip);
		compare(what + ", at rest", surface, movie, barSample, r, d, 0, bits);

		host.now = 1010;
		press(player, hot, true);

		if (newest) {
			press(player, hot, false);
			host.now = 1030;
			player.idle();
			draw(player, surface, strip);
			compare(what + ", hot spots on", surface, movie, barSample, r, d, 1, bits);

			host.now = 1050;
			press(player, hot, true);
			press(player, hot, false);
			host.now = 1070;
			player.idle();
			draw(player, surface, strip);
			compare(what + ", hot spots off", surface, movie, barSample, r, d, 2, bits);
		} else {
			host.now = 1030;
			player.idle();
			draw(player, surface, strip);
			compare(what + ", hot spots held", surface, movie, barSample, r, d, 1, bits);

			host.now = 1050;
			press(player, hot, false);
			host.now = 1200;
			player.idle();
			player.idle();
			draw(player, surface, strip);
			compare(what + ", hot spots waiting", surface, movie, barSample, r, d, 2, bits);
		}

		host.now = 1300;
		press(player, zoom, true);
		host.now = 1330;
		player.idle();
		draw(player, surface, strip);
		compare(what + ", zoom in held", surface, movie, barSample, r, d, 3, bits);

		host.now = 1360;
		press(player, zoom, false);
		host.now = 1400;
		player.idle();
		draw(player, surface, strip);
		compare(what + ", zoom in let go", surface, movie, barSample, r, d, 4, bits);
	}

	// A press or a release. The original was told of the mouse by calls and its pointer was
	// somewhere else, so that no button named itself: after a release the pointer here leaves too.
	static void press(QuickTimeVr::Player &player, const Common::Point &where, bool down) {
		Common::Event event;

		event.type = down ? Common::EVENT_LBUTTONDOWN : Common::EVENT_LBUTTONUP;
		event.mouse = where;
		player.handleEvent(event);

		if (!down) {
			event.type = Common::EVENT_MOUSEMOVE;
			event.mouse = Common::Point(-1000, -1000);
			player.handleEvent(event);
		}
	}

	static void draw(QuickTimeVr::Player &player, Graphics::ManagedSurface &surface, const Common::Rect &strip) {
		player.draw(surface);
		player.drawBar(surface, strip);
	}

	void compare(const Common::String &what, const Graphics::ManagedSurface &surface, const QuickTimeVrOverlayMoviesTest::PictureSample &movie,
		const QuickTimeVrBarPixelsTest::BarSample &barSample, int r, int d, int state, int bits) {
		using namespace QuickTimeVrOverlayMoviesTest;

		const int bottom = movie.height + QuickTimeVr::kBarHeight;

		check(what + ", bar", QuickTimeVrBarTest::hashOfRows(surface, movie.height, bottom, movie.width, bits), barSample.bars[r][state][d]);

		// The picture is compared at 32 bits where the table of pictures has a hash for the state:
		// the pictures of 15 bits are made from tiles that the original converts with a dither of
		// its own
		const char *expected = movie.pictures[r][state];

		if (bits == 32 && *expected) {
			_compared++;
			check(what + ", picture", QuickTimeVrBarTest::hashOfRows(surface, 0, movie.height, movie.width, bits), expected);
		}
	}

	void check(const Common::String &what, const Common::String &got, const char *expected) {
		const Common::String message = Common::String::format("%s: got %s, wanted %s", what.c_str(), got.c_str(), expected);

		TSM_ASSERT(message.c_str(), got == Common::String(expected));
	}

	bool _systemInstalled;
	NullGraphicsManager *_graphics;
	int _compared;
};
