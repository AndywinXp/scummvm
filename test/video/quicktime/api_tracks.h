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

#ifndef TEST_VIDEO_QUICKTIME_API_TRACKS_H
#define TEST_VIDEO_QUICKTIME_API_TRACKS_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller.h"
#include "test/video/quicktime/modern_toolbox_api.h"
#include "video/quicktime/api.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/modern/errors.h"

// The calls of Movies.h on tracks and media, made through Runtime::api(): the tracks of a movie, what a track and its media tell, the
// samples, the clip and the matte, the pictures and the references between tracks. The movies are those of the neighbouring tests.

namespace QuickTimeApiTracksTest {

using namespace QuickTimeTestAtoms;

typedef QuickTimeModernMovieTest::Tracks Tracks;

static const QuickTime::Version kLegacyReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};

// A track whose header is followed by the atoms in extra (its references, its user data)
static Bytes trackWith(const TrackSpec &t, const Bytes &extra) {
	Bytes body = join(tkhd(t), extra);
	if (t.hasEdits)
		body = join(body, atom("edts", elst(t.edits)));

	Bytes dref = atom("dref", Writer().u32(0).u32(1).u32(12).tag("alis").u32(1).data());
	Bytes minf = join(hdlr("dhlr", "alis", "Handler"), atom("dinf", dref), stbl(t));
	Bytes mdia = atom("mdia", join(mdhd(t), hdlr("mhlr", t.mediaType, "Media"), atom("minf", minf)));
	return atom("trak", join(body, mdia));
}

// The file of tracks that carry atoms after their headers; the atoms of extras[i] belong to track i
static Bytes fileWithExtras(const Tracks &tracks, const Common::Array<Bytes> &extras) {
	Bytes body = QuickTimeModernMovieTest::Rig::header(1200, 0x10000, 0x100);
	for (uint i = 0; i < tracks.size(); i++)
		body = join(body, trackWith(tracks[i], i < extras.size() ? extras[i] : Bytes()));

	return join(atom("mdat", Writer().zeros(64).data()), atom("moov", body));
}

// Four samples of 8 bytes, 300 units long, in the data of the file; the second and the fourth are not key frames
static TrackSpec samplesTrack() {
	TrackSpec spec = videoTrack(4, 300);
	spec.id = 1;
	spec.duration = 1200;
	spec.mediaType = "fake";
	spec.width = 64;
	spec.height = 48;
	spec.hasSync = true;
	spec.sync.clear();
	spec.sync.push_back(1);
	spec.sync.push_back(3);
	spec.sizes.clear();
	spec.offsets.clear();
	for (uint i = 0; i < 4; i++) {
		spec.sizes.push_back(8);
		spec.offsets.push_back(8 + 8 * i);
	}

	return spec;
}

} // End of namespace QuickTimeApiTracksTest

class QuickTimeApiTracksTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeApiTracksTest::Tracks Tracks;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_tracks_of_a_movie_are_counted_and_found_by_index_id_and_type() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(7, 1200));
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), 2);
			TS_ASSERT_EQUALS(api.getMovieTrackCount(nullptr), 0);

			// The index counts from 1
			TS_ASSERT_EQUALS(api.getMovieIndTrack(movie, 1), movie->track(0));
			TS_ASSERT_EQUALS(api.getMovieIndTrack(movie, 2), movie->track(1));
			TS_ASSERT(api.getMovieIndTrack(movie, 0) == nullptr);
			TS_ASSERT(api.getMovieIndTrack(movie, 3) == nullptr);
			TS_ASSERT(api.getMovieIndTrack(nullptr, 1) == nullptr);

			QuickTime::Track *seven = api.getMovieTrack(movie, 7);
			TS_ASSERT_EQUALS(seven, movie->track(1));
			TS_ASSERT_EQUALS(api.getTrackID(seven), 7u);
			TS_ASSERT_EQUALS(api.getTrackID(nullptr), 0u);
			api.getMoviesError();
			TS_ASSERT(api.getMovieTrack(movie, 5) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kTrackIDNotFound);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			const uint32 byType = 1;
			const uint32 enabledOnly = 4;
			const QuickTime::OSType fake = MKTAG('f', 'a', 'k', 'e');
			TS_ASSERT_EQUALS(api.getMovieIndTrackType(movie, 1, fake, byType), movie->track(0));
			TS_ASSERT_EQUALS(api.getMovieIndTrackType(movie, 2, fake, byType), movie->track(1));
			TS_ASSERT(api.getMovieIndTrackType(movie, 3, fake, byType) == nullptr);
			TS_ASSERT(api.getMovieIndTrackType(movie, 1, MKTAG('s', 'o', 'u', 'n'), byType) == nullptr);

			api.setTrackEnabled(movie->track(0), false);
			TS_ASSERT_EQUALS(api.getMovieIndTrackType(movie, 1, fake, byType | enabledOnly), movie->track(1));

			// One way of choosing at a time
			TS_ASSERT(api.getMovieIndTrackType(movie, 1, fake, byType | 2) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kParamErr);
		}
	}

	void test_a_track_is_enabled_and_tells_its_usage_layer_volume_and_alternate() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			for (uint i = 0; i < 3; i++) {
				tracks.push_back(QuickTimeModernMovieTest::fakeTrack(i + 1, 1200));
				tracks.back().alternateGroup = i == 1 ? 0 : 1;
			}

			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Track *track = api.getMovieIndTrack(movie, 2);
			TS_ASSERT(api.getTrackEnabled(track));
			TS_ASSERT(!api.getTrackEnabled(nullptr));
			api.setTrackEnabled(track, false);
			TS_ASSERT(!api.getTrackEnabled(track));
			TS_ASSERT(!track->enabled());
			api.setTrackEnabled(track, true);
			TS_ASSERT(api.getTrackEnabled(track));

			// The usage is read without the enabled flag
			TS_ASSERT_EQUALS(api.getTrackUsage(track), (int32)QuickTime::kTrackUsageInMovie);
			api.setTrackUsage(track, QuickTime::kTrackUsageInMovie | QuickTime::kTrackUsageInPreview);
			TS_ASSERT_EQUALS(api.getTrackUsage(track), (int32)(QuickTime::kTrackUsageInMovie | QuickTime::kTrackUsageInPreview));
			TS_ASSERT(api.getTrackEnabled(track));

			api.setTrackLayer(track, 5);
			TS_ASSERT_EQUALS(api.getTrackLayer(track), 5);
			TS_ASSERT_EQUALS(track->layer(), 5);

			TS_ASSERT_EQUALS(api.getTrackVolume(track), 0x100);
			api.setTrackVolume(track, 0x80);
			TS_ASSERT_EQUALS(api.getTrackVolume(track), 0x80);
			TS_ASSERT_EQUALS(api.getTrackVolume(nullptr), 0);

			// The tracks of the group 1 are the first and the third; the second has none
			TS_ASSERT_EQUALS(api.getTrackAlternate(movie->track(0)), movie->track(2));
			TS_ASSERT_EQUALS(api.getTrackAlternate(movie->track(2)), movie->track(0));
			TS_ASSERT_EQUALS(api.getTrackAlternate(movie->track(1)), movie->track(1));
			TS_ASSERT(api.getTrackAlternate(nullptr) == nullptr);
		}
	}

	void test_a_track_tells_its_size_its_place_in_the_movie_and_its_matrix() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			TrackSpec spec = QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 80, 60);
			spec.hasEdits = true;
			spec.edits.push_back(EditSpec(240, -1, 0x10000));
			spec.edits.push_back(EditSpec(960, 0, 0x10000));
			spec.mediaDuration = 960;
			Tracks tracks;
			tracks.push_back(spec);
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Track *track = api.getMovieIndTrack(movie, 1);
			TS_ASSERT_EQUALS(api.getTrackDuration(track), 1200);
			TS_ASSERT_EQUALS(api.getTrackOffset(track), 240);
			TS_ASSERT_EQUALS(api.getTrackDuration(nullptr), 0);

			QuickTime::Fixed width = 0;
			QuickTime::Fixed height = 0;
			api.getTrackDimensions(track, &width, &height);
			TS_ASSERT_EQUALS(width, 80 << 16);
			TS_ASSERT_EQUALS(height, 60 << 16);

			// Either size can be left out, and a size that was set is the one that is read
			api.getTrackDimensions(track, &width, nullptr);
			api.setTrackDimensions(track, 40 << 16, 30 << 16);
			api.getTrackDimensions(track, &width, &height);
			TS_ASSERT_EQUALS(width, 40 << 16);
			TS_ASSERT_EQUALS(height, 30 << 16);

			QuickTime::Matrix matrix;
			api.getTrackMatrix(track, &matrix);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x10000);
			TS_ASSERT_EQUALS(matrix.m[2][0], 0);

			matrix.m[2][0] = 10 << 16;
			api.setTrackMatrix(track, &matrix);
			QuickTime::Matrix read;
			api.getTrackMatrix(track, &read);
			TS_ASSERT_EQUALS(read.m[2][0], 10 << 16);
			TS_ASSERT_EQUALS(track->matrix().m[2][0], 10 << 16);
		}
	}

	void test_the_media_of_a_track_is_the_track_and_tells_its_time_scale_language_and_quality() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			TrackSpec spec = QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 80, 60);
			spec.hasEdits = true;
			spec.edits.push_back(EditSpec(240, -1, 0x10000));
			spec.edits.push_back(EditSpec(960, 0, 0x10000));
			spec.language = 5;
			spec.quality = 0x20;
			spec.mediaDuration = 960;
			Tracks tracks;
			tracks.push_back(spec);
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Track *track = api.getMovieIndTrack(movie, 1);
			QuickTime::Media *media = api.getTrackMedia(track);
			TS_ASSERT_EQUALS(media, track);
			TS_ASSERT_EQUALS(api.getMediaTrack(media), track);

			TS_ASSERT_EQUALS(api.getMediaTimeScale(media), 600);
			TS_ASSERT_EQUALS(api.getMediaDuration(media), 960);
			TS_ASSERT_EQUALS(api.getMediaLanguage(media), 5);
			TS_ASSERT_EQUALS(api.getMediaQuality(media), 0x20);
			TS_ASSERT_EQUALS(api.getMediaTimeScale(nullptr), 0);

			// The empty edit at the start shows no media
			TS_ASSERT_EQUALS(api.trackTimeToMediaTime(100, track), -1);
			TS_ASSERT_EQUALS(api.trackTimeToMediaTime(300, track), 60);
			TS_ASSERT_EQUALS(api.trackTimeToMediaTime(1200, track), -1);
			TS_ASSERT_EQUALS(api.trackTimeToMediaTime(300, nullptr), -1);
		}
	}

	void test_the_samples_of_a_media_are_read_by_time_and_by_number() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeApiTracksTest::samplesTrack());
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Media *media = api.getTrackMedia(api.getMovieIndTrack(movie, 1));

			int32 number = 0;
			QuickTime::TimeValue start = -1;
			QuickTime::TimeValue duration = -1;
			api.mediaTimeToSampleNum(media, 650, &number, &start, &duration);
			TS_ASSERT_EQUALS(number, 3);
			TS_ASSERT_EQUALS(start, 600);
			TS_ASSERT_EQUALS(duration, 300);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			api.sampleNumToMediaTime(media, 4, &start, &duration);
			TS_ASSERT_EQUALS(start, 900);
			TS_ASSERT_EQUALS(duration, 300);

			// A number that is no sample leaves the times alone and raises the error
			start = -1;
			api.sampleNumToMediaTime(media, 5, &start, nullptr);
			TS_ASSERT_EQUALS(start, -1);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidSampleNum);

			TS_ASSERT_EQUALS(api.getMediaSampleCount(media), 4);
			TS_ASSERT_EQUALS(api.getMediaSyncSampleCount(media), 2);
			TS_ASSERT_EQUALS(api.getMediaSampleDescriptionCount(media), 1);
			TS_ASSERT_EQUALS(api.getMediaSampleCount(nullptr), 0);

			const QuickTime::SampleDescription *description = nullptr;
			api.getMediaSampleDescription(media, 1, &description);
			TS_ASSERT(description != nullptr);
			if (description)
				TS_ASSERT_EQUALS(description->format, MKTAG('r', 'l', 'e', ' '));

			description = nullptr;
			api.getMediaSampleDescription(media, 2, &description);
			TS_ASSERT(description == nullptr);
		}
	}

	void test_a_sample_is_read_with_its_data_and_its_reference_is_read_without() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeApiTracksTest::samplesTrack());
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Media *media = api.getTrackMedia(api.getMovieIndTrack(movie, 1));

			// The buffer is made as large as the sample, and the calls tell how much they gave
			Common::Array<byte> data;
			data.resize(2, 0xAA);
			int32 size = -1;
			QuickTime::TimeValue sampleTime = -1;
			QuickTime::TimeValue duration = -1;
			const QuickTime::SampleDescription *description = nullptr;
			int32 descriptionIndex = -1;
			int32 count = -1;
			int16 flags = -1;
			TS_ASSERT_EQUALS(api.getMediaSample(media, &data, 0, &size, 650, &sampleTime, &duration, &description, &descriptionIndex, 1, &count, &flags), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(size, 8);
			TS_ASSERT_EQUALS(data.size(), 8u);
			TS_ASSERT_EQUALS((int)data[0], 0);
			TS_ASSERT_EQUALS((int)data[1], 0);
			TS_ASSERT_EQUALS(sampleTime, 600);
			TS_ASSERT_EQUALS(duration, 300);
			TS_ASSERT(description != nullptr);
			TS_ASSERT_EQUALS(descriptionIndex, 1);
			TS_ASSERT_EQUALS(count, 1);
			TS_ASSERT_EQUALS(flags, 0);

			// The second sample is not a key frame
			TS_ASSERT_EQUALS(api.getMediaSample(media, nullptr, 0, &size, 350, &sampleTime, nullptr, nullptr, nullptr, 1, &count, &flags), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(flags, 1);
			TS_ASSERT_EQUALS(size, 8);

			// A buffer that must grow is refused when the caller limits its size
			Common::Array<byte> tiny;
			TS_ASSERT_EQUALS(api.getMediaSample(media, &tiny, 4, &size, 650, nullptr, nullptr, nullptr, nullptr, 1, &count, &flags), -2027);
			TS_ASSERT(tiny.empty());
			TS_ASSERT_EQUALS(size, 0);
			TS_ASSERT_EQUALS(count, 0);

			// The end of the media is no time of a sample
			TS_ASSERT_EQUALS(api.getMediaSample(media, &data, 0, &size, 1200, &sampleTime, &duration, &description, &descriptionIndex, 1, &count, &flags), QuickTimeModern::kInvalidTime);
			TS_ASSERT_EQUALS(size, 0);
			TS_ASSERT_EQUALS(descriptionIndex, 0);

			int32 offset = -1;
			TS_ASSERT_EQUALS(api.getMediaSampleReference(media, &offset, &size, 650, &sampleTime, &duration, &description, &descriptionIndex, 1, &count, &flags), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(offset, 24);
			TS_ASSERT_EQUALS(size, 8);
			TS_ASSERT_EQUALS(sampleTime, 600);
			TS_ASSERT_EQUALS(count, 1);
			TS_ASSERT_EQUALS(api.getMediaSampleReference(media, &offset, &size, -1, nullptr, nullptr, nullptr, nullptr, 1, nullptr, nullptr), QuickTimeModern::kInvalidTime);
			TS_ASSERT_EQUALS(api.getMediaSampleReference(nullptr, &offset, &size, 0, nullptr, nullptr, nullptr, nullptr, 1, nullptr, nullptr), QuickTimeModern::kInvalidMedia);
		}
	}

	void test_the_clip_and_the_matte_of_a_track_are_copies_and_a_point_is_in_the_track_where_it_shows() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Track *track = api.getMovieIndTrack(movie, 1);
			TS_ASSERT(api.getTrackClipRgn(track) == nullptr);

			const QuickTime::Region clip = rect(4, 4, 20, 20);
			api.setTrackClipRgn(track, &clip);
			QuickTime::Region *copy = api.getTrackClipRgn(track);
			TS_ASSERT(copy != nullptr);
			if (copy) {
				TS_ASSERT(copy != track->clip());
				TS_ASSERT(*copy == clip);
				delete copy;
			}

			api.setTrackClipRgn(track, nullptr);
			TS_ASSERT(api.getTrackClipRgn(track) == nullptr);

			Common::Rect bounds;
			Common::Array<byte> alpha;
			TS_ASSERT(!api.getTrackMatte(track, &bounds, &alpha));

			Common::Array<byte> mask;
			for (uint i = 0; i < 16; i++)
				mask.push_back(i < 8 ? 0 : 255);

			api.setTrackMatte(track, Common::Rect(0, 0, 4, 4), mask);
			TS_ASSERT(api.getTrackMatte(track, &bounds, &alpha));
			TS_ASSERT(bounds == Common::Rect(0, 0, 4, 4));
			TS_ASSERT_EQUALS(alpha.size(), 16u);
			TS_ASSERT_EQUALS(alpha[12], 255);

			mask.clear();
			api.setTrackMatte(track, Common::Rect(), mask);
			TS_ASSERT(!api.getTrackMatte(track, nullptr, nullptr));

			movie->setActive(true);
			movie->render();
			TS_ASSERT(api.ptInTrack(track, Common::Point(5, 5)));
			TS_ASSERT(!api.ptInTrack(track, Common::Point(70, 5)));
			TS_ASSERT(!api.ptInTrack(nullptr, Common::Point(5, 5)));
		}
	}

	void test_the_picture_of_a_track_is_made_of_the_track_alone_and_a_time_outside_it_is_refused() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 64, 48));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200, 1, 20, 10));
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			Graphics::Surface *picture = api.getTrackPict(api.getMovieIndTrack(movie, 2), 100);
			TS_ASSERT(picture != nullptr);
			if (picture) {
				TS_ASSERT_EQUALS(picture->w, 20);
				TS_ASSERT_EQUALS(picture->h, 10);
				picture->free();
				delete picture;
			}

			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			TS_ASSERT(api.getTrackPict(api.getMovieIndTrack(movie, 2), 1300) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidTime);
			TS_ASSERT(api.getTrackPict(nullptr, 0) == nullptr);
		}
	}

	void test_the_user_data_of_a_track_is_its_own_list_in_the_order_of_the_file() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200));
			Common::Array<Bytes> extras;
			extras.push_back(atom("udta", join(atom("name", Writer().tag("abcd").data()), atom("name", Writer().tag("efgh").data()))));
			QuickTime::Movie *movie = rig.openFile(QuickTimeApiTracksTest::fileWithExtras(tracks, extras));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			const QuickTime::OSType name = MKTAG('n', 'a', 'm', 'e');
			QuickTime::UserDataView first = api.getTrackUserData(api.getMovieIndTrack(movie, 1));
			TS_ASSERT_EQUALS(first.countType(name), 2);
			TS_ASSERT_EQUALS(api.getTrackUserData(api.getMovieIndTrack(movie, 2)).countType(name), 0);
			TS_ASSERT_EQUALS(api.getTrackUserData(nullptr).countType(name), 0);

			Common::Array<byte> item;
			TS_ASSERT_EQUALS(first.item(name, 2, item), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(item.size(), 4u);
			TS_ASSERT_EQUALS((int)item[0], (int)'e');
		}
	}

	void test_the_references_between_tracks_are_counted_named_and_followed() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(5, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(9, 1200));
			const QuickTime::OSType tmcd = MKTAG('r', 'e', 'f', 'a');
			const QuickTime::OSType chap = MKTAG('r', 'e', 'f', 'b');
			Common::Array<Bytes> extras;
			extras.push_back(atom("tref", join(atom("refa", Writer().u32(9).data()), atom("refb", Writer().u32(5).u32(9).u32(77).data()))));
			QuickTime::Movie *movie = rig.openFile(QuickTimeApiTracksTest::fileWithExtras(tracks, extras));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Track *track = api.getMovieIndTrack(movie, 1);
			TS_ASSERT_EQUALS(api.getTrackReferenceCount(track, tmcd), 1);
			TS_ASSERT_EQUALS(api.getTrackReferenceCount(track, chap), 3);
			TS_ASSERT_EQUALS(api.getTrackReferenceCount(track, MKTAG('r', 'e', 'f', 'z')), 0);

			// The index counts from 1; a track that is not in the movie is no track
			TS_ASSERT_EQUALS(api.getTrackReference(track, tmcd, 1), movie->track(2));
			TS_ASSERT_EQUALS(api.getTrackReference(track, chap, 1), movie->track(1));
			TS_ASSERT_EQUALS(api.getTrackReference(track, chap, 2), movie->track(2));
			TS_ASSERT(api.getTrackReference(track, chap, 3) == nullptr);
			TS_ASSERT(api.getTrackReference(track, chap, 4) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			// A kind of 0 and an index of 0 are not allowed
			TS_ASSERT(api.getTrackReference(track, 0, 1) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kParamErr);
			TS_ASSERT(api.getTrackReference(track, tmcd, 0) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kParamErr);
			TS_ASSERT_EQUALS(api.getTrackReferenceCount(track, 0), 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kParamErr);

			// The kinds in the order of the file: the one after the last is none
			TS_ASSERT_EQUALS(api.getNextTrackReferenceType(track, 0), tmcd);
			TS_ASSERT_EQUALS(api.getNextTrackReferenceType(track, tmcd), chap);
			TS_ASSERT_EQUALS(api.getNextTrackReferenceType(track, chap), 0u);
			TS_ASSERT_EQUALS(api.getNextTrackReferenceType(track, MKTAG('r', 'e', 'f', 'z')), 0u);

			// A track without references answers nothing, whatever it is asked
			QuickTime::Track *plain = api.getMovieIndTrack(movie, 2);
			TS_ASSERT(api.getTrackReference(plain, 0, 0) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.getNextTrackReferenceType(plain, 0), 0u);
			TS_ASSERT_EQUALS(api.getTrackReferenceCount(plain, tmcd), 0);
			TS_ASSERT(api.getTrackReference(nullptr, tmcd, 1) == nullptr);
		}
	}

	void test_the_releases_before_the_third_answer_the_calls_they_have_and_the_first_has_none() {
		using namespace QuickTimeApiTracksTest;
		for (uint r = 0; r < 3; r++) {
			QuickTimeLegacyControllerTest::World world(kLegacyReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::Movie *movie = &world.movie();
			const QuickTime::OSType video = MKTAG('v', 'i', 'd', 'e');
			const QuickTime::OSType sound = MKTAG('s', 'o', 'u', 'n');

			if (kLegacyReleases[r] < QuickTime::kVersion2_01) {
				TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), 0);
				TS_ASSERT(api.getMovieIndTrack(movie, 1) == nullptr);
				TS_ASSERT(api.getMovieIndTrackType(movie, 1, video, 1) == nullptr);
				TS_ASSERT(api.getTrackMedia(movie->track(0)) == nullptr);
				TS_ASSERT_EQUALS(api.getMediaTimeScale(movie->track(0)), 0);
				TS_ASSERT(!api.getTrackEnabled(movie->track(0)));
				TS_ASSERT_EQUALS(api.trackTimeToMediaTime(240, movie->track(0)), -1);
				TS_ASSERT_EQUALS(api.getMediaSample(movie->track(0), nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr, nullptr, 1, nullptr, nullptr),
					QuickTimeModern::kInvalidMedia);
				continue;
			}

			TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), 2);
			QuickTime::Track *first = api.getMovieIndTrack(movie, 1);
			QuickTime::Track *second = api.getMovieIndTrack(movie, 2);
			TS_ASSERT_EQUALS(first, movie->track(0));
			TS_ASSERT_EQUALS(second, movie->track(1));
			TS_ASSERT(api.getMovieIndTrack(movie, 3) == nullptr);

			// Only the choice by the type of the media is there
			TS_ASSERT_EQUALS(api.getMovieIndTrackType(movie, 1, video, 1), first);
			TS_ASSERT_EQUALS(api.getMovieIndTrackType(movie, 1, sound, 1), second);
			TS_ASSERT(api.getMovieIndTrackType(movie, 1, video, 2) == nullptr);

			TS_ASSERT_EQUALS(api.getTrackMedia(first), first);
			TS_ASSERT_EQUALS(api.getMediaTrack(first), first);
			TS_ASSERT(api.getTrackEnabled(first));
			api.setTrackEnabled(first, false);
			TS_ASSERT(!api.getTrackEnabled(first));
			TS_ASSERT_EQUALS(api.getMediaTimeScale(first), 600);
			TS_ASSERT_EQUALS(api.getMediaTimeScale(second), 22050);
			TS_ASSERT_EQUALS(api.getMediaLanguage(first), 0);
			TS_ASSERT_EQUALS(api.trackTimeToMediaTime(600, second), 22050);

			// The releases answer nothing of the size of a track and find no point in it
			QuickTime::Fixed width = 1;
			QuickTime::Fixed height = 1;
			api.getTrackDimensions(first, &width, &height);
			TS_ASSERT_EQUALS(width, 0);
			TS_ASSERT_EQUALS(height, 0);
			TS_ASSERT(!api.ptInTrack(first, Common::Point(10, 10)));

			QuickTime::Matrix matrix;
			api.getTrackMatrix(first, &matrix);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x10000);

			Common::Array<byte> data;
			int32 size = -1;
			int32 count = -1;
			TS_ASSERT_EQUALS(api.getMediaSample(first, &data, 0, &size, 55, nullptr, nullptr, nullptr, nullptr, 1, &count, nullptr), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(size, 101);
			TS_ASSERT_EQUALS(data.size(), 101u);
			TS_ASSERT_EQUALS(count, 1);

			const QuickTime::SampleDescription *description = nullptr;
			api.getMediaSampleDescription(first, 1, &description);
			TS_ASSERT(description != nullptr);
			TS_ASSERT_EQUALS(api.getMediaSample(first, nullptr, 0, &size, 1200, nullptr, nullptr, nullptr, nullptr, 1, &count, nullptr), QuickTimeLegacy::kInvalidTime);

			// The picture of a track is made for video and is an error for the others
			TS_ASSERT(api.getTrackPict(second, 0) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeLegacy::kInvalidTrack);
		}
	}
};

#endif
