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

// The video handler over the ICM: the sequences that it begins for the sample descriptions, what
// they are told of the destination, the matrix, the clip and the mode, and the pictures that come
// out, with a codec whose picture is the sum of the frames decoded in order, so that a frame in the
// wrong place changes the level of every pixel. Then a whole movie of the same samples through the
// runtime.

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/modern_video_support.h"
#include "video/quicktime/modern/movie.h"

namespace QuickTimeModernVideoIcmTest {

/**
 * The grey level of a pixel of a surface of the display, -1 for a pixel that is
 * not grey.
 */
inline int levelOf(const Graphics::Surface &surface, int x, int y) {
	byte red, green, blue;
	surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
	return red == green && green == blue ? (int)red : -1;
}

class BufferedVideoHandler : public QuickTimeModern::VideoMediaHandler {
public:
	BufferedVideoHandler() : QuickTimeModern::VideoMediaHandler(QuickTime::kVersion3_0) {}

	QuickTime::ComponentResult initialize(QuickTimeModern::MediaHost &host, const QuickTimeModern::MediaInit &init) override {
		const QuickTime::ComponentResult result = QuickTimeModern::VideoMediaHandler::initialize(host, init);
		setCapabilities(QuickTimeModern::kHandlerNeedsBuffer, QuickTimeModern::kHandlerNeedsBuffer);
		return result;
	}
};

struct IcmRig {
	QuickTimeModernVideoTest::VideoHost host;
	QuickTimeModernVideoTest::SumCodec *codec;
	QuickTimeModern::VideoMediaHandler *handler;
	uint32 _result;

	/**
	 * @param codecFormat  The format that the codec decodes; 0 for the one of the samples.
	 * @param buffered     Whether the handler wants a layer of its own to draw into.
	 */
	IcmRig(QuickTime::Version version, const QuickTimeModernVideoTest::MediaSpec &spec, uint depth = 32, QuickTime::OSType codecFormat = 0,
			bool buffered = false)
		: host(version, depth), codec(new QuickTimeModernVideoTest::SumCodec()), handler(nullptr), _result(0) {
		host.build(spec);

		QuickTime::ComponentInfo info;
		info.name = "Sum";
		host._manager.registerComponent(QuickTime::ComponentDescription(QuickTimeModern::kImageCodecComponentType, codecFormat ? codecFormat : spec.format,
			MKTAG('s', 'u', 'm', '!')), info, codec, QuickTime::kRegisterOwned);

		if (buffered) {
			handler = new BufferedVideoHandler();
		} else {
			QuickTimeModern::MediaServices services;
			services.version = host._version;
			services.capabilities = &host._capabilities;
			services.version = version;
			Common::ScopedPtr<QuickTimeModern::MediaHandlerComponent> component(QuickTimeModern::createVideoHandlerComponent(services));
			handler = static_cast<QuickTimeModern::VideoMediaHandler *>(component->createHandler());
		}

		handler->initialize(host, host.makeInit());
		handler->setActive(true);
	}

	~IcmRig() { delete handler; }

	QuickTime::ComponentResult task(QuickTime::TimeValue movieTime, uint32 flags = 0) {
		_result = 0;
		return handler->task(flags, movieTime, _result);
	}

	QuickTime::ComponentResult seekTo(QuickTime::TimeValue movieTime) {
		handler->timeJumped();
		handler->preroll(movieTime, 0x10000);
		return task(movieTime);
	}

	int level(int x, int y) { return levelOf(host._compositor.surface(), x, y); }
};

class MovieRig {
public:
	MovieRig(QuickTime::Version version, const QuickTimeModernVideoTest::MediaSpec &spec, uint depth = 32) : _runtime(nullptr), _movie(nullptr),
			_codec(new QuickTimeModernVideoTest::SumCodec()) {
		_options.timeSource = &clock;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, _options));

		QuickTime::ComponentInfo info;
		info.name = "Sum";
		_runtime->components().registerComponent(QuickTime::ComponentDescription(QuickTimeModern::kImageCodecComponentType, spec.format,
			MKTAG('s', 'u', 'm', '!')), info, _codec, QuickTime::kRegisterOwned);

		_file = file(spec);
		_movie = _runtime->openMovie(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::YES);
	}

	~MovieRig() { delete _runtime; }

	const Graphics::Surface *show(QuickTime::TimeValue time) {
		_movie->setCurrentTime(time);
		return _movie->render();
	}

	QuickTimeModern::ModernRuntime &runtime() { return *_runtime; }
	QuickTime::Movie *movie() { return _movie; }
	QuickTimeModernVideoTest::SumCodec &codec() { return *_codec; }

	QuickTimeModernVideoTest::ManualClock clock;

	/**
	 * The file of a movie of the samples: the data of the samples, then the
	 * movie atom.
	 */
	static QuickTimeTestAtoms::Bytes file(const QuickTimeModernVideoTest::MediaSpec &spec) {
		QuickTimeTestAtoms::Writer data;
		for (uint32 i = 0; i < spec.count; i++) {
			byte bytes[4];
			QuickTimeModernVideoTest::sampleBytes(i, spec.isKey(i), spec.valueOf(i), bytes);
			data.u8(bytes[0]).u8(bytes[1]).u8(bytes[2]).u8(bytes[3]);
		}

		char format[5];
		for (int i = 0; i < 4; i++)
			format[i] = (char)(spec.format >> (24 - 8 * i));

		format[4] = 0;

		QuickTimeTestAtoms::TrackSpec track;
		track.id = 1;
		track.duration = spec.count * spec.duration;
		track.width = spec.width;
		track.height = spec.height;
		track.mediaTimeScale = 600;
		track.mediaDuration = track.duration;
		for (uint i = 0; i <= spec.descriptionAt.size(); i++) {
			const uint32 width = i && spec.laterWidth ? spec.laterWidth : spec.width;
			const uint32 height = i && spec.laterHeight ? spec.laterHeight : spec.height;
			track.descriptions.push_back(QuickTimeTestAtoms::videoDescription(format, width, height, 32));
			track.chunks.push_back(QuickTimeTestAtoms::ChunkSpec(i ? spec.descriptionAt[i - 1] + 1 : 1, 1, i + 1));
		}

		track.times.push_back(QuickTimeTestAtoms::RunSpec(spec.count, spec.duration));
		for (uint32 i = 0; i < spec.count; i++) {
			track.sizes.push_back(QuickTimeModernVideoTest::kSampleSize);
			track.offsets.push_back(8 + i * QuickTimeModernVideoTest::kSampleSize);
		}

		if (!spec.keys.empty()) {
			track.hasSync = true;
			for (uint i = 0; i < spec.keys.size(); i++)
				track.sync.push_back(spec.keys[i] + 1);
		}

		// The header names no preview, poster, selection or current time
		QuickTimeTestAtoms::Writer header;
		header.u32(0).u32(0xD0000000).u32(0xD0000001).u32(600).u32(track.duration).u32(0x10000).u16(0x100).zeros(10);
		const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
		for (int i = 0; i < 9; i++)
			header.u32(matrix[i]);

		header.u32(0).u32(0).u32(0).u32(0).u32(0).u32(0).u32(100);

		QuickTimeTestAtoms::Bytes body = QuickTimeTestAtoms::join(QuickTimeTestAtoms::atom("mvhd", header.data()), QuickTimeTestAtoms::trak(track));
		return QuickTimeTestAtoms::join(QuickTimeTestAtoms::atom("mdat", data.data()), QuickTimeTestAtoms::atom("moov", body));
	}

private:
	QuickTime::Options _options;
	QuickTimeModern::ModernRuntime *_runtime;
	QuickTime::Movie *_movie;
	QuickTimeModernVideoTest::SumCodec *_codec;   // Owned by the component manager of the runtime.
	QuickTimeTestAtoms::Bytes _file;
};

} // End of namespace QuickTimeModernVideoIcmTest

class QuickTimeModernVideoIcmTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernVideoIcmTest::IcmRig Rig;
	typedef QuickTimeModernVideoTest::MediaSpec Spec;

	QuickTimeModernVideoTest::VideoWorld *_world;

	static Spec standard() {
		Spec spec;
		spec.count = 20;
		spec.duration = 10;
		spec.keys.push_back(0);
		spec.keys.push_back(5);
		spec.keys.push_back(10);
		spec.keys.push_back(15);
		return spec;
	}

	static QuickTime::Matrix translation(int h, int v) {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		QuickTime::matrixTranslate(matrix, h << 16, v << 16);
		return matrix;
	}

public:
	QuickTimeModernVideoIcmTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_a_frame_is_the_sum_of_the_frames_from_its_key_frame() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(63, 47), (int)spec.pictureAt(7));
	}

	void test_a_forward_seek_inside_the_key_interval_goes_on_from_the_codec() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		rig.seekTo(60);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(6));

		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "7 8 9");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(9));
	}

	void test_a_backward_seek_and_a_seek_past_a_key_frame_start_at_a_key_frame() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		rig.seekTo(90);
		rig.codec->takeLog();

		rig.seekTo(60);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(6));

		rig.seekTo(120);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "10 11 12");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(12));
	}

	void test_a_picture_drawn_into_the_movie_damages_it() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.host._compositor.clearDamage();
		TS_ASSERT(!rig.host._compositor.needsRender());

		rig.seekTo(150);
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.valueOf(15));
		TS_ASSERT(rig.host._compositor.needsRender());
		TS_ASSERT_EQUALS(rig.host._compositor.damagedArea(), Common::Rect(0, 0, 64, 48));
	}

	void test_the_same_sequence_serves_descriptions_that_are_equivalent() {
		Spec spec = standard();
		spec.descriptionAt.push_back(10);

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(120);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "10 11 12");
		TS_ASSERT_EQUALS(rig.codec->openInstances(), 1);

		// The first description is the same picture of the same size: its samples go through the
		// open sequence
		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "0 1 2 3");
		TS_ASSERT_EQUALS(rig.codec->openInstances(), 1);
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(3));
	}

	void test_a_description_of_another_size_opens_a_sequence_of_its_own() {
		Spec spec = standard();
		spec.descriptionAt.push_back(10);
		spec.laterWidth = 32;
		spec.laterHeight = 24;

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(120);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "10 11 12");
		TS_ASSERT_EQUALS(rig.codec->openInstances(), 1);

		// The picture of the second description is the size of the track: scaled up to it
		TS_ASSERT_EQUALS(rig.level(60, 45), (int)spec.pictureAt(12));

		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "0 1 2 3");
		TS_ASSERT_EQUALS(rig.codec->openInstances(), 2);
		TS_ASSERT_EQUALS(rig.level(60, 45), (int)spec.pictureAt(3));

		// Back to the second one: its sequence is open already
		rig.seekTo(160);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "15 16");
		TS_ASSERT_EQUALS(rig.codec->openInstances(), 2);
	}

	void test_the_matrix_of_the_track_places_the_picture() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.host.setMatrix(translation(20, 10));
		rig.handler->displayStateChanged(true, false);

		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(25, 15), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(5, 5), 0);
		TS_ASSERT_EQUALS(rig.level(20 + 63, 10 + 47), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(20 + 64, 10 + 47), 0);

		// The track moves: what was drawn is not valid any more and the next frame is drawn where
		// the track is now, from its key frame
		rig.host.setMatrix(translation(40, 30));
		rig.handler->displayStateChanged(true, false);
		rig.task(80);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7 8");
		TS_ASSERT_EQUALS(rig.level(45, 35), (int)spec.pictureAt(8));
	}

	void test_the_track_is_drawn_at_its_own_size() {
		Spec spec = standard();
		spec.width = 32;
		spec.height = 24;

		Rig rig(QuickTime::kVersion3_0, spec);

		// The picture of the samples is 32 by 24 and the track 64 by 48: it fills the track
		rig.host._track.width = 64 << 16;
		rig.host._track.height = 48 << 16;
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(63, 47), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(64, 47), 0);
	}

	void test_the_clip_of_the_track_limits_what_is_drawn() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.host._clip.reset(new QuickTime::Region(Common::Rect(0, 0, 16, 16)));
		rig.handler->displayStateChanged(false, true);

		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(15, 15), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(30, 30), 0);
	}

	void test_a_clip_that_the_track_has_now_is_not_used_before_the_handler_is_given_it() {
		for (int release = 0; release < 3; release++) {
			const QuickTime::Version version = release == 0 ? QuickTime::kVersion3_0 : (release == 1 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02);
			const Spec spec = standard();
			Rig rig(version, spec);
			rig.host._clip.reset(new QuickTime::Region(Common::Rect(0, 0, 16, 16)));

			// the track has a clip, the handler has not been given it: the picture is not limited
			rig.seekTo(73);
			TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
			TS_ASSERT_EQUALS(rig.level(30, 30), (int)spec.pictureAt(7));
		}
	}

	void test_the_picture_goes_into_the_layer_that_the_tracks_share() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.host._compositor.setCompositeNeeded(true);
		TS_ASSERT(rig.host._compositor.composite() != nullptr);

		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(QuickTimeModernVideoIcmTest::levelOf(rig.host._compositor.composite()->surface(), 5, 5), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(5, 5), 0);
	}

	void test_a_track_that_hides_nothing_is_drawn_with_its_mode_by_the_sequence() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.host._mode.mode = QuickTimeModern::kModeBlend;
		rig.host._mode.opColor[0] = rig.host._mode.opColor[1] = rig.host._mode.opColor[2] = 0x8000;
		rig.handler->graphicsModeChanged();

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");

		// The opcolor is the weight of the picture: half of the level over the black behind it
		const int level = rig.level(5, 5);
		TS_ASSERT(level > 0 && level < (int)spec.pictureAt(7));
	}

	void test_a_handler_that_wants_a_layer_draws_into_it_and_the_movie_puts_it_in_place() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec, 32, 0, true);
		rig.host.setMatrix(translation(20, 10));
		rig.handler->displayStateChanged(true, false);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(25, 15), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(5, 5), 0);

		// The next frame goes on from the one in the layer
		rig.task(80);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "8");
		TS_ASSERT_EQUALS(rig.level(25, 15), (int)spec.pictureAt(8));
	}

	void test_a_layer_is_drawn_again_by_a_task_that_forces_it() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec, 32, 0, true);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");

		rig.task(73, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
	}

	void test_a_frame_shown_again_is_drawn_from_the_picture_of_the_sequence() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.codec->_intermediateOnly = true;

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");

		// The movie moved: the same frame is drawn at its new place and nothing is decoded
		rig.host.setMatrix(translation(20, 10));
		rig.handler->displayStateChanged(true, false);
		rig.task(73, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.level(25, 15), (int)spec.pictureAt(7));

		// The next frame goes on from the same picture
		rig.task(80);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "8");
		TS_ASSERT_EQUALS(rig.level(25, 15), (int)spec.pictureAt(8));
	}

	void test_a_frame_that_is_not_a_key_frame_cannot_make_the_picture_of_a_sequence_again_in_4_1_2() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion4_12, spec);
		rig.codec->_intermediateOnly = true;
		rig.codec->_keyFrameToRebuild = true;

		// A preroll makes the picture without drawing it, and the first task draws it
		rig.handler->timeJumped();
		rig.handler->preroll(73, 0x10000);
		rig.handler->prerollDone();
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		rig.handler->setRate(0x10000);
		rig.task(73);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));

		// The next frame depends on a picture that the sequence does not have any more: the chain
		// is decoded again from its key frame
		rig.task(80);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7 8");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(8));

		// And the ones after it go on
		rig.task(90);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "9");
	}

	void test_the_frame_that_makes_the_picture_again_goes_on_in_3_0_and_for_a_codec_that_takes_it() {
		const Spec spec = standard();

		Rig old(QuickTime::kVersion3_0, spec);
		old.codec->_intermediateOnly = true;
		old.codec->_keyFrameToRebuild = true;
		old.handler->timeJumped();
		old.handler->preroll(73, 0x10000);
		old.handler->prerollDone();
		old.handler->setRate(0x10000);
		old.codec->takeLog();
		old.task(73);
		old.task(80);
		TS_ASSERT_EQUALS(old.codec->takeLog(), "8");

		Rig other(QuickTime::kVersion4_12, spec);
		other.codec->_intermediateOnly = true;
		other.handler->timeJumped();
		other.handler->preroll(73, 0x10000);
		other.handler->prerollDone();
		other.handler->setRate(0x10000);
		other.codec->takeLog();
		other.task(73);
		other.task(80);
		TS_ASSERT_EQUALS(other.codec->takeLog(), "8");
		TS_ASSERT_EQUALS(other.level(5, 5), (int)spec.pictureAt(8));
	}

	void test_a_movie_that_stands_draws_its_picture_again_when_the_movie_asks_for_it() {
		const Spec spec = standard();

		// The picture is in the image buffer of the sequence: it is drawn from there
		Rig buffered(QuickTime::kVersion3_0, spec);
		buffered.codec->_intermediateOnly = true;
		buffered.seekTo(73);
		buffered.codec->takeLog();
		buffered.handler->displayStateChanged(false, true);
		buffered.task(73);
		TS_ASSERT(buffered._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(buffered.codec->takeLog(), "");

		// A picture that was decoded into the movie is made again from its key frame
		Rig direct(QuickTime::kVersion3_0, spec);
		direct.seekTo(73);
		direct.codec->takeLog();
		direct.handler->displayStateChanged(false, true);
		direct.task(73);
		TS_ASSERT(direct._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(direct.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(direct.level(5, 5), (int)spec.pictureAt(7));
	}

	void test_a_movie_that_plays_does_not_draw_its_picture_again_for_the_movie() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(73);
		rig.handler->setRate(0x10000);
		rig.task(73);
		rig.codec->takeLog();

		rig.handler->displayStateChanged(false, true);
		rig.task(73);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "");
	}

	void test_a_frame_that_the_sequence_drew_directly_is_decoded_again_to_draw_it_again() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");

		rig.task(73, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
	}

	void test_a_track_with_a_matte_is_drawn_through_it() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		// A matte that shows the left half of the track
		QuickTimeModern::Matte *matte = new QuickTimeModern::Matte();
		matte->bounds = Common::Rect(0, 0, 64, 48);
		matte->alpha.resize(64 * 48);
		for (int y = 0; y < 48; y++) {
			for (int x = 0; x < 64; x++)
				matte->alpha[y * 64 + x] = x < 32 ? 255 : 0;
		}

		rig.host._matte.reset(matte);
		rig.handler->graphicsModeChanged();

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(50, 5), 0);
	}

	void test_a_track_that_a_matrix_flips_is_drawn_through_the_matrix() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = -0x10000;
		matrix.m[2][0] = 64 << 16;
		rig.host.setMatrix(matrix);
		rig.handler->displayStateChanged(true, false);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(60, 40), (int)spec.pictureAt(7));
		TS_ASSERT_EQUALS(rig.level(70, 40), 0);
	}

	void test_a_codec_that_writes_the_picture_of_its_own_gives_the_same_pixels() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.codec->_intermediateOnly = true;

		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "5 6 7");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(7));

		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "8 9");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(9));
	}

	void test_a_picture_with_nothing_to_draw_is_not_an_error() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);

		// A track scaled down to nothing
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0;
		rig.host.setMatrix(matrix);
		rig.handler->displayStateChanged(true, false);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "");
	}

	void test_a_description_that_no_codec_decodes_leaves_the_picture() {
		// The samples are of a format that the codec of the test does not decode
		Rig rig(QuickTime::kVersion3_0, standard(), 32, MKTAG('s', 'u', 'm', '2'));
		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTimeModern::kNoCodecErr);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.level(5, 5), 0);
	}

	void test_a_damaged_frame_leaves_the_picture_and_the_next_task_tries_again() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(60);
		rig.codec->takeLog();
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(6));

		// The codec refuses the key frame of the next interval
		rig.codec->_failAt = 10;
		TS_ASSERT_EQUALS(rig.seekTo(110), QuickTimeModern::kCodecBadDataErr);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(6));
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 6);

		rig.codec->_failAt = -1;
		rig.codec->takeLog();
		TS_ASSERT_EQUALS(rig.task(110), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.codec->takeLog(), "10 11");
		TS_ASSERT_EQUALS(rig.level(5, 5), (int)spec.pictureAt(11));
	}
};

class QuickTimeModernVideoMovieTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernVideoIcmTest::MovieRig Rig;
	typedef QuickTimeModernVideoTest::MediaSpec Spec;

	QuickTimeModernVideoTest::VideoWorld *_world;

	static Spec standard() {
		Spec spec;
		spec.count = 20;
		spec.duration = 10;
		spec.keys.push_back(0);
		spec.keys.push_back(5);
		spec.keys.push_back(10);
		spec.keys.push_back(15);
		return spec;
	}

public:
	QuickTimeModernVideoMovieTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_of_a_movie_are_the_sums_of_its_frames_in_every_release() {
		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		const Spec spec = standard();

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			Rig rig(releases[r], spec);
			TS_ASSERT(rig.movie());
			if (!rig.movie())
				continue;

			// The frames are decoded from the key frame, a seek forward in the interval goes on,
			// the others start again
			const Graphics::Surface *surface = rig.show(60);
			TS_ASSERT_EQUALS(rig.codec().takeLog(), "5 6");
			TS_ASSERT_EQUALS(QuickTimeModernVideoIcmTest::levelOf(*surface, 5, 5), (int)spec.pictureAt(6));

			surface = rig.show(90);
			TS_ASSERT_EQUALS(rig.codec().takeLog(), "7 8 9");
			TS_ASSERT_EQUALS(QuickTimeModernVideoIcmTest::levelOf(*surface, 5, 5), (int)spec.pictureAt(9));

			surface = rig.show(70);
			TS_ASSERT_EQUALS(rig.codec().takeLog(), "5 6 7");
			TS_ASSERT_EQUALS(QuickTimeModernVideoIcmTest::levelOf(*surface, 5, 5), (int)spec.pictureAt(7));

			surface = rig.show(120);
			TS_ASSERT_EQUALS(rig.codec().takeLog(), "10 11 12");
			TS_ASSERT_EQUALS(QuickTimeModernVideoIcmTest::levelOf(*surface, 5, 5), (int)spec.pictureAt(12));

			surface = rig.show(199);
			TS_ASSERT_EQUALS(rig.codec().takeLog(), "15 16 17 18 19");
			TS_ASSERT_EQUALS(QuickTimeModernVideoIcmTest::levelOf(*surface, 5, 5), (int)spec.pictureAt(19));
		}
	}

	void test_a_playing_movie_decodes_the_frames_of_each_task_in_order() {
		const Spec spec = standard();
		Rig rig(QuickTime::kVersion3_0, spec);
		TS_ASSERT(rig.movie());
		if (!rig.movie())
			return;

		QuickTimeModern::ModernMovie *movie = static_cast<QuickTimeModern::ModernMovie *>(rig.movie());
		movie->setCurrentTime(0);
		movie->start();
		rig.runtime().taskMovie(movie);
		TS_ASSERT_EQUALS(rig.codec().takeLog(), "0");

		// One frame at a time while the tasks follow the clock
		rig.clock._now += 20;
		rig.runtime().taskMovie(movie);
		TS_ASSERT_EQUALS(rig.codec().takeLog(), "1");

		// A task that comes late finds the key frame that its time is after
		rig.clock._now += 120;
		rig.runtime().taskMovie(movie);
		TS_ASSERT_EQUALS(rig.codec().takeLog(), "5 6 7 8");
	}
};
