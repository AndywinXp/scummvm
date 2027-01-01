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

#include "common/memstream.h"

#include "video/quicktime/component/typed_components.h"

#include "test/video/quicktime/component_helpers.h"


namespace QuickTimeTestComponent {

using namespace QuickTime;

// a data handler over a block of memory: the state of an instance is the reference it is bound to
class MemoryDataHandler : public DataHandlerComponent {
public:
	struct State {
		Common::String path;
		bool open;
		State() : open(false) {}
	};

	MemoryDataHandler() {
		for (int i = 0; i < 100; ++i)
			_data[i] = (byte)i;
	}

	ComponentResult open(ComponentInstance *instance) override {
		setStorage(instance, new State);
		return kNoErr;
	}

	void close(ComponentInstance *instance) override {
		delete static_cast<State *>(storage(instance));
	}

	ComponentResult setDataRef(ComponentInstance *instance, const DataRef &ref) override {
		static_cast<State *>(storage(instance))->path = ref.path;
		return kNoErr;
	}

	ComponentResult openForRead(ComponentInstance *instance) override {
		State *state = static_cast<State *>(storage(instance));
		if (state->path.empty())
			return -2013; // dataNoDataRef
		state->open = true;
		return kNoErr;
	}

	ComponentResult closeForRead(ComponentInstance *instance) override {
		static_cast<State *>(storage(instance))->open = false;
		return kNoErr;
	}

	ComponentResult getFileSize(ComponentInstance *instance, int32 &size) override {
		size = sizeof(_data);
		return kNoErr;
	}

	ComponentResult getData(ComponentInstance *instance, void *buffer, int32 offset, int32 size) override {
		if (!static_cast<State *>(storage(instance))->open)
			return -2014;
		if (offset < 0 || size < 0 || offset + size > (int32)sizeof(_data))
			return -39; // eofErr
		memcpy(buffer, _data + offset, size);
		return kNoErr;
	}

	bool canUseDataRef(const DataRef &ref) override {
		return ref.type == tag("file");
	}

private:
	byte _data[100];
};

class RecordingController : public ControllerComponent {
public:
	explicit RecordingController(uint count) : ControllerComponent(count), calls(0), lastSelector(-1) {}

	int calls;
	int16 lastSelector;

protected:
	ComponentResult controllerCall(ComponentInstance *instance, int16 selector, void *params) override {
		++calls;
		lastSelector = selector;
		return 1000 + selector;
	}
};

class ManualClock : public ClockComponent {
public:
	ManualClock() : now(0), rate(0x10000), rateChanges(0), timeChanges(0), startChanges(0), stopChanges(0), timeBase(nullptr) {}

	ComponentResult getTime(ComponentInstance *instance, ClockTime &time) override {
		time.value = now;
		time.scale = 1000;
		return kNoErr;
	}

	ComponentResult getRate(ComponentInstance *instance, Fixed &answer) override {
		answer = rate;
		return kNoErr;
	}

	ComponentResult setTimeBase(ComponentInstance *instance, void *base) override {
		timeBase = base;
		return kNoErr;
	}

	ComponentResult rateChanged(ComponentInstance *instance) override {
		++rateChanges;
		return kNoErr;
	}

	ComponentResult timeChanged(ComponentInstance *instance) override {
		++timeChanges;
		return kNoErr;
	}

	ComponentResult startStopChanged(ComponentInstance *instance, bool startChanged, bool stopChanged) override {
		startChanges += startChanged ? 1 : 0;
		stopChanges += stopChanged ? 1 : 0;
		return kNoErr;
	}

	int64 now;
	Fixed rate;
	int rateChanges;
	int timeChanges;
	int startChanges;
	int stopChanges;
	void *timeBase;
};

} // End of namespace QuickTimeTestComponent

class QuickTimeComponentTypedTestSuite : public CxxTest::TestSuite {
public:
	void test_a_data_handler_serves_a_data_reference() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			MemoryDataHandler handler;
			ComponentID id = m->registerComponent(ComponentDescription(kDataHandlerComponentType, tag("hndl"), tag("appl")), ComponentInfo(), &handler);
			ComponentInstance *instance = m->open(id);
			TS_ASSERT(instance != nullptr);

			DataRef ref;
			ref.type = tag("file");
			ref.path = "movie.mov";
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerCanUseDataRef, &ref), 1);
			ref.type = tag("url ");
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerCanUseDataRef, &ref), 0);

			// nothing to open before a reference is set
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerOpenForRead, nullptr), -2013);
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerSetDataRef, &ref), kNoErr);
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerOpenForRead, nullptr), kNoErr);

			int32 size = 0;
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerGetFileSize, &size), kNoErr);
			TS_ASSERT_EQUALS(size, 100);

			byte buffer[8];
			DataHandlerRead read;
			read.buffer = buffer;
			read.offset = 40;
			read.size = 8;
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerGetData, &read), kNoErr);
			TS_ASSERT_EQUALS(buffer[0], 40);
			TS_ASSERT_EQUALS(buffer[7], 47);

			read.offset = 96;
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerGetData, &read), -39);

			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerCloseForRead, nullptr), kNoErr);
			read.offset = 0;
			TS_ASSERT_EQUALS(m->call(instance, kDataHandlerGetData, &read), -2014);

			m->close(instance);
			delete m;
		}
	}

	void test_the_instances_of_a_data_handler_do_not_share_their_reference() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		MemoryDataHandler handler;
		ComponentID id = m->registerComponent(ComponentDescription(kDataHandlerComponentType, tag("hndl"), tag("appl")), ComponentInfo(), &handler);
		ComponentInstance *a = m->open(id);
		ComponentInstance *b = m->open(id);

		DataRef ref;
		ref.path = "a";
		m->call(a, kDataHandlerSetDataRef, &ref);
		TS_ASSERT_EQUALS(m->call(a, kDataHandlerOpenForRead, nullptr), kNoErr);
		TS_ASSERT_EQUALS(m->call(b, kDataHandlerOpenForRead, nullptr), -2013);
		m->close(a);
		m->close(b);
		delete m;
	}

	void test_a_data_handler_answers_can_do_from_what_it_decodes() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		MemoryDataHandler handler;
		ComponentID id = m->registerComponent(ComponentDescription(kDataHandlerComponentType, tag("hndl"), tag("appl")), ComponentInfo(), &handler);
		ComponentInstance *instance = m->open(id);

		TS_ASSERT_EQUALS(m->canDo(instance, kDataHandlerGetData), 1);
		TS_ASSERT_EQUALS(m->canDo(instance, kDataHandlerOpenForRead), 1);
		TS_ASSERT_EQUALS(m->canDo(instance, kDataHandlerGetFileSize), 1);
		TS_ASSERT_EQUALS(m->canDo(instance, 0x0003), 0); // PutData
		TS_ASSERT_EQUALS(m->call(instance, 0x0003, nullptr), kBadComponentSelector);
		TS_ASSERT_EQUALS(m->call(instance, 0x7000, nullptr), kBadComponentSelector);
		m->close(instance);
		delete m;
	}

	void test_the_movie_controller_answers_the_selectors_of_the_release() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// the standard controller of 1.1 has 22 selectors, those of 2.01 and 2.12 have 24
		const uint expected[3] = {22, 24, 24};
		for (uint r = 0; r < 3; ++r) {
			Version version = kTestedVersions[r];
			TS_ASSERT_EQUALS(version == kVersion1_1 ? 22 : 24, expected[r]);

			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingController controller(version == kVersion1_1 ? 22 : 24);
			ComponentID id = m->registerComponent(ComponentDescription(kControllerComponentType, tag("std "), tag("appl")), ComponentInfo(), &controller);
			ComponentInstance *instance = m->open(id);

			TS_ASSERT_EQUALS(m->call(instance, kControllerNewMovieController, nullptr), 1021);
			TS_ASSERT_EQUALS(m->call(instance, kControllerMovieChanged, nullptr), r == 0 ? kBadComponentSelector : 1022);
			TS_ASSERT_EQUALS(m->call(instance, kControllerClick, nullptr), r == 0 ? kBadComponentSelector : 1023);
			TS_ASSERT_EQUALS(m->call(instance, 24, nullptr), kBadComponentSelector);
			TS_ASSERT_EQUALS(m->call(instance, 200, nullptr), kBadComponentSelector);
			TS_ASSERT_EQUALS(controller.calls, r == 0 ? 1 : 3);

			TS_ASSERT_EQUALS(m->canDo(instance, kControllerNewMovieController), 1);
			TS_ASSERT_EQUALS(m->canDo(instance, kControllerClick), r == 0 ? 0 : 1);
			TS_ASSERT_EQUALS(m->canDo(instance, 24), 0);
			TS_ASSERT_EQUALS(m->canDo(instance, -1), 0);
			m->close(instance);
			delete m;
		}
	}

	void test_a_clock_answers_its_time_and_its_rate() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion4_12);
		ManualClock clock;
		ComponentID id = m->registerComponent(ComponentDescription(kClockComponentType, kClockMillisecond, tag("appl"), kClockRateIsLinear), ComponentInfo(), &clock);
		ComponentInstance *instance = m->open(id);

		clock.now = 123456789012LL;
		ClockTime time;
		TS_ASSERT_EQUALS(m->call(instance, kClockGetTime, &time), kNoErr);
		TS_ASSERT_EQUALS(time.value, 123456789012LL);
		TS_ASSERT_EQUALS(time.scale, 1000);

		Fixed rate = 0;
		clock.rate = 0x8000;
		TS_ASSERT_EQUALS(m->call(instance, kClockGetRate, &rate), kNoErr);
		TS_ASSERT_EQUALS(rate, 0x8000);

		int base = 0;
		TS_ASSERT_EQUALS(m->call(instance, kClockSetTimeBase, &base), kNoErr);
		TS_ASSERT(clock.timeBase == &base);
		TS_ASSERT_EQUALS(m->call(instance, kClockRateChanged, nullptr), kNoErr);
		TS_ASSERT_EQUALS(m->call(instance, kClockTimeChanged, nullptr), kNoErr);
		ClockStartStop change;
		change.startChanged = true;
		TS_ASSERT_EQUALS(m->call(instance, kClockStartStopChanged, &change), kNoErr);
		TS_ASSERT_EQUALS(clock.rateChanges, 1);
		TS_ASSERT_EQUALS(clock.timeChanges, 1);
		TS_ASSERT_EQUALS(clock.startChanges, 1);
		TS_ASSERT_EQUALS(clock.stopChanges, 0);

		// the call back selectors are not decoded
		TS_ASSERT_EQUALS(m->call(instance, 0x0002, nullptr), kBadComponentSelector);
		TS_ASSERT_EQUALS(m->canDo(instance, 0x0004), 0);
		TS_ASSERT_EQUALS(m->canDo(instance, kClockGetTime), 1);
		m->close(instance);
		delete m;
	}

	void test_the_clock_defaults_to_a_linear_rate() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		struct MinimalClock : ClockComponent {
			ComponentResult getTime(ComponentInstance *instance, ClockTime &time) override {
				time.value = 7;
				return kNoErr;
			}
		};

		ComponentManager *m = createManager(kVersion3_0);
		MinimalClock clock;
		ComponentInstance *instance = m->open(m->registerComponent(ComponentDescription(kClockComponentType, kClockSecond, tag("appl")), ComponentInfo(), &clock));
		Fixed rate = 0;
		TS_ASSERT_EQUALS(m->call(instance, kClockGetRate, &rate), kNoErr);
		TS_ASSERT_EQUALS(rate, 0x10000);
		TS_ASSERT_EQUALS(m->call(instance, kClockRateChanged, nullptr), kNoErr);
		m->close(instance);
		delete m;
	}
};
