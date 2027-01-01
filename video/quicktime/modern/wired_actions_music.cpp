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

#include "common/endian.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/music.h"
#include "video/quicktime/modern/samples.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum MusicAction {
	kActionMusicPlayNote = 5120,
	kActionMusicSetController = 5121
};

// What a track that is not a music track answers
const ComponentResult kMediaTypesDontMatch = -2018;

// The tune that an action makes is queued to play at once, for all the time it takes, and it does not wait for the
// rests in it
const uint32 kTuneStopNever = 0xFFFFFFFFu;

// The events of a tune are words of 32 bits; a tune ends with this one
const uint32 kTuneEndMarker = 0x60000000;

// The extended note: the part with the code of the event in the top four bits, and the pitch; then the
// velocity in the top ten bits (the first of them always set) and the duration
const uint32 kNotePartCode = 0xFFFF9000u;
const uint32 kNoteVelocityCode = 0xFFFFFE00u;

// The extended controller: the part with its code, and the value; then the controller number with the top bit set
const uint32 kControllerPartCode = 0xFFFFA000u;
const uint32 kControllerCode = 0x80000000u;

// The handler of the actions that play a note and set a controller on the tune player of a music track
class MusicActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		ModernTrack *track = context.resolveTrack(actions, action);
		if (!track)
			return kTrackNotInMovie;

		if (track->mediaType() != kMusicMediaType)
			return kMediaTypesDontMatch;

		switch (command) {
		case kActionMusicPlayNote:
			return playNote(context, actions, action, *track);
		case kActionMusicSetController:
			return setController(context, actions, action, *track);
		default:
			return kParamErr;
		}
	}

private:
	// The player of the sample description that the action names, 0 when there is none to use: the result
	// is then what the action answers
	ComponentResult findPlayer(ModernTrack &track, int32 sampleDescription, TunePlayer *&player) {
		player = nullptr;
		const SampleSource *samples = track.media().samples();
		if (sampleDescription < 1 || !samples || samples->table().descriptions.size() < (uint)sampleDescription)
			return kParamErr;

		MediaHandler *handler = track.handler();
		if (!handler || handler->mediaType() != kMusicMediaType)
			return kNoMediaHandler;

		return static_cast<MusicMediaHandler *>(handler)->tunePlayerFor(sampleDescription, player);
	}

	ComponentResult playNote(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		int32 sampleDescription = 0;
		int32 part = 0;
		int32 delay = 0;
		int32 pitch = 0;
		int32 velocity = 0;
		int32 duration = 0;

		WiredParameters parameters(context, actions, action);
		ComponentResult result = parameters.readLong(1, sampleDescription);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(2, part);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(3, delay);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(4, pitch);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(5, velocity);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(6, duration);
		if (result != QuickTime::kNoErr)
			return result;

		TunePlayer *player = nullptr;
		result = findPlayer(track, sampleDescription, player);
		if (result != QuickTime::kNoErr || !player)
			return result;

		// A rest for the delay, the note, a rest for its duration and the end
		byte tune[20];
		WRITE_BE_UINT32(tune, (uint32)delay);
		WRITE_BE_UINT32(tune + 4, (((uint32)part | kNotePartCode) << 16) | (uint32)pitch);
		WRITE_BE_UINT32(tune + 8, (((uint32)velocity | kNoteVelocityCode) << 22) | (uint32)duration);
		WRITE_BE_UINT32(tune + 12, (uint32)duration);
		WRITE_BE_UINT32(tune + 16, kTuneEndMarker);
		player->queue(tune, sizeof(tune), 0x10000, 0, kTuneStopNever, kTunePlayConcurrent);
		return QuickTime::kNoErr;
	}

	ComponentResult setController(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		int32 sampleDescription = 0;
		int32 part = 0;
		int32 delay = 0;
		int32 controller = 0;
		int32 value = 0;

		WiredParameters parameters(context, actions, action);
		ComponentResult result = parameters.readLong(1, sampleDescription);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(2, part);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(3, delay);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(4, controller);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readFixed88(5, value);
		if (result != QuickTime::kNoErr)
			return result;

		TunePlayer *player = nullptr;
		result = findPlayer(track, sampleDescription, player);
		if (result != QuickTime::kNoErr || !player)
			return result;

		// A rest for the delay, the controller and the end
		byte tune[16];
		WRITE_BE_UINT32(tune, (uint32)delay);
		WRITE_BE_UINT32(tune + 4, (((uint32)part | kControllerPartCode) << 16) | (uint16)value);
		WRITE_BE_UINT32(tune + 8, (uint32)controller | kControllerCode);
		WRITE_BE_UINT32(tune + 12, kTuneEndMarker);
		player->queue(tune, sizeof(tune), 0x10000, 0, kTuneStopNever, kTunePlayConcurrent);
		return QuickTime::kNoErr;
	}
};

} // End of anonymous namespace

void createWiredMusicActions(WiredEngine &engine) {
	MusicActions *actions = new MusicActions();
	engine.adoptActionHandler(actions);
	engine.registerActions(kActionMusicPlayNote, kActionMusicSetController, actions);
}

} // End of namespace QuickTimeModern
