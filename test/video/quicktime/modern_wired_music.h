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

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_music_support.h"
#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/modern/music.h"

// The actions that play a note and set a controller on the tune player of a music track. The tune that an action
// queues is a rest for the delay, the event, a rest as long as the note (for a note) and the end; the
// instrument that plays it writes down what it is asked, with the time of the player.

namespace QuickTimeModernWiredMusicTest {

/** The instrument of the tests: what the tune players ask of it goes to a recording sink. */
class RecordingDevice : public QuickTimeModern::MusicDevice {
public:
	Kind kind() const override { return kGeneralMidi; }

	uint32 openChannel(const QuickTimeModern::TuneNoteRequest &request) override { return sink.openChannel(request); }
	void closeChannel(uint32 channel) override { sink.closeChannel(channel); }
	void playNote(uint32 channel, uint32 pitch, uint32 velocity) override { sink.playNote(channel, pitch, velocity); }
	void setController(uint32 channel, int32 controller, int32 value) override { sink.setController(channel, controller, value); }
	void setInstrument(uint32 channel, uint32 instrumentNumber) override { sink.setInstrument(channel, instrumentNumber); }
	void resetChannel(uint32 channel) override { sink.resetChannel(channel); }
	void setVolume(uint32 channel, QuickTime::Fixed volume) override { sink.setVolume(channel, volume); }
	void setBalance(uint32 channel, int32 balance) override { sink.setBalance(channel, balance); }

	QuickTimeModernMusicTest::RecordingSink sink;
};

/** A music track of one sample that the movie has room for: the description holds the request for an instrument for the part 1. */
inline QuickTimeTestAtoms::TrackSpec musicTrack(uint32 id) {
	QuickTimeTestAtoms::TrackSpec track = QuickTimeTestAtoms::videoTrack(1, 1200);
	track.id = id;
	track.duration = 1200;
	track.mediaType = "musi";
	track.width = 0;
	track.height = 0;
	track.volume = 0x100;

	QuickTimeModernMusicTest::TuneBuilder header;
	header.noteRequest(1, 20).endMarker();
	QuickTimeTestAtoms::Writer entry;
	entry.u32(16 + 4 + header.bytes().size()).tag("musi").zeros(6).u16(1).u32(0).bytes(header.bytes());
	track.descriptions.clear();
	track.descriptions.push_back(entry.data());
	track.sizes.clear();
	track.sizes.push_back(4);
	track.offsets.clear();
	track.offsets.push_back(8);
	return track;
}

} // End of namespace QuickTimeModernWiredMusicTest

class QuickTimeModernWiredMusicTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredWorld::Actions Actions;
	typedef QuickTimeModernWiredWorld::Atom Atom;
	typedef QuickTimeModernWiredWorld::World World;
	typedef QuickTimeModernWiredMusicTest::RecordingDevice RecordingDevice;
	typedef QuickTimeModernMusicTest::RecordingSink RecordingSink;

	enum Result {
		kOk = 0,
		kParamErr = -50,
		kNoTrack = -2030,
		kMediaTypesDontMatch = -2018
	};

	enum {
		kPlayNote = 5120,
		kSetController = 5121
	};

	enum {
		kVersions = 3
	};

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

	// A fake track and a music track; the device that plays the music goes to the movie
	struct Rig {
		World world;
		RecordingDevice *device;
		QuickTimeModern::ModernMovie *movie;

		Rig(QuickTime::Version release, bool withDevice = true) : world(release), device(nullptr), movie(nullptr) {
			QuickTime::ComponentInfo info;
			info.name = "Music media handler of the tests";
			if (withDevice) {
				device = new RecordingDevice();
				world.runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(QuickTimeModern::kMusicMediaType), info,
					new QuickTimeModern::MusicHandlerComponent(device), QuickTime::kRegisterOwned);
			} else {
				world.runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(QuickTimeModern::kMusicMediaType), info,
					new QuickTimeModern::MusicHandlerComponent((QuickTimeModern::MusicDevice *)nullptr), QuickTime::kRegisterOwned);
			}

			QuickTimeModernMovieTest::Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernWiredMusicTest::musicTrack(2));
			movie = world.open(tracks);
		}

		QuickTimeModern::TunePlayer *player() {
			QuickTimeModern::TunePlayer *found = nullptr;
			QuickTimeModern::MediaHandler *handler = movie->trackAt(1)->handler();
			if (handler && handler->mediaType() == QuickTimeModern::kMusicMediaType)
				static_cast<QuickTimeModern::MusicMediaHandler *>(handler)->tunePlayerFor(1, found);

			return found;
		}
	};

	static QuickTime::ComponentResult run(Rig &rig, uint trackIndex, int32 code, Actions &a, Atom action) {
		return QuickTimeModernWiredWorld::run(*rig.movie, trackIndex, code, a, action);
	}

	static Atom noteAction(Actions &a, int32 sampleDescription, int32 part, int32 delay, int32 pitch, int32 velocity, int32 duration) {
		Atom action = a.action(kPlayNote);
		a.parameterLong(action, (uint32)sampleDescription);
		a.parameterLong(action, (uint32)part);
		a.parameterLong(action, (uint32)delay);
		a.parameterLong(action, (uint32)pitch);
		a.parameterLong(action, (uint32)velocity);
		a.parameterLong(action, (uint32)duration);
		return action;
	}

	static Atom controllerAction(Actions &a, int32 sampleDescription, int32 part, int32 delay, int32 controller, int32 value) {
		Atom action = a.action(kSetController);
		a.parameterLong(action, (uint32)sampleDescription);
		a.parameterLong(action, (uint32)part);
		a.parameterLong(action, (uint32)delay);
		a.parameterLong(action, (uint32)controller);
		a.parameterLong(action, (uint32)value);
		return action;
	}

	// The calls of the kind that the device got, as lines of "time channel a b"
	static Common::String calls(const RecordingSink &sink, char kind) {
		Common::String text;
		for (uint i = 0; i < sink.calls.size(); i++) {
			const RecordingSink::Call &call = sink.calls[i];
			if (call.kind == kind)
				text += Common::String::format("%d %u %d %d\n", call.time, call.channel, call.a, call.b);
		}

		return text;
	}

	static bool usable(Rig &rig) {
		if (!rig.movie) {
			TS_FAIL("the movie did not open");
			return false;
		}

		if (!QuickTimeModernWiredWorld::resolvesTracks(*rig.movie)) {
			TS_WARN("the targets of the engine are not written: the music actions are not tried");
			return false;
		}

		return true;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_music_actions_are_registered_with_the_engine() {
		Rig rig(QuickTime::kVersion4_12);
		TS_ASSERT(rig.movie != nullptr);
		QuickTimeModern::WiredActionHandler *handler = rig.movie->wired()->findActionHandler(kPlayNote);
		TS_ASSERT(handler != nullptr);
		TS_ASSERT(rig.movie->wired()->findActionHandler(kSetController) == handler);
		TS_ASSERT(rig.movie->wired()->findActionHandler(kPlayNote - 1) != handler);
		TS_ASSERT(rig.movie->wired()->findActionHandler(kSetController + 1) != handler);
	}

	// A note of pitch 60 and velocity 100 that lasts 250 ticks, after a delay of 100: the note starts when the player
	// is at 100 and the note ends at 100 + 250 = 350. The part 1 of the description plays on the first channel that
	// the player asked the device for.
	void test_a_note_plays_after_its_delay_and_ends_after_its_duration() {
		for (uint i = 0; i < kVersions; i++) {
			Rig rig(version(i));
			if (!usable(rig))
				return;

			QuickTimeModern::TunePlayer *player = rig.player();
			TS_ASSERT(player != nullptr);
			if (!player)
				return;

			rig.device->sink.setPlayer(player);
			Actions a;
			Atom action = noteAction(a, 1, 1, 100, 60, 100, 250);
			TS_ASSERT_EQUALS(run(rig, 1, kPlayNote, a, action), kOk);
			TS_ASSERT_EQUALS(player->queueCount(), 1u);
			TS_ASSERT_EQUALS(calls(rig.device->sink, 'N'), "");

			player->advance((int64)99 << 16);
			TS_ASSERT_EQUALS(calls(rig.device->sink, 'N'), "");
			player->advance((int64)400 << 16);
			TS_ASSERT_EQUALS(calls(rig.device->sink, 'N'), "100 1 60 100\n350 1 60 0\n");
		}
	}

	// A note without a delay starts at once, when it is queued, and the parameters are taken as the numbers they hold
	void test_a_note_without_a_delay_starts_when_it_is_queued() {
		Rig rig(QuickTime::kVersion5_02);
		if (!usable(rig))
			return;

		QuickTimeModern::TunePlayer *player = rig.player();
		if (!player) {
			TS_FAIL("no tune player");
			return;
		}

		rig.device->sink.setPlayer(player);
		Actions a;
		Atom action = noteAction(a, 1, 1, 0, 72, 127, 40);
		TS_ASSERT_EQUALS(run(rig, 1, kPlayNote, a, action), kOk);
		TS_ASSERT_EQUALS(calls(rig.device->sink, 'N'), "0 1 72 127\n");
		player->advance((int64)100 << 16);
		TS_ASSERT_EQUALS(calls(rig.device->sink, 'N'), "0 1 72 127\n40 1 72 0\n");
	}

	// A controller of the part 1: the controller number 7 with the value 0x1234, 50 ticks later
	void test_a_controller_is_set_after_its_delay() {
		for (uint i = 0; i < kVersions; i++) {
			Rig rig(version(i));
			if (!usable(rig))
				return;

			QuickTimeModern::TunePlayer *player = rig.player();
			if (!player) {
				TS_FAIL("no tune player");
				return;
			}

			rig.device->sink.setPlayer(player);
			Actions a;
			Atom action = controllerAction(a, 1, 1, 50, 7, 0x1234);
			TS_ASSERT_EQUALS(run(rig, 1, kSetController, a, action), kOk);
			TS_ASSERT_EQUALS(calls(rig.device->sink, 'C'), "");
			player->advance((int64)100 << 16);
			TS_ASSERT_EQUALS(calls(rig.device->sink, 'C'), "50 1 7 4660\n");
		}
	}

	// The value of a controller is the 16 bits of the 8.8 number that the parameter holds
	void test_the_value_of_a_controller_keeps_16_bits() {
		Rig rig(QuickTime::kVersion4_12);
		if (!usable(rig))
			return;

		QuickTimeModern::TunePlayer *player = rig.player();
		if (!player) {
			TS_FAIL("no tune player");
			return;
		}

		rig.device->sink.setPlayer(player);
		Actions a;
		Atom action = controllerAction(a, 1, 1, 0, 10, 0x00012345);
		TS_ASSERT_EQUALS(run(rig, 1, kSetController, a, action), kOk);
		TS_ASSERT_EQUALS(calls(rig.device->sink, 'C'), "0 1 10 9029\n");
	}

	// A track that is not a music track answers that the media do not match; a description that the track does not
	// have is a wrong parameter
	void test_the_wrong_track_and_the_wrong_description_are_refused() {
		Rig rig(QuickTime::kVersion4_12);
		if (!usable(rig))
			return;

		Actions a;
		Atom note = noteAction(a, 1, 1, 0, 60, 100, 10);
		Atom none = noteAction(a, 0, 1, 0, 60, 100, 10);
		Atom beyond = noteAction(a, 2, 1, 0, 60, 100, 10);
		Atom controller = controllerAction(a, 1, 1, 0, 7, 1);
		TS_ASSERT_EQUALS(run(rig, 0, kPlayNote, a, note), kMediaTypesDontMatch);
		TS_ASSERT_EQUALS(run(rig, 0, kSetController, a, controller), kMediaTypesDontMatch);
		TS_ASSERT_EQUALS(run(rig, 1, kPlayNote, a, none), kParamErr);
		TS_ASSERT_EQUALS(run(rig, 1, kPlayNote, a, beyond), kParamErr);
		TS_ASSERT_EQUALS(calls(rig.device->sink, 'N'), "");
	}

	// An action that lacks a parameter is a wrong parameter, whichever it is
	void test_a_missing_parameter_is_refused() {
		Rig rig(QuickTime::kVersion4_12);
		if (!usable(rig))
			return;

		Actions a;
		Atom note = a.action(kPlayNote);
		for (int i = 0; i < 5; i++)
			a.parameterLong(note, 1);

		Atom controller = a.action(kSetController);
		for (int i = 0; i < 4; i++)
			a.parameterLong(controller, 1);

		TS_ASSERT_EQUALS(run(rig, 1, kPlayNote, a, note), kParamErr);
		TS_ASSERT_EQUALS(run(rig, 1, kSetController, a, controller), kParamErr);
	}

	// A music track that has no device has no tune players: the action has nothing to do and is not an error
	void test_a_track_without_a_device_is_silent() {
		Rig rig(QuickTime::kVersion4_12, false);
		if (!usable(rig))
			return;

		Actions a;
		Atom note = noteAction(a, 1, 1, 0, 60, 100, 10);
		TS_ASSERT_EQUALS(run(rig, 1, kPlayNote, a, note), kOk);
		TS_ASSERT(rig.player() == nullptr);
	}

	// The tune player that the handler gives for a description is the same one every time, and a description that the track
	// does not have has none
	void test_the_handler_gives_the_tune_player_of_a_description() {
		Rig rig(QuickTime::kVersion5_02);
		if (!rig.movie) {
			TS_FAIL("the movie did not open");
			return;
		}

		QuickTimeModern::MediaHandler *handler = rig.movie->trackAt(1)->handler();
		TS_ASSERT(handler != nullptr);
		if (!handler)
			return;

		QuickTimeModern::MusicMediaHandler *music = static_cast<QuickTimeModern::MusicMediaHandler *>(handler);
		QuickTimeModern::TunePlayer *first = nullptr;
		QuickTimeModern::TunePlayer *second = nullptr;
		QuickTimeModern::TunePlayer *none = nullptr;
		TS_ASSERT_EQUALS(music->tunePlayerFor(1, first), kOk);
		TS_ASSERT_EQUALS(music->tunePlayerFor(1, second), kOk);
		TS_ASSERT(first != nullptr);
		TS_ASSERT(first == second);
		TS_ASSERT_EQUALS(music->tunePlayerFor(2, none), kParamErr);
		TS_ASSERT(none == nullptr);
		TS_ASSERT_EQUALS(music->tunePlayerFor(0, none), kParamErr);
	}
};
