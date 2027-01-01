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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_PALETTE_H
#define TEST_VIDEO_QUICKTIME_MODERN_PALETTE_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/modern/codec_formats.h"

// The palette that the modern engine hands to a host at the indexed displays: the host reads
// paletteChanged() and palette() after render().
class QuickTimeModernPaletteTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	// The first picture reports the palette of the display, and the palette is not reported again
	void testFirstPictureReportsThePalette() {
		const uint depths[] = {1, 2, 4, 8};

		for (uint i = 0; i < 3; i++) {
			for (uint d = 0; d < ARRAYSIZE(depths); d++) {
				PaletteRig rig(QuickTimeVrGlueTest::modernReleases()[i], QuickTime::DisplayModel::forDepth(depths[d]));
				QuickTime::Movie *movie = rig.open(indexedMovie(false));
				TS_ASSERT(movie != nullptr);
				if (!movie)
					continue;

				movie->setActive(true);
				rig.clock.advance(20);
				rig.runtime()->task();
				TS_ASSERT(movie->render() != nullptr);
				TS_ASSERT(movie->paletteChanged());

				QuickTimeModern::DescriptionPalette expected;
				TS_ASSERT(QuickTimeModern::displayPalette(depths[d], expected));
				TS_ASSERT(movie->palette() != nullptr);
				if (movie->palette())
					TS_ASSERT(memcmp(movie->palette(), expected.rgb, (1u << depths[d]) * 3) == 0);

				rig.clock.advance(20);
				rig.runtime()->task();
				movie->render();
				TS_ASSERT(!movie->paletteChanged());
			}
		}
	}

	// A display that follows the movie shows the colour table of the movie
	void testMoviePaletteFollowsTheColorTable() {
		for (uint i = 0; i < 3; i++) {
			QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
			display.paletteMode = QuickTime::DisplayModel::kPaletteMovie;
			PaletteRig rig(QuickTimeVrGlueTest::modernReleases()[i], display);
			QuickTime::Movie *movie = rig.open(indexedMovie(true));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			movie->setActive(true);
			rig.clock.advance(20);
			rig.runtime()->task();
			movie->render();
			TS_ASSERT(movie->paletteChanged());
			TS_ASSERT(movie->palette() != nullptr);

			if (movie->palette()) {
				for (uint c = 0; c < 256; c++) {
					TS_ASSERT_EQUALS(movie->palette()[c * 3], (byte)(255 - c));
					TS_ASSERT_EQUALS(movie->palette()[c * 3 + 1], (byte)c);
					TS_ASSERT_EQUALS(movie->palette()[c * 3 + 2], (byte)(c / 2));
				}
			}
		}
	}

private:
	// A runtime of a release at a display, with a clock that the test turns
	class PaletteRig {
	public:
		PaletteRig(QuickTime::Version version, const QuickTime::DisplayModel &display) : _runtime(nullptr) {
			QuickTime::Options options;
			options.timeSource = &clock;
			options.display = display;
			_runtime = QuickTime::Runtime::create(version, options);
		}

		~PaletteRig() { delete _runtime; }

		QuickTime::Runtime *runtime() { return _runtime; }

		QuickTime::Movie *open(const QuickTimeTestAtoms::Bytes &bytes) {
			_bytes = bytes;
			return _runtime ? _runtime->openMovie(new Common::MemoryReadStream(_bytes.data(), _bytes.size()), DisposeAfterUse::YES) : nullptr;
		}

		QuickTimeVrGlueTest::ManualClock clock;

	private:
		QuickTime::Runtime *_runtime;
		QuickTimeTestAtoms::Bytes _bytes;
	};

	// One frame of raw 8-bit pictures; the movie holds a colour table of 256 entries when asked
	static QuickTimeTestAtoms::Bytes indexedMovie(bool withColorTable) {
		using namespace QuickTimeTestAtoms;

		const uint32 width = 8;
		const uint32 height = 8;
		Writer pictures;
		for (uint32 i = 0; i < width * height; i++)
			pictures.u8((byte)(i * 4));

		TrackSpec track;
		track.id = 1;
		track.flags = 15;
		track.duration = 40;
		track.width = width;
		track.height = height;
		track.mediaDuration = 40;
		track.descriptions.push_back(videoDescription("raw ", width, height, 8));
		track.times.push_back(RunSpec(1, 40));
		track.chunks.push_back(ChunkSpec(1, 1, 1));
		track.sizes.push_back(width * height);
		track.offsets.push_back(8);

		Bytes body = mvhd(600, 40);

		if (withColorTable) {
			Writer table;
			table.u32(0).u16(0x8000).u16(255);
			for (uint c = 0; c < 256; c++)
				table.u16(c).u16((255 - c) << 8).u16(c << 8).u16((c / 2) << 8);

			body = join(body, atom("ctab", table.data()));
		}

		body = join(body, trak(track));
		return join(atom("mdat", pictures.data()), atom("moov", body));
	}

	QuickTimeVrGlueTest::GlueWorld *_world;
};

#endif
