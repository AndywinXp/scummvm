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

// The bar drawn from the real resource pack against the bars that the original drew under the
// sample movies: at rest, with the button of the hot spots pressed, with the button of zoom in held
// and after it, at the three releases and at 32 and 15 bits; and a bar with all its buttons, the
// speaker at the four volumes, the button that moves an object, and the texts that the buttons
// show. QUICKTIME_RESOURCE_PACK names the pack (dists/engine-data/quicktime.dat); without it the
// tests pass at once.

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/vr_bar_pixels_data.h"
#include "test/video/quicktime/vr_bar_support.h"

namespace QuickTimeVrBarPixelsTest {

// The time of the clock of the original in milliseconds as the sixtieths of a second that its
// controller read
uint32 ticksOf(uint32 milliseconds) {
	return 3u * (milliseconds / 5u) / 10u;
}

Common::String hashOfBar(const Graphics::ManagedSurface &surface, int width, int bits) {
	return QuickTimeVrBarTest::hashOfRows(surface, 0, QuickTimeVr::kBarHeight, width, bits);
}

// The real resource pack that QUICKTIME_RESOURCE_PACK names; none when it is not set or cannot be
// read
class RealPack {
public:
	RealPack() {
		const Common::String path = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");
		Common::Array<byte> bytes;

		if (path.empty() || !QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return;

		Common::MemoryReadStream stream(bytes.data(), bytes.size());

		_pack.reset(QuickTime::ResourcePack::open(stream));
		TS_ASSERT(_pack.get() != nullptr);
	}

	QuickTime::ResourcePack *pack() { return _pack.get(); }

private:
	Common::ScopedPtr<QuickTime::ResourcePack> _pack;
};

const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

} // End of namespace QuickTimeVrBarPixelsTest

class QuickTimeVrBarPixelsTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeVrBarPixelsTestSuite() : _systemInstalled(false), _compared(0) {}

	void setUp() {
		_systemInstalled = false;
#if NULL_OSYSTEM_IS_AVAILABLE
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK").empty())
			return;

		Common::install_null_g_system();
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	void testBarsAgainstTheOriginal() {
		using namespace QuickTimeVrBarPixelsTest;

		if (!_systemInstalled)
			return;

		RealPack real;
		QuickTime::ResourcePack *pack = real.pack();

		if (!pack)
			return;

		static const int kDepths[2] = {32, 15};

		_compared = 0;

		for (uint m = 0; m < ARRAYSIZE(kBarSamples); m++) {
			const BarSample &sample = kBarSamples[m];

			for (int r = 0; r < 3; r++) {
				for (int d = 0; d < 2; d++) {
					checkSample(sample, *pack, kReleases[r], kDepths[d], r, d);
				}
			}
		}

		// Ten movies, three releases, two depths and five states
		TS_ASSERT_EQUALS(_compared, 300);
	}

	// A bar with every button, the help button and the size box at the right end, and the speaker
	// for each volume: loud, medium, low, silent and switched off.
	void testFullBarAgainstTheOriginal() {
		using namespace QuickTimeVrBarPixelsTest;

		if (!_systemInstalled)
			return;

		RealPack real;
		QuickTime::ResourcePack *pack = real.pack();

		if (!pack)
			return;

		static const int kVolumes[5] = {256, 150, 50, 0, -256};

		for (int r = 0; r < 3; r++) {
			QuickTime::Version version = kReleases[r];
			QuickTimeVrBarTest::FakeHost host;
			QuickTimeVr::Bar bar(version, host, *pack);
			Graphics::ManagedSurface surface(500, QuickTimeVr::kBarHeight, QuickTime::DisplayModel::forDepth(32).frameFormat());

			bar.setWidth(500);
			bar.setFlags(0x80000000u | QuickTimeVr::kBarExtendedVolume);
			bar.setFlags(0x20);
			bar.setSizeBox(true);

			for (int v = 0; v < 5; v++) {
				host.volumeValue = kVolumes[v];
				bar.draw(surface, Common::Rect(0, 0, 500, QuickTimeVr::kBarHeight));

				const Common::String what = Common::String::format("release %d, volume %d", (int)kReleases[r], kVolumes[v]);

				TSM_ASSERT_EQUALS(what.c_str(), hashOfBar(surface, 500, 32), Common::String(kFullBars[r][v]));
			}
		}
	}

	// The button that moves an object looks pressed while the object is moved by a press and as it
	// was when it is switched off again.
	void testTranslateButtonAgainstTheOriginal() {
		using namespace QuickTimeVrBarPixelsTest;

		if (!_systemInstalled)
			return;

		RealPack real;
		QuickTime::ResourcePack *pack = real.pack();

		if (!pack)
			return;

		const BarSample *skull = nullptr;

		for (uint i = 0; i < ARRAYSIZE(kBarSamples); i++) {
			if (Common::String(kBarSamples[i].name) == "skull")
				skull = &kBarSamples[i];
		}

		TS_ASSERT(skull != nullptr);

		if (!skull)
			return;

		for (int r = 0; r < 3; r++) {
			QuickTime::Version version = kReleases[r];
			QuickTimeVrBarTest::FakeHost host;
			QuickTimeVr::Bar bar(version, host, *pack);
			Graphics::ManagedSurface surface(skull->width, QuickTimeVr::kBarHeight, QuickTime::DisplayModel::forDepth(32).frameFormat());
			const Common::Rect area(0, 0, skull->width, QuickTimeVr::kBarHeight);
			const Common::Rect &translate = bar.layout(skull->width).part[QuickTimeVr::kBarTranslate];
			const Common::Point where((translate.left + translate.right) / 2, QuickTimeVr::kBarHeight / 2);

			host.hotAvailable = false;
			host.translate = true;
			bar.setWidth(skull->width);

			TS_ASSERT(bar.mouseDown(where));
			bar.mouseUp(where);
			bar.draw(surface, area);
			TS_ASSERT_EQUALS(hashOfBar(surface, skull->width, 32), Common::String(kTranslateBars[r]));

			TS_ASSERT(bar.mouseDown(where));
			bar.mouseUp(where);
			bar.draw(surface, area);
			TS_ASSERT_EQUALS(hashOfBar(surface, skull->width, 32), Common::String(skull->bars[r][0][0]));
		}
	}

	// The pointer over each button of the bar names it in the words of the pack, in a lighter
	// colour for a button that does not answer; with the keys on the zoom buttons name their keys.
	// The status area has no name.
	void testHoverTextsAgainstTheOriginal() {
		using namespace QuickTimeVrBarPixelsTest;

		if (!_systemInstalled)
			return;

		RealPack real;
		QuickTime::ResourcePack *pack = real.pack();

		if (!pack)
			return;

		static const char *const kNames[2][5] = {
			{"Back", "Zoom Out", "Zoom In", "Show Hot Spots", "Drag Zoomed Object (Control and Alt Keys)"},
			{"Back", "Zoom Out (Control Key)", "Zoom In (Shift Key)", "Show Hot Spots", "Drag Zoomed Object (Control and Alt Keys)"}
		};
		static const bool kDimmed[5] = {true, false, false, false, true};
		static const int kParts[5] = {QuickTimeVr::kBarBack, QuickTimeVr::kBarZoomOut, QuickTimeVr::kBarZoomIn, QuickTimeVr::kBarHotSpots,
			QuickTimeVr::kBarTranslate};

		for (int r = 0; r < 3; r++) {
			for (int keys = 0; keys < 2; keys++) {
				QuickTime::Version version = kReleases[r];
				QuickTimeVrBarTest::FakeHost host;
				QuickTimeVr::Bar bar(version, host, *pack);

				host.keys = keys != 0;
				bar.setWidth(500);
				bar.enter();

				const QuickTimeVr::BarRects rects = bar.layout(500);

				for (int i = 0; i < 5; i++) {
					const Common::Rect &rect = rects.part[kParts[i]];

					bar.hover(Common::Point((rect.left + rect.right) / 2, 8));
					TS_ASSERT_EQUALS(bar.statusText(), Common::String(kNames[keys][i]));
					TS_ASSERT_EQUALS(bar.look().dimmed, kDimmed[i]);
				}

				bar.hover(Common::Point(300, 8));
				TS_ASSERT_EQUALS(bar.statusText(), Common::String());
				TS_ASSERT(!bar.look().dimmed);

				// With the pointer gone there is no text
				bar.hover(Common::Point(10, 8));
				bar.leave();
				TS_ASSERT_EQUALS(bar.statusText(), Common::String());
			}
		}
	}

private:
	// What the script of the original does to the bar, step by step, with the clock that it was
	// given
	void checkSample(const QuickTimeVrBarPixelsTest::BarSample &sample, const QuickTime::ResourcePack &pack, QuickTime::Version release, int depth,
		int releaseIndex, int column) {
		using namespace QuickTimeVrBarPixelsTest;

		QuickTimeVrBarTest::FakeHost host;
		QuickTimeVr::Bar bar(release, host, pack);
		const Graphics::PixelFormat format = QuickTime::DisplayModel::forDepth(depth).frameFormat();
		Graphics::ManagedSurface surface(sample.width, QuickTimeVr::kBarHeight, format);
		const bool newest = release >= QuickTime::kVersion5_02;
		const Common::String what = Common::String::format("%s, release %d, %d bits", sample.name, (int)release, depth);

		TS_ASSERT(bar.valid());

		host.hotAvailable = sample.hotSpots;
		host.translate = sample.translate;
		bar.setWidth(sample.width);
		surface.fillRect(Common::Rect(sample.width, QuickTimeVr::kBarHeight), 0);

		const QuickTimeVr::BarRects rects = bar.layout(sample.width);
		const Common::Rect &hot = rects.part[QuickTimeVr::kBarHotSpots];
		const Common::Rect &zoomIn = rects.part[QuickTimeVr::kBarZoomIn];
		const Common::Point hotPoint((hot.left + hot.right) / 2, QuickTimeVr::kBarHeight / 2);
		const Common::Point zoomPoint((zoomIn.left + zoomIn.right) / 2, QuickTimeVr::kBarHeight / 2);
		const Common::Rect area(0, 0, sample.width, QuickTimeVr::kBarHeight);

		host.now = ticksOf(1000);
		bar.idle();
		bar.draw(surface, area);
		compare((what + ", at rest"), surface, sample.width, depth, sample.bars[releaseIndex][0][column]);

		// The button of the hot spots: pressed and held in the older releases, clicked in the
		// newest
		host.now = ticksOf(1010);
		bar.mouseDown(hotPoint);

		if (newest) {
			bar.mouseUp(hotPoint);
			host.now = ticksOf(1030);
			bar.idle();
			bar.draw(surface, area);
			compare((what + ", hot spots on"), surface, sample.width, depth, sample.bars[releaseIndex][1][column]);

			host.now = ticksOf(1050);
			bar.mouseDown(hotPoint);
			bar.mouseUp(hotPoint);
			host.now = ticksOf(1070);
			bar.idle();
			bar.draw(surface, area);
			compare((what + ", hot spots off"), surface, sample.width, depth, sample.bars[releaseIndex][2][column]);
		} else {
			host.now = ticksOf(1030);
			bar.idle();
			bar.draw(surface, area);
			compare((what + ", hot spots held"), surface, sample.width, depth, sample.bars[releaseIndex][1][column]);

			host.now = ticksOf(1050);
			bar.mouseUp(hotPoint);
			host.now = ticksOf(1200);
			bar.idle();
			bar.idle();
			bar.draw(surface, area);
			compare((what + ", hot spots waiting"), surface, sample.width, depth, sample.bars[releaseIndex][2][column]);
		}

		host.now = ticksOf(1300);
		bar.mouseDown(zoomPoint);
		host.now = ticksOf(1330);
		bar.idle();
		bar.draw(surface, area);
		compare((what + ", zoom in held"), surface, sample.width, depth, sample.bars[releaseIndex][3][column]);

		host.now = ticksOf(1360);
		bar.mouseUp(zoomPoint);
		host.now = ticksOf(1400);
		bar.idle();
		bar.draw(surface, area);
		compare((what + ", zoom in let go"), surface, sample.width, depth, sample.bars[releaseIndex][4][column]);
	}

	void compare(const Common::String &what, const Graphics::ManagedSurface &surface, int width, int depth, const char *expected) {
		using namespace QuickTimeVrBarPixelsTest;

		_compared++;
		TSM_ASSERT_EQUALS(what.c_str(), hashOfBar(surface, width, depth), Common::String(expected));
	}

	bool _systemInstalled;
	int _compared;
};
