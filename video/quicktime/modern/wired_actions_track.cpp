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

#include "common/events.h"
#include "common/memstream.h"
#include "common/system.h"
#include "graphics/maccursor.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/text.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_actions_track.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_params.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/vr/cursors.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum TrackAction {
	kActionTrackVolume = 2048,
	kActionTrackBalance = 2049,
	kActionTrackEnabled = 2050,
	kActionTrackMatrix = 2051,
	kActionTrackLayer = 2052,
	kActionTrackClip = 2053,
	kActionTrackCursor = 2054,
	kActionTrackGraphicsMode = 2055,
	kActionTrackIdleFrequency = 2056,
	kActionTrackBassTreble = 2057
};

// The delta and wrap flags that an action may take
const int32 kFlagsDeltaWrap = 6;
const int32 kFlagsToggle = 8;

// The play hint that the controller sets for a movie that is not in front
const uint32 kHintInactiveMovie = 0x0800;

// The cursors that the movie asks the controller for by number are those of the controller up to
// this number; the others are in the atoms of the media
const int32 kLastControllerCursor = 1000;

const QuickTime::OSType kTagCursor = MKTAG('c', 'r', 's', 'r');

// What a handler that has no such selector answers: the component manager's error, as the 16 bit number
// that an action gets of it
const ComponentResult kBadSelector = -32766;

// The limits of the parameters of the actions, as the 16 bit numbers of the original
const double kVolumeMinimum = 0;
const double kVolumeMaximum = 255;
const double kBalanceMinimum = -128;
const double kBalanceMaximum = 128;
const double kLayerMinimum = 0x8000;
const double kLayerMaximum = 0x7FFF;
const double kToneMinimum = -256;
const double kToneMaximum = 256;

WiredNumberRules shortRules(int32 flagsMask, double current, double minimum, double maximum) {
	WiredNumberRules rules;
	rules.flagsMask = flagsMask;
	rules.hasCurrent = true;
	rules.current = current;
	rules.hasMinimum = true;
	rules.minimum = minimum;
	rules.hasMaximum = true;
	rules.maximum = maximum;
	return rules;
}

// The cursor of the pack of resources, by the number that an action gives
Graphics::Cursor *cursorOfController(WiredContext &context, int32 cursorId) {
	const QuickTime::ResourcePack *resources = context.movie().runtime().options().resources;
	const QuickTime::Version version = wiredVersion(context);
	if (!resources || cursorId < 0 || !resources->has(version, "crsr", QuickTime::ResourcePack::kCursor, (uint16)cursorId))
		return nullptr;

	byte palette[256 * 3];
	memset(palette, 0, sizeof(palette));
	Graphics::Surface *surface = resources->loadSurface(version, "crsr", QuickTime::ResourcePack::kCursor, (uint16)cursorId, palette);
	if (!surface)
		return nullptr;

	int16 hotX = 0;
	int16 hotY = 0;
	resources->loadHotSpot(version, "crsr", (uint16)cursorId, hotX, hotY);

	Graphics::Cursor *cursor = QuickTimeVr::CursorImage::create(*surface, palette, hotX, hotY);
	surface->free();
	delete surface;
	return cursor;
}

// The cursor that the atoms of the media keep under a number: a color cursor resource
Graphics::Cursor *cursorOfMedia(ModernTrack &track, int32 cursorId) {
	const Common::Array<byte> &atoms = track.trackInfo().media.propertyAtoms;
	if (atoms.empty())
		return nullptr;

	QuickTime::AtomContainer container;
	if (!container.load(atoms.data(), atoms.size()))
		return nullptr;

	const WiredAtom atom = container.findChildById(0, kTagCursor, cursorId);
	uint32 size = 0;
	const byte *data = atom ? container.dataOf(atom, size) : nullptr;
	if (!data)
		return nullptr;

	Common::MemoryReadStream stream(data, size);
	Graphics::MacCursor *cursor = new Graphics::MacCursor();
	if (!cursor->readFromStream(stream)) {
		delete cursor;
		return nullptr;
	}

	return cursor;
}

// The handler of the track actions 2048 to 2057
class TrackActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		// Each release has the actions that it has; what it does not have is a wrong parameter
		const QuickTime::Version version = wiredVersion(context);
		if (command > (version >= QuickTime::kVersion5_02 ? kActionTrackBassTreble : version >= QuickTime::kVersion4_12 ? kActionTrackGraphicsMode : kActionTrackClip))
			return kParamErr;

		ModernTrack *track = context.resolveTrack(actions, action);
		if (!track)
			return kTrackNotInMovie;

		switch (command) {
		case kActionTrackVolume:
			return setVolume(context, actions, action, *track);
		case kActionTrackBalance:
			return setBalance(context, actions, action, *track);
		case kActionTrackEnabled:
			return setEnabled(context, actions, action, *track);
		case kActionTrackMatrix:
			return setMatrix(context, actions, action, *track);
		case kActionTrackLayer:
			return setLayer(context, actions, action, *track);
		case kActionTrackClip:
			return setClip(context, actions, action, *track);
		case kActionTrackCursor:
			return setCursor(context, actions, action, *track);
		case kActionTrackGraphicsMode:
			return setGraphicsMode(context, actions, action, *track);
		case kActionTrackIdleFrequency:
			return setIdleFrequency(context, actions, action, *track);
		case kActionTrackBassTreble:
			return setBassAndTreble(context, actions, action, *track);
		default:
			return kParamErr;
		}
	}

	WiredActionCursor &cursor() { return _cursor; }

private:
	WiredActionCursor _cursor;

	ComponentResult setVolume(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		const WiredNumberRules rules = shortRules(kFlagsDeltaWrap, (uint16)track.volume(), kVolumeMinimum, kVolumeMaximum);
		int16 value = 0;
		WiredParameters parameters(context, actions, action);
		const ComponentResult result = parameters.readShort(1, value, &rules);
		if (result != QuickTime::kNoErr)
			return result;

		track.setVolume(value);
		return result;
	}

	ComponentResult setBalance(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		const WiredNumberRules rules = shortRules(kFlagsDeltaWrap, track.balance(), kBalanceMinimum, kBalanceMaximum);
		int16 value = 0;
		WiredParameters parameters(context, actions, action);
		const ComponentResult result = parameters.readShort(1, value, &rules);
		if (result != QuickTime::kNoErr)
			return result;

		track.setBalance(value);
		return result;
	}

	ComponentResult setEnabled(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		const Common::Rect before = context.movie().box();
		WiredNumberRules rules;
		rules.flagsMask = kFlagsToggle;
		rules.hasCurrent = true;
		rules.current = track.enabled() ? 1 : 0;

		byte value = 0;
		WiredParameters parameters(context, actions, action);
		const ComponentResult result = parameters.readByte(1, value, &rules);
		if (result != QuickTime::kNoErr)
			return result;

		track.setEnabled(value != 0);
		context.boxMayHaveChanged(before);
		return result;
	}

	ComponentResult setMatrix(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		const Common::Rect before = context.movie().box();

		// Every number of the matrix may be anything that a 32 bit number can hold
		QuickTime::Matrix minimum;
		QuickTime::Matrix maximum;
		for (int row = 0; row < 3; row++) {
			for (int column = 0; column < 3; column++) {
				minimum.m[row][column] = INT32_MIN;
				maximum.m[row][column] = INT32_MAX;
			}
		}

		const QuickTime::Matrix current = track.matrix();
		WiredMatrixRules rules;
		rules.flagsMask = kFlagsDeltaWrap;
		rules.current = &current;
		rules.minimum = &minimum;
		rules.maximum = &maximum;

		QuickTime::Matrix value;
		WiredParameterReader reader(context, actions, action);
		const ComponentResult result = reader.readMatrix(1, value, &rules);
		if (result != QuickTime::kNoErr)
			return result;

		track.setMatrix(value);
		context.boxMayHaveChanged(before);
		return result;
	}

	ComponentResult setLayer(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		const WiredNumberRules rules = shortRules(kFlagsDeltaWrap, (uint16)track.layer(), kLayerMinimum, kLayerMaximum);
		int16 value = 0;
		WiredParameters parameters(context, actions, action);
		const ComponentResult result = parameters.readShort(1, value, &rules);
		if (result != QuickTime::kNoErr)
			return result;

		track.setLayer(value);
		return result;
	}

	ComponentResult setClip(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		const Common::Rect before = context.movie().box();
		QuickTime::Region region;
		WiredParameters parameters(context, actions, action);
		const ComponentResult result = parameters.readRegion(1, region);
		if (result != QuickTime::kNoErr)
			return result;

		track.setClip(&region);
		context.boxMayHaveChanged(before);
		return result;
	}

	// The cursor of the pointer while it is over the movie, by the number of a cursor of the controller or
	// of the media of the track; 0 is the arrow
	ComponentResult setCursor(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		// Only a movie that is in front sets the cursor
		if (context.movie().playHints() & kHintInactiveMovie)
			return QuickTime::kNoErr;

		// The pointer has to be over the movie
		Common::Point pointer;
		if (g_system && g_system->getEventManager())
			pointer = g_system->getEventManager()->getMousePos();

		const Common::Rect box = context.movie().box();
		if (!box.contains(pointer))
			return QuickTime::kNoErr;

		int32 cursorId = 0;
		WiredParameters parameters(context, actions, action);
		const ComponentResult result = parameters.readLong(1, cursorId);
		if (result != QuickTime::kNoErr)
			return result;

		if (!cursorId) {
			_cursor.setArrow();
			return result;
		}

		Graphics::Cursor *cursor = cursorId <= kLastControllerCursor ? cursorOfController(context, cursorId) : cursorOfMedia(track, cursorId);
		if (!cursor)
			return result;

		_cursor.show(cursor);
		_cursor.setSetByAction(true);
		_cursor.setActive(true);
		return result;
	}

	ComponentResult setGraphicsMode(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		// The three numbers of the color of the mode go from 0 to 65535, read as unsigned
		GraphicsMode minimum;
		GraphicsMode maximum;
		minimum.mode = 0;
		maximum.mode = 0;
		for (int i = 0; i < 3; i++) {
			minimum.opColor[i] = 0;
			maximum.opColor[i] = 0xFFFF;
		}

		const GraphicsMode current = track.graphicsMode();
		WiredGraphicsModeRules rules;
		rules.flagsMask = kFlagsDeltaWrap;
		rules.current = &current;
		rules.minimum = &minimum;
		rules.maximum = &maximum;
		rules.isSigned = true;

		GraphicsMode value;
		WiredParameterReader reader(context, actions, action);
		const ComponentResult result = reader.readGraphicsMode(1, value, &rules);
		if (result != QuickTime::kNoErr)
			return result;

		track.setGraphicsMode(value);
		return QuickTime::kNoErr;
	}

	// 5.02: how often the handler of the track sends its idle event. A handler that does not know the
	// information is not an error
	ComponentResult setIdleFrequency(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		if (wiredVersion(context) < QuickTime::kVersion5_02)
			return kParamErr;

		int32 frequency = 0;
		WiredParameters parameters(context, actions, action);
		ComponentResult result = parameters.readLong(1, frequency);
		if (result != QuickTime::kNoErr)
			return result;

		const uint32 now = (uint32)((uint64)context.movie().runtime().timeSource().millis() * 60 / 1000);
		result = wiredSetTrackIdleFrequency(track, frequency, now);
		return result == kBadSelector ? QuickTime::kNoErr : result;
	}

	// 5.02: the tone controls of a sound track
	ComponentResult setBassAndTreble(WiredContext &context, const WiredActionList &actions, WiredAtom action, ModernTrack &track) {
		if (wiredVersion(context) < QuickTime::kVersion5_02)
			return kParamErr;

		int16 currentBass = 0;
		int16 currentTreble = 0;
		ComponentResult result = wiredTrackBassAndTreble(track, currentBass, currentTreble);
		if (result != QuickTime::kNoErr)
			return result;

		int16 bass = 0;
		int16 treble = 0;
		WiredNumberRules bassRules = shortRules(kFlagsDeltaWrap, (uint16)currentBass, kToneMinimum, kToneMaximum);
		WiredNumberRules trebleRules = shortRules(kFlagsDeltaWrap, (uint16)currentTreble, kToneMinimum, kToneMaximum);
		WiredParameters parameters(context, actions, action);
		result = parameters.readShort(1, bass, &bassRules);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readShort(2, treble, &trebleRules);
		if (result != QuickTime::kNoErr)
			return result;

		return wiredSetTrackBassAndTreble(track, (uint16)bass, (uint16)treble);
	}
};

} // End of anonymous namespace

WiredActionCursor::WiredActionCursor() : _target(nullptr), _active(false), _setByAction(false) {
}

void WiredActionCursor::show(Graphics::Cursor *cursor) {
	// The host keeps a pointer to the cursor that it shows, so the old one goes after the new one is in
	if (_target)
		_target->show(cursor);
	else
		_host.show(cursor);

	_cursor.reset(cursor);
}

void WiredActionCursor::setArrow() {
	if (_target)
		_target->restore();
	else
		_host.restore();

	_cursor.reset();
}

WiredActionCursor *wiredActionCursor(WiredEngine &engine) {
	TrackActions *actions = static_cast<TrackActions *>(engine.findActionHandler(kActionTrackCursor));
	return actions ? &actions->cursor() : nullptr;
}

ComponentResult wiredTrackBassAndTreble(ModernTrack &track, int16 &bass, int16 &treble) {
	MediaHandler *handler = track.handler();
	if (!handler || handler->mediaType() != kSoundMediaType)
		return kBadSelector;

	static_cast<SoundMediaHandler *>(handler)->bassAndTreble(bass, treble);
	return QuickTime::kNoErr;
}

ComponentResult wiredSetTrackBassAndTreble(ModernTrack &track, int32 bass, int32 treble) {
	MediaHandler *handler = track.handler();
	if (!handler || handler->mediaType() != kSoundMediaType)
		return kBadSelector;

	return static_cast<SoundMediaHandler *>(handler)->setBassAndTreble((int16)bass, (int16)treble);
}

ComponentResult wiredTrackIdleFrequency(ModernTrack &track, int32 &frequency) {
	MediaHandler *handler = track.handler();
	if (handler && handler->mediaType() == kTextMediaType) {
		frequency = static_cast<TextMediaHandler *>(handler)->idleFrequency();
		return QuickTime::kNoErr;
	}

	if (!handler || handler->mediaType() != kSpriteMediaType)
		return kBadSelector;

	frequency = static_cast<SpriteMediaHandler *>(handler)->idleFrequency();
	return QuickTime::kNoErr;
}

ComponentResult wiredSetTrackIdleFrequency(ModernTrack &track, int32 frequency, uint32 now) {
	MediaHandler *handler = track.handler();
	if (handler && handler->mediaType() == kTextMediaType) {
		static_cast<TextMediaHandler *>(handler)->setIdleFrequency((uint32)frequency, now);
		return QuickTime::kNoErr;
	}

	if (!handler || handler->mediaType() != kSpriteMediaType)
		return kBadSelector;

	return static_cast<SpriteMediaHandler *>(handler)->setIdleFrequency((uint32)frequency, now);
}

void createWiredTrackActions(WiredEngine &engine) {
	TrackActions *actions = new TrackActions();
	engine.adoptActionHandler(actions);
	engine.registerActions(kActionTrackVolume, kActionTrackBassTreble, actions);
}

} // End of namespace QuickTimeModern
