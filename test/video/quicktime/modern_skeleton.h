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

#include "common/endian.h"
#include "common/memstream.h"

#include "test/system/null_osystem.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/modern/capabilities.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/video.h"
#include "video/quicktime/runtime.h"

class QuickTimeModernSkeletonTestSuite : public CxxTest::TestSuite {
	class ManualClock : public QuickTime::Clock {
	public:
		ManualClock() : _now(0) {}
		uint32 millis() override { return _now; }
		void advance(uint32 ms) { _now += ms; }
		uint32 _now;
	};

	class RecordingDecoder : public QuickTimeModern::FrameDecoder {
	public:
		RecordingDecoder() : _frames(0), _resets(0) {}
		QuickTime::ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, uint32 flags,
				QuickTimeModern::Layer *target, QuickTimeModern::DecodedFrame &frame) override {
			_frames++;
			frame = QuickTimeModern::DecodedFrame();
			return QuickTime::kNoErr;
		}
		void reset() override { _resets++; }
		uint _frames;
		uint _resets;
	};

	static const QuickTime::Version kModernVersions[3];

	static QuickTimeModern::ModernRuntime *create(QuickTime::Version version, const QuickTime::Options &options = QuickTime::Options()) {
		return static_cast<QuickTimeModern::ModernRuntime *>(QuickTimeModern::createRuntime(version, options));
	}

	static uint count(QuickTime::Runtime *runtime, QuickTime::OSType type, QuickTime::OSType subType) {
		return runtime->components().count(QuickTime::ComponentDescription(type, subType, 0));
	}

public:
	void setUp() {
		// the system clock of a runtime reads the system of the host when the options give no clock
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_three_modern_releases_create_a_runtime() {
		for (uint i = 0; i < 3; i++) {
			QuickTime::Runtime *runtime = QuickTimeModern::createRuntime(kModernVersions[i], QuickTime::Options());
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;
			TS_ASSERT_EQUALS(runtime->version(), kModernVersions[i]);
			delete runtime;
		}
	}

	void test_a_legacy_version_has_no_modern_runtime() {
		TS_ASSERT(QuickTimeModern::createRuntime(QuickTime::kVersion2_12, QuickTime::Options()) == nullptr);
	}

	void test_the_capabilities_are_overlays() {
		using namespace QuickTimeModern;
		ModernCapabilities old = ModernCapabilities::forVersion(QuickTime::kVersion3_0);
		ModernCapabilities middle = ModernCapabilities::forVersion(QuickTime::kVersion4_12);
		ModernCapabilities last = ModernCapabilities::forVersion(QuickTime::kVersion5_02);
		TS_ASSERT_EQUALS(old.bits(), 0u);
		TS_ASSERT(middle.has(kCapAsyncVideoQueue));
		TS_ASSERT(middle.has(kCapSoundQueueV4));
		TS_ASSERT(!middle.has(kCapOffsetTimeBases));
		TS_ASSERT(!middle.has(kCapMpegMedia));
		TS_ASSERT_EQUALS(last.bits() & middle.bits(), middle.bits());
		TS_ASSERT(last.has(kCapOffsetTimeBases));
		TS_ASSERT(last.has(kCapSvq3Codec));
		TS_ASSERT(last.has(kCapCubicVr));
	}

	void test_the_runtime_carries_its_capabilities_and_the_budget_of_the_release() {
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion4_12);
		TS_ASSERT(runtime->capabilities().has(QuickTimeModern::kCapAsyncVideoQueue));
		TS_ASSERT_EQUALS(runtime->budgetMs(), 0u);
		delete runtime;
		QuickTime::Options options;
		options.taskBudgetMs = 20;
		runtime = create(QuickTime::kVersion3_0, options);
		TS_ASSERT_EQUALS(runtime->budgetMs(), 20u);
		delete runtime;
	}

	void test_open_movie_does_not_crash_without_a_movie() {
		ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		for (uint i = 0; i < 3; i++) {
			QuickTime::Runtime *runtime = QuickTimeModern::createRuntime(kModernVersions[i], options);
			TS_ASSERT(runtime->openMovie(nullptr, DisposeAfterUse::NO) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeModern::kInvalidMovie);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), 0);
			Common::MemoryReadStream *stream = new Common::MemoryReadStream((const byte *)"not a movie", 11);
			TS_ASSERT(runtime->openMovie(stream, DisposeAfterUse::YES) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeModern::kNoMovieFound);
			// the first error since the last clear stays the sticky one
			TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), QuickTimeModern::kInvalidMovie);
			runtime->clearMoviesStickyError();
			TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), 0);
			runtime->task();
			delete runtime;
		}
	}

	void test_the_first_error_is_kept_until_it_is_read() {
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion3_0);
		runtime->setError(QuickTimeModern::kInvalidTrack);
		runtime->setError(QuickTimeModern::kInvalidTime);
		TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeModern::kInvalidTrack);
		TS_ASSERT_EQUALS(runtime->getMoviesError(), 0);
		TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), QuickTimeModern::kInvalidTrack);
		delete runtime;
	}

	void test_the_components_of_the_release_are_registered() {
		for (uint i = 0; i < 3; i++) {
			QuickTime::Runtime *runtime = QuickTimeModern::createRuntime(kModernVersions[i], QuickTime::Options());
			TS_ASSERT_EQUALS(count(runtime, MKTAG('c', 'l', 'o', 'k'), MKTAG('m', 'i', 'c', 'r')), 1u);
			TS_ASSERT_EQUALS(count(runtime, MKTAG('c', 'l', 'o', 'k'), MKTAG('s', 'o', 'u', 'n')), 1u);
			TS_ASSERT_EQUALS(count(runtime, MKTAG('d', 'h', 'l', 'r'), 0), 4u);
			TS_ASSERT_EQUALS(count(runtime, MKTAG('m', 'h', 'l', 'r'), MKTAG('v', 'i', 'd', 'e')), 1u);
			TS_ASSERT_EQUALS(count(runtime, MKTAG('m', 'h', 'l', 'r'), MKTAG('s', 'o', 'u', 'n')), 1u);
			// only QuickTime 5 has the MPEG handler
			TS_ASSERT_EQUALS(count(runtime, MKTAG('m', 'h', 'l', 'r'), MKTAG('M', 'P', 'E', 'G')), kModernVersions[i] >= QuickTime::kVersion5_02 ? 1u : 0u);
			// Sorenson Video 3 is a codec of QuickTime 5 only
			const uint svq3 = kModernVersions[i] >= QuickTime::kVersion5_02 ? 1u : 0u;
			TS_ASSERT(count(runtime, MKTAG('i', 'm', 'd', 'c'), 0) >= 5u + svq3);
			TS_ASSERT_EQUALS(count(runtime, MKTAG('i', 'm', 'd', 'c'), MKTAG('S', 'V', 'Q', '3')), svq3);
			TS_ASSERT_EQUALS(count(runtime, MKTAG('i', 'm', 'd', 'c'), MKTAG('c', 'v', 'i', 'd')), 1u);
			// no component of the legacy decompressor type exists in the modern runtime
			TS_ASSERT_EQUALS(count(runtime, MKTAG('d', 'c', 'm', 'p'), 0), 0u);
			delete runtime;
		}
	}

	void test_a_media_handler_instance_has_its_handler() {
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion3_0);
		QuickTime::ComponentInstance *instance = runtime->components().openDefault(QuickTimeModern::kMediaHandlerComponentType, MKTAG('v', 'i', 'd', 'e'));
		TS_ASSERT(instance != nullptr);
		QuickTimeModern::MediaHandler *handler = QuickTimeModern::MediaHandlerComponent::handlerOf(instance);
		TS_ASSERT(handler != nullptr);
		if (handler) {
			TS_ASSERT_EQUALS(handler->mediaType(), MKTAG('v', 'i', 'd', 'e'));
			TS_ASSERT(handler->hasCharacteristic(QuickTimeModern::kVisualCharacteristic));
		}
		runtime->components().close(instance);
		delete runtime;
	}

	void test_a_codec_answers_through_the_modern_protocol() {
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion3_0);
		QuickTime::ComponentInstance *instance = runtime->components().openDefault(QuickTimeModern::kImageCodecComponentType, MKTAG('c', 'v', 'i', 'd'));
		TS_ASSERT(instance != nullptr);
		QuickTime::CodecInfo info;
		TS_ASSERT_EQUALS(runtime->components().call(instance, QuickTimeModern::kImageCodecGetCodecInfo, &info), QuickTime::kNoErr);
		TS_ASSERT_EQUALS((uint)info.decompressionSpeed, 186u);
		TS_ASSERT_EQUALS(runtime->components().call(instance, 0x7000, nullptr), QuickTime::kBadComponentSelector);
		runtime->components().close(instance);
		delete runtime;
	}

	void test_the_system_clock_follows_the_host_clock_and_can_be_held() {
		ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion3_0, options);
		clock.advance(40);
		TS_ASSERT_EQUALS(runtime->systemClock().microseconds(), 0);
		clock.advance(25);
		TS_ASSERT_EQUALS(runtime->systemClock().microseconds(), 25000);
		runtime->systemClock().hold(clock.millis());
		clock.advance(1000);
		TS_ASSERT_EQUALS(runtime->systemClock().microseconds(), 25000);
		runtime->systemClock().release();
		TS_ASSERT_EQUALS(runtime->systemClock().microseconds(), 1025000);
		delete runtime;
	}

	void test_the_time_scale_conversion_rounds_like_the_original() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(convertTimeScale(100, 30, 600), 2000);
		// the product is cut and then raised by one when the scale grows and the division was not
		// exact
		TS_ASSERT_EQUALS(convertTimeScale(1, 3, 10), 4);
		TS_ASSERT_EQUALS(convertTimeScale(7, 10, 3), 2);
		TS_ASSERT_EQUALS(convertTimeScale(-1, 3, 10), -2);
		TS_ASSERT_EQUALS(convertTimeScale(5, 0, 10), 0);
		TS_ASSERT_EQUALS(clampTime((int64)1 << 40), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(clampTime(-((int64)1 << 40)), (QuickTime::TimeValue)0x80000000u);
		TS_ASSERT_EQUALS(scaleByRate(100, 0x20000), 200);
		TS_ASSERT_EQUALS(scaleByRate(100, -0x10000), -100);
	}

	void test_a_time_base_without_a_driver_keeps_the_time_it_was_given() {
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion3_0);
		QuickTimeModern::TimeBase *timeBase = runtime->timeBases().create();
		TS_ASSERT(timeBase != nullptr);
		TS_ASSERT_EQUALS(timeBase->timeScale(), QuickTimeModern::kClockTimeScale);
		timeBase->setValue(600, 600);
		TS_ASSERT_EQUALS(timeBase->getTime(600), 600);
		runtime->timeBases().dispose(timeBase);
		delete runtime;
	}

	void test_the_edit_map_of_a_track_without_an_edit_list() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> none;
		// a media of 3000 ticks at 1000 a second (1800 in a movie of 600 a second) and a header
		// that says 1500: the one edit plays all the media in the time of the track, so a bit
		// faster than normal (3000 ticks in the 2500 that the track covers is 1.2, 78643 in 16.16)
		edits.build(none, false, 1500, 600, 1000, 3000);
		TS_ASSERT_EQUALS(edits.count(), 1u);
		TS_ASSERT_EQUALS(edits.duration(), 1500);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(0), 0);
		TS_ASSERT_EQUALS(edits.rateAt(0), 78643);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(600), 1199);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(1500), -1);

		// a media that is shorter than the header plays at the normal rate and the track ends with
		// it
		QuickTimeModern::EditMap shorter;
		shorter.build(none, false, 1500, 600, 1000, 1000);
		TS_ASSERT_EQUALS(shorter.count(), 1u);
		TS_ASSERT_EQUALS(shorter.duration(), 600);
		TS_ASSERT_EQUALS(shorter.rateAt(0), 0x10000);
		TS_ASSERT_EQUALS(shorter.mediaTimeAt(300), 500);
		TS_ASSERT_EQUALS(shorter.mediaTimeAt(600), -1);
	}

	void test_the_edit_map_maps_through_empty_edits_and_rates() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		QuickTime::EditEntry empty;
		empty.duration = 100;
		empty.mediaTime = -1;
		QuickTime::EditEntry fast;
		fast.duration = 200;
		fast.mediaTime = 50;
		fast.rate = 0x20000;
		list.push_back(empty);
		list.push_back(fast);
		edits.build(list, true, 300, 600, 600, 10000);
		TS_ASSERT_EQUALS(edits.duration(), 300);
		TS_ASSERT_EQUALS(edits.editIndexAt(99), 0);
		TS_ASSERT_EQUALS(edits.editIndexAt(100), 1);
		TS_ASSERT_EQUALS(edits.editIndexAt(300), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(50), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(100), 50);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(150), 150);
		TS_ASSERT_EQUALS(edits.rateAt(150), 0x20000);
		TS_ASSERT_EQUALS(edits.rateAt(10), 0x10000);
	}

	void test_start_makes_the_movie_active_and_stop_only_stops_the_rate() {
		QuickTimeModern::ModernRuntime *runtime = create(QuickTime::kVersion3_0);
		Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
		info->timeScale = 600;
		info->duration = 1200;
		info->preferredRate = 0x10000;
		const uint32 id = runtime->streams().add(new Common::MemoryReadStream((const byte *)"x", 1), DisposeAfterUse::YES);
		{
			QuickTimeModern::ModernMovie movie(*runtime, info, QuickTimeModern::StreamTable::referenceTo(id), id);
			TS_ASSERT_EQUALS(movie.timeScale(), 600);
			TS_ASSERT_EQUALS(movie.duration(), 1200);
			TS_ASSERT_EQUALS(movie.trackCount(), 0u);
			TS_ASSERT(movie.audioStream() == nullptr);
			TS_ASSERT(!movie.isActive());
			movie.start();
			TS_ASSERT(movie.isActive());
			TS_ASSERT_EQUALS(movie.rate(), 0x10000);
			movie.stop();
			TS_ASSERT(movie.isActive());
			TS_ASSERT_EQUALS(movie.rate(), 0);
			// the movie of the toolbox has the selection of its header
			QuickTime::TimeValue start = -1, length = -1;
			TS_ASSERT_EQUALS(movie.getSelection(start, length), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(start, 0);
			TS_ASSERT_EQUALS(length, 0);
		}
		delete runtime;
	}

	void test_a_video_handler_takes_a_test_decoder_and_knows_its_release() {
		QuickTimeModern::VideoMediaHandler handler(QuickTime::kVersion4_12);
		handler.setFrameDecoder(new RecordingDecoder());
		TS_ASSERT_EQUALS(handler.mediaType(), MKTAG('v', 'i', 'd', 'e'));
		TS_ASSERT_EQUALS(handler.shownSample(), -1);
		handler.timeJumped();
		TS_ASSERT_EQUALS(handler.shownSample(), -1);
	}

	void test_the_table_of_the_media_handlers_has_slots_for_the_media_types_without_a_handler_yet() {
		uint count = 0;
		const QuickTimeModern::MediaHandlerRegistration *rows = QuickTimeModern::builtinMediaHandlers(count);
		uint built = 0, slots = 0;
		for (uint i = 0; i < count; i++) {
			if (rows[i].create)
				built++;
			else
				slots++;
		}
		TS_ASSERT(built >= 2u);
		TS_ASSERT_EQUALS(built + slots, count);
	}

	void test_the_stream_table_hands_out_references() {
		QuickTimeModern::StreamTable streams;
		Common::MemoryReadStream *first = new Common::MemoryReadStream((const byte *)"ab", 2);
		uint32 id = streams.add(first, DisposeAfterUse::YES);
		TS_ASSERT(streams.get(id) == first);
		QuickTime::DataRef reference = QuickTimeModern::StreamTable::referenceTo(id);
		TS_ASSERT_EQUALS(reference.type, QuickTimeModern::kStreamDataRefType);
		TS_ASSERT_EQUALS(QuickTimeModern::StreamTable::idOf(reference), id);
		reference.type = MKTAG('a', 'l', 'i', 's');
		TS_ASSERT_EQUALS(QuickTimeModern::StreamTable::idOf(reference), 0u);
		streams.remove(id);
		TS_ASSERT(streams.get(id) == nullptr);
	}
};

const QuickTime::Version QuickTimeModernSkeletonTestSuite::kModernVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
