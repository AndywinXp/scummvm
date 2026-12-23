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

#include "common/list.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_type_registry.h"
#include "gk3/anim/g_anim_action.h"
#include "gk3/anim/g_anim_action_list.h"
#include "gk3/anim/g_anim_event_list.h"
#include "gk3/anim/g_anim_events_x.h"
#include "gk3/anim/g_anim_events_x_actor_cue.h"
#include "gk3/anim/g_anim_events_x_blink.h"
#include "gk3/anim/g_anim_events_x_camera.h"
#include "gk3/anim/g_anim_events_x_caption.h"
#include "gk3/anim/g_anim_events_x_derived.h"
#include "gk3/anim/g_anim_events_x_dialogue.h"
#include "gk3/anim/g_anim_events_x_dialogue_cue.h"
#include "gk3/anim/g_anim_events_x_face_texture.h"
#include "gk3/anim/g_anim_events_x_footstep.h"
#include "gk3/anim/g_anim_events_x_glance.h"
#include "gk3/anim/g_anim_events_x_lip_synch.h"
#include "gk3/anim/g_anim_events_x_mood.h"
#include "gk3/anim/g_anim_events_x_play_sound_track.h"
#include "gk3/anim/g_anim_events_x_play_sound_track_tbs.h"
#include "gk3/anim/g_anim_events_x_sheep.h"
#include "gk3/anim/g_anim_events_x_speaker.h"
#include "gk3/anim/g_anim_events_x_speaker_caption.h"
#include "gk3/anim/g_anim_events_x_stop_all_sound_tracks.h"
#include "gk3/anim/g_anim_events_x_stop_sound_track.h"
#include "gk3/anim/g_anim_mouth_events.h"
#include "gk3/config/static_config.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/anim_gk3.h"
#include "gk3/game/anim_mom.h"
#include "gk3/game/anim_yak.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

namespace {

struct AnimEventTypeEntry {
	const char *name;
	int allowedMask;
};

const AnimEventTypeEntry kAnimEventTypes[21] = {
	{ "MOOD", 0x1 },
	{ "EXPRESSION", 0x2 },
	{ "BLINK", 0x4 },
	{ "GLANCE", 0x8 },
	{ "SPEAKER", 0x10 },
	{ "CAPTION", 0x20 },
	{ "DIALOGUE", 0x40 },
	{ "DIALOGUECUE", 0x80 },
	{ "CAMERA", 0x100 },
	{ "LIPSYNCH", 0x200 },
	{ "FOOTSTEP", 0x400 },
	{ "FOOTSCUFF", 0x800 },
	{ "ACTORCUE", 0x1000 },
	{ "FACETEX", 0x2000 },
	{ "UNFACETEX", 0x2000 },
	{ "SHEEP", 0x4000 },
	{ "PlaySoundTrack", 0x8000 },
	{ "StopSoundTrack", 0x8000 },
	{ "StopAllSoundTracks", 0x8000 },
	{ "PlaySoundTrackTBS", 0x8000 },
	{ "SpeakerCaption", 0x10000 }
};

} // End of anonymous namespace

AnimBase::AnimBase(const char *name, int factoryId, int allowedEventMask, const char *extension) : GAnim(name, factoryId), _allowedEventMask(allowedEventMask), _morphFrames(-1) {
	_extension = extension;
}

AnimBase::AnimBase(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension) : GAnim(unused, name, factoryId), _allowedEventMask(allowedEventMask), _morphFrames(-1) {
	_extension = extension;
}

AnimBase::AnimBase(AnimBase *source, const char *name, int typeMask) : GAnim(source, name, typeMask), _allowedEventMask(source->_allowedEventMask), _morphFrames(source->_morphFrames) {
}

AnimBase::~AnimBase() {
}

void AnimBase::serializeStatics(Persist *persist) {
	void *value = nullptr;

	Persist::persistTransientPtr(persist, "hMinDist", &value);

	if (!persist->isSaving())
		*g_engine->getAnimMinDistCookie() = 0;

	Persist::persistTransientPtr(persist, "hMaxDist", &value);

	if (!persist->isSaving())
		*g_engine->getAnimMaxDistCookie() = 0;
}

GAnim *AnimBase::clone(const char *name, int typeMask) {
	return new AnimBase(this, name, typeMask);
}

void AnimBase::addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) {
	if (positional && Gk3Engine::hasApp() && (minDistance == 1000000000.0f || maxDistance == 1000000000.0f)) {
		StaticConfig *staticConfig = g_engine->getApp()->getStaticConfig();

		staticConfig->setSectionIfStale(*g_engine->getAnimMinDistCookie(), "Sound");
		minDistance = staticConfig->getFloat(g_engine->getAnimMinDistCookie(), "Default Sound Min Distance", 200.0f);
		maxDistance = staticConfig->getFloat(g_engine->getAnimMaxDistCookie(), "Default Sound Max Distance", 2000.0f);
	}

	GAnim::addSound(frame, channelType, name, volume, positional, position, model, minDistance, maxDistance);
}

void AnimBase::registerAnimTypes() {
	AnimTypeRegistry *registry = g_engine->getAnimTypeRegistry();

	for (int type = 0; type < 3; type++) {
		AnimTypeEntry entry;

		entry.type = type;
		entry.create = AnimBase::create;
		entry.extra = nullptr;
		registry->creators.push_back(entry);
	}

	registry->defaultType = 0;
	registry->hasDefaultType = true;
}

GAnim *AnimBase::create(const char *name, int type, bool persistConstructor, void *extra) {
	if (type == 0) {
		if (persistConstructor)
			return new AnimGk3(nullptr, name);

		return new AnimGk3(name);
	}

	if (type == 1) {
		if (persistConstructor)
			return new AnimMom(nullptr, name);

		return new AnimMom(name);
	}

	if (type == 2) {
		if (persistConstructor)
			return new AnimYak(nullptr, name);

		return new AnimYak(name);
	}

	return nullptr;
}

GAnimEventsX *AnimBase::createEventFromEntry(int32 frame, const char *section, const char *keyword, char *rest, int allowedMask, const char *extension) {
	GAnimEventsX *result = nullptr;

	if (!extension)
		extension = g_engine->getAnimDefaultExtension();

	if (Gk3Engine::stringsEqualIgnoreCase(section, "[GK3]")) {
		int index = 0;
		while (index < 21 && !Gk3Engine::stringsEqualIgnoreCase(keyword, kAnimEventTypes[index].name))
			index++;

		if (index < 21) {
			if ((allowedMask & kAnimEventTypes[index].allowedMask) != 0) {
				switch (index) {
				case 0:
					result = GAnimEventsXMood::parseMood(frame, rest);
					break;

				case 1:
					result = GAnimEventsXMood::parseExpression(frame, rest);
					break;

				case 2:
					result = GAnimEventsXBlink::parse(frame, rest);
					break;

				case 3:
					result = GAnimEventsXGlance::parse(frame, rest);
					break;

				case 4:
					result = GAnimEventsXSpeaker::parse(frame, rest);
					break;

				case 5:
					result = GAnimEventsXCaption::parse(frame, rest);
					break;

				case 6:
					result = GAnimEventsXDialogue::parse(frame, rest);
					break;

				case 7:
					result = GAnimEventsXDialogueCue::parse(frame);
					break;

				case 8:
					result = GAnimEventsXCamera::parse(frame, rest);
					break;

				case 9:
					result = GAnimEventsXLipSynch::parseLipSynch(frame, rest);
					break;

				case 10:
					result = GAnimEventsXFootstep::parseFootstep(frame, rest);
					break;

				case 11:
					result = GAnimEventsXFootstep::parseFootscuff(frame, rest);
					break;

				case 12:
					result = GAnimEventsXActorCue::parseActorCue(frame, rest);
					break;

				case 13:
					result = GAnimEventsXFaceTexture::parseFaceTex(frame, rest);
					break;

				case 14:
					result = GAnimEventsXFaceTexture::parseUnfaceTex(frame, rest);
					break;

				case 15:
					result = GAnimEventsXSheep::parseSheep(frame, rest);
					break;

				case 16:
					result = GAnimEventsXPlaySoundTrack::parsePlaySoundTrack(frame, rest);
					break;

				case 17:
					result = GAnimEventsXStopSoundTrack::parseStopSoundTrack(frame, rest);
					break;

				case 18:
					result = GAnimEventsXStopAllSoundTracks::parseStopAllSoundTracks(frame);
					break;

				case 19:
					result = GAnimEventsXPlaySoundTrackTBS::parsePlaySoundTrackTBS(frame, rest);
					break;

				default:
					result = GAnimEventsXSpeakerCaption::parseSpeakerCaption(frame, rest);
					break;
				}
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Error: %s entries of type %s are not allowed in a %s file.", section, keyword, extension);
			}
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: unrecognized type %s in section %s (file type %s).", keyword, section, extension);
		}
	}

	return result;
}

bool AnimBase::collectLipSynchEvent(GAnimEventsX *event, void *list) {
	if (event->getCategory() == kAnimEventExtended && static_cast<GAnimEventsXDerived *>(event)->getTypeMask() == kAnimEventXLipSynch)
		static_cast<Common::List<GAnimEventsX *> *>(list)->push_front(event);

	return true;
}

void AnimBase::buildMouthEvents() {
	Common::List<GAnimEventsX *> lipSynchEvents;
	int actorId = 0;

	forEachEvent(collectLipSynchEvent, kAnimEventExtended, &lipSynchEvents);

	if (!lipSynchEvents.empty())
		actorId = static_cast<GAnimEventsXLipSynch *>(lipSynchEvents.front())->getActorId();

	GAnimMouthEvents *mouthEvents = new GAnimMouthEvents(actorId);

	for (int32 i = 0; i < _events.getCount(); i++) {
		GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
		if (event->getCategory() == kAnimEventExtended && static_cast<GAnimEventsXDerived *>(event)->getTypeMask() == kAnimEventXDialogueCue) {
			mouthEvents->setEndTimeFromFrames(event->getFrame() + 1);
			_events.removeElement(event);
			delete event;
			break;
		}
	}

	for (Common::List<GAnimEventsX *>::iterator it = lipSynchEvents.begin(); it != lipSynchEvents.end(); ++it) {
		GAnimEventsX *event = *it;

		mouthEvents->addMouthEvent(static_cast<GAnimEventsXLipSynch *>(event));
		_events.removeElement(event);
		delete event;
	}

	if (!lipSynchEvents.empty())
		_events.add(mouthEvents);
	else
		delete mouthEvents;
}

int AnimBase::load() {
	if (_flags & kAnimFlagNoFile) {
		_flags &= ~kAnimFlagNoFile;
	} else if (!isLoaded()) {
		GResource::load();
		loadFile(0);
		sortEventList(&_events);
		sortActionList(&_actions);
		buildMouthEvents();
	}

	return 0;
}

bool AnimBase::isKnownSection(const char *sectionName) {
	return Gk3Engine::stringsEqualIgnoreCase(sectionName, "[GK3]") || Gk3Engine::stringsEqualIgnoreCase(sectionName, "[OPTIONS]");
}

bool AnimBase::parseEntry(int32 frame, const char *section, const char *keyword, char *rest) {
	GAnimEventsX *event = createEventFromEntry(frame, section, keyword, rest, _allowedEventMask, _extension);
	if (event) {
		addEvent(event);
		return true;
	}

	if (!Gk3Engine::stringsEqualIgnoreCase(section, "[OPTIONS]"))
		return false;

	if (Gk3Engine::stringsEqualIgnoreCase(keyword, "FRAMERATE")) {
		int32 rate = 0;
		if (Gk3Engine::parseNextInt(&rate, rest) && rate > 0) {
			touch();
			_frameRate = 1000 / rate;
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: bad frame rate %d.", rate);
		}

		return true;
	}

	if (!Gk3Engine::stringsEqualIgnoreCase(keyword, "SIMPLE")) {
		if (Gk3Engine::stringsEqualIgnoreCase(keyword, "INTERPOLATE")) {
			setInterpolationEnabled(true);
			return true;
		}

		if (Gk3Engine::stringsEqualIgnoreCase(keyword, "NOINTERPOLATE")) {
			setInterpolationEnabled(false);
			return true;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Error: illegal option %s in section %s.", keyword, section);

		return false;
	}

	if (!Gk3Engine::fromString(rest, &_morphFrames)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: bad SIMPLE tag '%s' (couldn't get morph frames).", rest);
	}

	return true;
}

int AnimBase::checkSection(const char *sectionName) {
	if (Gk3Engine::stringsEqualIgnoreCase(sectionName, "[SETTINGS]") || Gk3Engine::stringsEqualIgnoreCase(sectionName, "[COMMENTS]"))
		return 1;

	if (!isKnownSection(sectionName))
		return 2;

	return 0;
}

int AnimBase::parseSectionLine(int32 frame, const char *sectionName, const char *rest) {
	char token[100];
	char *next = nullptr;
	const char *keyword = "";

	if (rest) {
		next = Gk3Engine::getNextToken(token, 100, const_cast<char *>(rest));
		keyword = token;
	}

	if (!next)
		next = const_cast<char *>("");

	if (!parseEntry(frame, sectionName, keyword, next)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Invalid data in section '%s': '%s'.", sectionName, rest ? rest : "");

		return 2;
	}

	return 0;
}

bool AnimBase::eventLess(const GAnimEventsX *first, const GAnimEventsX *second) {
	if (first->getFrame() < second->getFrame())
		return true;

	if (first->getFrame() > second->getFrame())
		return false;

	if (first->getCategory() < second->getCategory())
		return true;

	if (first->getCategory() > second->getCategory())
		return false;

	if (first->getCategory() == kAnimEventExtended)
		return static_cast<const GAnimEventsXDerived *>(first)->getTypeMask() < static_cast<const GAnimEventsXDerived *>(second)->getTypeMask();

	return first->getSequence() < second->getSequence();
}

void AnimBase::sortEventList(GAnimEventList *list) {
	int32 count = list->getCount();
	Common::Array<GAnimEventsX *> work;

	for (int32 i = 0; i < count; i++)
		work.push_back(static_cast<GAnimEventsX *>(*list->elementAt(i)));

	if (count > 0)
		sortPointers(&work[0], count);

	for (int32 i = 0; i < count; i++)
		*list->elementAt(i) = work[i];
}

void AnimBase::sortActionList(GAnimActionList *list) {
	int32 count = list->getCount();
	Common::Array<GAnimEventsX *> work;

	for (int32 i = 0; i < count; i++)
		work.push_back(static_cast<GAnimAction *>(*list->elementAt(i)));

	if (count > 0)
		sortPointers(&work[0], count);

	for (int32 i = 0; i < count; i++)
		*list->elementAt(i) = static_cast<GAnimAction *>(work[i]);
}

void AnimBase::sortPointers(GAnimEventsX **first, int32 count) {
	GAnimEventsX **last = first + count;

	if (count > 16) {
		introSortPointers(first, last);
		insertionSortPointers(first, first + 16);

		for (GAnimEventsX **current = first + 16; current != last; current++) {
			GAnimEventsX *value = *current;
			GAnimEventsX **slot = current;

			for (GAnimEventsX **previous = current - 1; eventLess(value, *previous); previous--) {
				*slot = *previous;
				slot = previous;
			}

			*slot = value;
		}
	} else {
		insertionSortPointers(first, last);
	}
}

void AnimBase::introSortPointers(GAnimEventsX **first, GAnimEventsX **last) {
	while (last - first > 16) {
		GAnimEventsX *pivot = medianOfThree(*first, first[(last - first) / 2], *(last - 1));
		GAnimEventsX **middle = partitionPointers(first, last, pivot);
		if (last - middle > middle - first) {
			introSortPointers(first, middle);
			first = middle;
		} else {
			introSortPointers(middle, last);
			last = middle;
		}
	}
}

void AnimBase::insertionSortPointers(GAnimEventsX **first, GAnimEventsX **last) {
	if (first == last)
		return;

	for (GAnimEventsX **current = first + 1; current != last; current++) {
		GAnimEventsX *value = *current;
		if (eventLess(value, *first)) {
			for (GAnimEventsX **slot = current; slot != first; slot--)
				*slot = *(slot - 1);

			*first = value;
		} else {
			GAnimEventsX **slot = current;

			for (GAnimEventsX **previous = current - 1; eventLess(value, *previous); previous--) {
				*slot = *previous;
				slot = previous;
			}

			*slot = value;
		}
	}
}

GAnimEventsX *AnimBase::medianOfThree(GAnimEventsX *first, GAnimEventsX *second, GAnimEventsX *third) {
	if (eventLess(first, second)) {
		if (!eventLess(second, third)) {
			if (eventLess(first, third))
				return third;

			return first;
		}

		return second;
	}

	if (eventLess(first, third))
		return first;

	if (!eventLess(second, third))
		return second;

	return third;
}

GAnimEventsX **AnimBase::partitionPointers(GAnimEventsX **first, GAnimEventsX **last, GAnimEventsX *pivot) {
	while (true) {
		if (!eventLess(*first, pivot)) {
			GAnimEventsX *value;

			do {
				last--;
				value = *last;
			} while (eventLess(pivot, value));

			if (last <= first)
				return first;

			GAnimEventsX *swap = *first;

			*first = *last;
			*last = swap;
		}

		first++;
	}
}

} // End of namespace Gk3
