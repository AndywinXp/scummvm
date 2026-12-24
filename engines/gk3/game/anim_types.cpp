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

#include "common/array.h"
#include "common/list.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_type_registry.h"
#include "gk3/anim/g_anim.h"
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
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vector3.h"
#include "gk3/config/static_config.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/anim_blend.h"
#include "gk3/game/anim_blend_entry.h"
#include "gk3/game/anim_gk3.h"
#include "gk3/game/anim_mom.h"
#include "gk3/game/anim_yak.h"
#include "gk3/game/animator.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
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

ClassInfo *AnimBase::initClassInfo() {
	return new ClassInfo("AnimBase", 1, 168, 500, nullptr, nullptr, reinterpret_cast<PersistStaticsFunction>(&AnimBase::serializeStatics), 0, nullptr);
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
		if (g_engine->isChineseBuild())
			return false;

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

AnimGk3::AnimGk3(const char *name) : AnimBase(name, 0, -16385, g_engine->getAnimDefaultExtension()) {
}

AnimGk3::AnimGk3(void *unused, const char *name) : AnimBase(unused, name, 0, -16385, g_engine->getAnimDefaultExtension()) {
}

AnimGk3::AnimGk3(const char *name, int factoryId, int allowedEventMask, const char *extension) : AnimBase(name, factoryId, allowedEventMask, extension) {
}

AnimGk3::AnimGk3(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension) : AnimBase(unused, name, factoryId, allowedEventMask, extension) {
}

AnimGk3::~AnimGk3() {
}

const char *AnimGk3::getTypeName() {
	return "gk3 animation";
}

void AnimGk3::addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) {
	AnimBase::addSound(frame, 1, name, volume, positional, position, model, minDistance, maxDistance);
}

AnimMom::AnimMom(const char *name) : AnimGk3(name, 1, kAllowedEventMask, ".mom") {
}

AnimMom::AnimMom(void *unused, const char *name) : AnimGk3(unused, name, 1, kAllowedEventMask, ".mom") {
}

AnimMom::~AnimMom() {
}

const char *AnimMom::getTypeName() {
	return "mom animation";
}

AnimYak::AnimYak(const char *name) : AnimBase(name, 2, kAllowedEventMask, ".yak") {
}

AnimYak::AnimYak(void *unused, const char *name) : AnimBase(unused, name, 2, kAllowedEventMask, ".yak") {
}

AnimYak::~AnimYak() {
}

const char *AnimYak::getTypeName() {
	return "yak animation";
}

bool AnimYak::hasAnimator() {
	return Gk3Engine::hasApp() && g_engine->getApp()->getAnimator();
}

void AnimYak::addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) {
	Vec3 pos = *position;

	if (positional && model && hasAnimator()) {
		char modelName[32];

		g_engine->getModelName(model, modelName, 32);

		Actor *actor = g_engine->getApp()->getAnimator()->findActorByName(modelName);
		if (actor) {
			float heading;

			actor->getSoundParams(&pos.x, &heading, &minDistance, &maxDistance);

			BoundingBox *bounds = g_engine->getModelBoundingBox(model);
			Vector3 corners[2];
			Vector3 middle;

			corners[0].x = bounds->min.x;
			corners[0].y = bounds->min.y;
			corners[0].z = bounds->min.z;
			corners[1].x = bounds->max.x;
			corners[1].y = bounds->max.y;
			corners[1].z = bounds->max.z;
			corners[0].midpointOfPair(&middle.x);
			pos.x = pos.x - middle.x;
			pos.y = pos.y - middle.y;
			pos.z = pos.z - middle.z;
		}
	}

	AnimBase::addSound(frame, 8, name, volume, positional, &pos, model, minDistance, maxDistance);
}

AnimBlendEntry::AnimBlendEntry() : _part(-1), _mesh(nullptr), _frameTransforms(nullptr), _baseTransform(Matrix4x3::identity), _locked(false), _reloadBase(true) {
}

AnimBlendEntry::~AnimBlendEntry() {
	unlockModel();
	delete[] _frameTransforms;
}

void AnimBlendEntry::lockModel() {
	if (!_locked) {
		_mesh->_animated++;
		_locked = true;
	}
}

void AnimBlendEntry::unlockModel() {
	if (_locked) {
		if (_mesh->_animated)
			_mesh->_animated--;

		_locked = false;
	}
}

bool AnimBlendEntry::init(GModel *model, int32 part, AnimBlend *blend) {
	model->touch();

	_mesh = model->getMesh(part);
	if (!_mesh)
		return false;

	_part = part;
	blend->touch();

	int32 frameCount = blend->getNumFrames();
	int32 transformCount = frameCount + 1;
	if (transformCount < 1)
		transformCount = 1;

	_frameTransforms = new Matrix4x3[transformCount];

	for (int32 i = 0; i < transformCount; i++)
		_frameTransforms[i] = Matrix4x3::identity;

	Matrix4x3 inverseFirst;

	blend->getModelActionTransform(&inverseFirst, model, 0, _part);
	inverseFirst.invert();

	for (int32 frame = 1; frame < frameCount; frame++) {
		Matrix4x3 frameTransform;

		blend->getModelActionTransform(&frameTransform, model, frame, _part);
		_frameTransforms[frame] = frameTransform;
		_frameTransforms[frame].multiply(&inverseFirst);
	}

	_reloadBase = true;
	return true;
}

void AnimBlendEntry::visit() {
}

void AnimBlendEntry::applyFrame(int32 frame) {
	if ((_mesh->_flags & 2) != 0 || _reloadBase) {
		_baseTransform = _mesh->_matrix;
		_reloadBase = false;
	}

	Matrix4x3 result = _frameTransforms[frame];

	result.multiply(&_baseTransform);
	_mesh->_matrix = result;
	_mesh->_flags |= 2;
	_mesh->_totalFlags |= 2;
}

AnimBlend::AnimBlend(const char *name) : AnimBase(name, 3, 0, g_engine->getAnimDefaultExtension()), _model(nullptr), _action(nullptr), _elapsedMs(0), _targetFrame(0), _currentFrame(0), _entryCount(0), _entries(nullptr), _pendingNotify(0, 0) {
}

AnimBlend::~AnimBlend() {
	delete[] _entries;
}

AnimBlend *AnimBlend::create(const char *name, bool loadNow) {
	AnimBlend *blend = new AnimBlend(name);

	if (loadNow)
		blend->load();

	return blend;
}

const char *AnimBlend::getTypeName() {
	return "blend";
}

void AnimBlend::resume() {
}

void AnimBlend::setModel(GModel *model) {
	lock();

	_action = findAction(model);
	if (!_action)
		return;

	if (_entries) {
		warning("AnimBlend::setModel(): the model is already set");
		delete[] _entries;
		_entries = nullptr;
		_entryCount = 0;
	}

	_model = model;
	model->touch();

	int32 meshCount = model->getMeshCount();
	Common::Array<bool> animated;

	animated.resize(meshCount, false);

	for (int32 i = 0; i < meshCount; i++) {
		animated[i] = _action->isMeshAnimated(i);
		if (animated[i])
			_entryCount++;
	}

	if (_entryCount) {
		_entries = new AnimBlendEntry[_entryCount];

		int32 slot = 0;

		for (int32 i = 0; i < meshCount; i++) {
			if (animated[i]) {
				_entries[slot].init(model, i, this);
				slot++;
			}
		}
	}
}

void AnimBlend::lockEntries() {
	for (int32 i = 0; i < _entryCount; i++)
		_entries[i].lockModel();
}

void AnimBlend::unlockEntries() {
	for (int32 i = 0; i < _entryCount; i++)
		_entries[i].unlockModel();
}

float AnimBlend::getYawChange(int8 part) {
	Matrix4x3 transform;
	float firstOut[2];
	float lastOut[2];

	touch();

	int32 lastFrame = _numFrames;

	getModelActionTransform(&transform, _model, 0, part);
	transform.getYawPitch(&firstOut[0], &firstOut[1]);
	getModelActionTransform(&transform, _model, lastFrame - 1, part);
	transform.getYawPitch(&lastOut[0], &lastOut[1]);
	return lastOut[1] - firstOut[1];
}

float AnimBlend::getPitchChange(int8 part) {
	Matrix4x3 transform;
	float firstOut[2];
	float lastOut[2];

	touch();

	int32 lastFrame = _numFrames;

	getModelActionTransform(&transform, _model, 0, part);
	transform.getYawPitch(&firstOut[0], &firstOut[1]);
	getModelActionTransform(&transform, _model, lastFrame - 1, part);
	transform.getYawPitch(&lastOut[0], &lastOut[1]);
	return lastOut[0] - firstOut[0];
}

float AnimBlend::getMaxYawChange() {
	if (!_entries) {
		warning("AnimBlend::getMaxYawChange(): there are no entries");
		return 0.0f;
	}

	float result = getYawChange((int8)_entries[0].getPart());

	for (int32 i = 1; i < _entryCount; i++) {
		float change = getYawChange((int8)_entries[i].getPart());
		if (fabs(result) < fabs((double)change))
			result = change;
	}

	return result;
}

float AnimBlend::getMaxPitchChange() {
	if (!_entries) {
		warning("AnimBlend::getMaxPitchChange(): there are no entries");
		return 0.0f;
	}

	float result = getPitchChange((int8)_entries[0].getPart());

	for (int32 i = 1; i < _entryCount; i++) {
		float change = getPitchChange((int8)_entries[i].getPart());
		if (fabs(result) < fabs((double)change))
			result = change;
	}

	return result;
}

void AnimBlend::setTargetFrame(int32 frame, const Notify *notify) {
	touch();

	if (frame >= 0) {
		if (frame > _numFrames)
			frame = _numFrames;
	} else {
		frame = 0;
	}

	_targetFrame = frame;
	postAndSetNotify(notify);
}

void AnimBlend::postAndSetNotify(const Notify *notify) {
	_pendingNotify.postAndAssign(notify);
}

void AnimBlend::resetBlend(const Notify *notify) {
	setTargetFrame(0, notify);
}

void AnimBlend::finishBlend() {
	int32 current = _currentFrame;
	int32 target = _targetFrame;

	_targetFrame = 0;

	int32 steps = current < 0 ? -current : current;
	if (steps)
		advance((steps + 1) * getFrameRate());

	_targetFrame = target;
}

void AnimBlend::advance(int32 elapsed) {
	int32 frame = _currentFrame;
	int32 remaining = _targetFrame - frame;
	if (remaining) {
		_elapsedMs += elapsed;

		if (getFrameRate() == 0) {
			warning("AnimBlend::advance(): the frame rate is zero");
			return;
		}

		int32 steps = (int32)((uint32)_elapsedMs / (uint32)getFrameRate());
		if (steps) {
			int32 distance = remaining < 0 ? -remaining : remaining;
			if (distance <= steps) {
				frame = _targetFrame;
				_elapsedMs = 0;
			} else {
				if (remaining <= 0)
					frame -= steps;
				else
					frame += steps;

				_elapsedMs -= steps * getFrameRate();
			}
		}
	}

	applyFrame(frame);

	if (_targetFrame == _currentFrame)
		postAndSetNotify(nullptr);
}

void AnimBlend::visitEntriesNop() {
	for (int32 i = 0; i < _entryCount; i++)
		_entries[i].visit();
}

void AnimBlend::applyFrame(int32 frame) {
	touch();
	touch();

	if (frame >= 0) {
		if (frame > _numFrames)
			frame = _numFrames;
	} else {
		frame = 0;
	}

	if (frame >= _numFrames)
		warning("AnimBlend::applyFrame(): frame %d has no transform", frame);

	for (int32 i = 0; i < _entryCount; i++) {
		AnimBlendEntry *entry = &_entries[i];
		GMesh *mesh = entry->getMesh();
		int32 part = entry->getPart();

		if ((mesh->_flags & 4) != 0 && frame) {
			for (int32 step = 1; step <= frame; step++)
				_action->applyDeltas(step, part, false);
		} else if (frame > _currentFrame) {
			for (int32 step = _currentFrame + 1; step <= frame; step++)
				_action->applyDeltas(step, part, false);
		} else if (frame < _currentFrame) {
			for (int32 step = _currentFrame; step > frame; step--)
				_action->applyDeltas(step, part, true);
		}

		entry->applyFrame(frame);
		mesh->_flags |= 0x10;
		mesh->_totalFlags |= 0x10;
	}

	_currentFrame = frame;
}

} // End of namespace Gk3
