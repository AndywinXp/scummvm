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

#include "common/rect.h"

#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The clip of a movie, a rectangle or a region. The clip is placed by the matrix of the movie. It
// limits what the tracks show: the box of the movie is the bounds of the part of the tracks that
// the clip covers, and the picture is that part, with the white of the window where the clip
// leaves a hole. A clip that equals the box, or is larger, takes nothing away.
//
// The movie is a track of one raw picture of 8 by 6 pixels, each pixel a colour of its own, so
// that the picture tells which part of the track is shown.

namespace QuickTimeModernMovieClipTest {

using QuickTimeModernMovieTest::Bytes;
using QuickTimeModernMovieTest::Writer;

const int kWidth = 8;
const int kHeight = 6;
const uint32 kDuration = 600;

inline void sourceColor(int x, int y, byte &red, byte &green, byte &blue) {
	red = (byte)(20 + 25 * x);
	green = (byte)(20 + 35 * y);
	blue = 90;
}

/**
 * A clip that is a rectangle: the size of the region, its bounds and nothing
 * else.
 */
inline Bytes rectangleClip(int left, int top, int right, int bottom) {
	Writer region;
	region.u16(10).u16((uint32)top).u16((uint32)left).u16((uint32)bottom).u16((uint32)right);
	return region.data();
}

/**
 * A clip that is not a rectangle: the rows 0 to 2 of the track from the column 0 to the column 3,
 * and the rows 3 to 5 across all of it, in the scan line form of a QuickDraw region.
 */
inline Bytes shapedClip() {
	Writer region;
	region.u16(36).u16(0).u16(0).u16(kHeight).u16(kWidth);
	region.u16(0).u16(0).u16(4).u16(0x7FFF);
	region.u16(3).u16(4).u16(8).u16(0x7FFF);
	region.u16(6).u16(0).u16(8).u16(0x7FFF);
	region.u16(0x7FFF);
	return region.data();
}

/** Whether the point of the track is inside the clip of shapedClip(). */
inline bool insideShape(int x, int y) {
	return y >= 3 || x < 4;
}

/**
 * The file of the movie: the picture, and the header of the movie with the translation of the
 * matrix of the movie and the clip, when there is one.
 */
inline Bytes movieFile(const Bytes &clip, int moveX, int moveY) {
	using namespace QuickTimeTestAtoms;

	Writer pixels;
	for (int y = 0; y < kHeight; y++) {
		for (int x = 0; x < kWidth; x++) {
			byte red, green, blue;
			sourceColor(x, y, red, green, blue);
			pixels.u8(red).u8(green).u8(blue);
		}
	}

	TrackSpec track;
	track.id = 1;
	track.flags = 15;
	track.duration = kDuration;
	track.width = kWidth;
	track.height = kHeight;
	track.mediaDuration = kDuration;
	track.descriptions.push_back(videoDescription("raw ", kWidth, kHeight, 24));
	track.times.push_back(RunSpec(1, kDuration));
	track.chunks.push_back(ChunkSpec(1, 1, 1));
	track.sizes.push_back(kWidth * kHeight * 3);
	track.offsets.push_back(8);

	Writer header;
	header.u32(0).u32(0xD0000000).u32(0xD0000001).u32(600).u32(kDuration).u32(0x10000).u16(0x100).zeros(10);
	const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, (uint32)moveX << 16, (uint32)moveY << 16, 0x40000000};
	for (int i = 0; i < 9; i++)
		header.u32(matrix[i]);

	header.u32(0).u32(0).u32(0).u32(0).u32(0).u32(0).u32(100);

	Bytes body = atom("mvhd", header.data());
	if (!clip.empty())
		body = join(body, atom("clip", atom("crgn", clip)));

	body = join(body, trak(track));
	return join(atom("mdat", pixels.data()), atom("moov", body));
}

} // End of namespace QuickTimeModernMovieClipTest

class QuickTimeModernMovieClipTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::Bytes Bytes;

	QuickTimeModernIcmTest::IcmWorld *_world;

	static QuickTime::Version release(uint index) {
		static const QuickTime::Version kReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return kReleases[index];
	}

	// The picture of the movie at the start: it has the size of the box, and each pixel is the
	// pixel of the track that lies there when the clip covers it, white when it does not
	static void checkPicture(ModernMovie *movie, const Common::Rect &box, int moveX, int moveY, const Common::Rect &clip, bool shaped) {
		const Graphics::Surface *surface = movie->render();
		TS_ASSERT(surface != nullptr);
		if (!surface)
			return;

		TS_ASSERT_EQUALS(surface->w, box.width());
		TS_ASSERT_EQUALS(surface->h, box.height());
		if (surface->w != box.width() || surface->h != box.height())
			return;

		for (int y = 0; y < surface->h; y++) {
			for (int x = 0; x < surface->w; x++) {
				// Where the pixel is in the track and in the plane of the clip, which the
				// matrix of the movie moves along with the track
				const int trackX = box.left + x - moveX;
				const int trackY = box.top + y - moveY;
				const bool onTrack = trackX >= 0 && trackX < QuickTimeModernMovieClipTest::kWidth && trackY >= 0 && trackY < QuickTimeModernMovieClipTest::kHeight;
				const bool inClip = clip.contains(trackX, trackY) && (!shaped || QuickTimeModernMovieClipTest::insideShape(trackX, trackY));

				byte expected[3] = {255, 255, 255};
				if (onTrack && inClip)
					QuickTimeModernMovieClipTest::sourceColor(trackX, trackY, expected[0], expected[1], expected[2]);

				uint8 red, green, blue;
				surface->format.colorToRGB(*(const uint32 *)surface->getBasePtr(x, y), red, green, blue);
				if (red != expected[0] || green != expected[1] || blue != expected[2]) {
					TS_FAIL(Common::String::format("pixel %d,%d is %d,%d,%d, expected %d,%d,%d", x, y, red, green, blue, expected[0], expected[1], expected[2]).c_str());
					return;
				}
			}
		}
	}

	static void run(QuickTime::Version version, const Bytes &clip, int moveX, int moveY, const Common::Rect &clipRect, bool shaped, const Common::Rect &expectedBox) {
		Rig rig(version, false, 32);
		ModernMovie *movie = rig.openFile(QuickTimeModernMovieClipTest::movieFile(clip, moveX, moveY));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		TS_ASSERT_EQUALS(movie->box(), expectedBox);
		movie->setCurrentTime(0);
		checkPicture(movie, movie->box(), moveX, moveY, clipRect, shaped);
		rig.runtime().closeMovie(movie);
	}

public:
	void setUp() { _world = new QuickTimeModernIcmTest::IcmWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void testAMovieWithoutClipShowsAllOfItsTrack() {
		for (uint r = 0; r < 3; r++)
			run(release(r), Bytes(), 0, 0, Common::Rect(-100, -100, 100, 100), false, Common::Rect(8, 6));
	}

	void testARectangleSmallerThanTheBoxCutsTheMovie() {
		for (uint r = 0; r < 3; r++)
			run(release(r), QuickTimeModernMovieClipTest::rectangleClip(2, 1, 6, 5), 0, 0, Common::Rect(2, 1, 6, 5), false, Common::Rect(2, 1, 6, 5));
	}

	void testARectangleThatEqualsTheBoxTakesNothingAway() {
		for (uint r = 0; r < 3; r++)
			run(release(r), QuickTimeModernMovieClipTest::rectangleClip(0, 0, 8, 6), 0, 0, Common::Rect(8, 6), false, Common::Rect(8, 6));
	}

	void testARectangleLargerThanTheBoxTakesNothingAway() {
		for (uint r = 0; r < 3; r++)
			run(release(r), QuickTimeModernMovieClipTest::rectangleClip(-2, -2, 12, 10), 0, 0, Common::Rect(-2, -2, 12, 10), false, Common::Rect(8, 6));
	}

	void testARegionLeavesAHoleInThePicture() {
		for (uint r = 0; r < 3; r++)
			run(release(r), QuickTimeModernMovieClipTest::shapedClip(), 0, 0, Common::Rect(8, 6), true, Common::Rect(8, 6));
	}

	void testTheMatrixOfTheMovieMovesTheClipWithTheTracks() {
		for (uint r = 0; r < 3; r++) {
			// The clip is placed by the matrix of the movie, as the track is: the part that is shown
			// is the same, at another place
			run(release(r), QuickTimeModernMovieClipTest::rectangleClip(2, 1, 6, 5), 3, 2, Common::Rect(2, 1, 6, 5), false, Common::Rect(5, 3, 9, 7));
			run(release(r), QuickTimeModernMovieClipTest::shapedClip(), 3, 2, Common::Rect(8, 6), true, Common::Rect(3, 2, 11, 8));
		}
	}
};
