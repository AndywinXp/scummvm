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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_type_registry.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_action.h"
#include "gk3/anim/g_anim_action_list.h"
#include "gk3/anim/g_anim_event_list.h"
#include "gk3/anim/g_anim_events_x.h"
#include "gk3/anim/g_anim_model_texture_event.h"
#include "gk3/anim/g_anim_model_visibility_event.h"
#include "gk3/anim/g_anim_morph_event.h"
#include "gk3/anim/g_anim_notify_event.h"
#include "gk3/anim/g_anim_scene_texture_event.h"
#include "gk3/anim/g_anim_scene_visibility_event.h"
#include "gk3/anim/g_anim_sound_event.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const int32 kNameBufferSize = 260;
static const float kSoundDistanceUnset = 1.0e9f;

GAnim::GAnim(const char *name, int factoryId) : GResource(name), _events(8), _actions(4), _morphs(4) {
	initMembers();
	_factoryId = factoryId;
}

GAnim::GAnim(GAnim *source, const char *name, int typeMask) : GResource(source, name), _events(8), _actions(4), _morphs(4) {
	initMembers();

	_flags = source->_flags;
	_curFrame = source->_curFrame;
	_interp = source->_interp;
	_numFrames = source->_numFrames;
	_frameRate = source->_frameRate;
	_elapsedTime = source->_elapsedTime;
	_notify.assignFrom(&source->_notify);
	_factoryId = source->_factoryId;
	_extension = source->_extension;
	_flags &= ~kAnimFlagEventsOffWhileParsing;

	source->lock();

	for (int32 i = 0; i < source->_events.getCount(); i++) {
		GAnimEventsX *event = static_cast<GAnimEventsX *>(*source->_events.elementAt(i));
		if ((typeMask & event->getCategory()) != 0)
			_events.add(event->clone(this));
	}

	if ((typeMask & kAnimEventAction) != 0) {
		for (int32 i = 0; i < source->_actions.getCount(); i++) {
			GAnimAction *action = static_cast<GAnimAction *>(*source->_actions.elementAt(i));

			_actions.add(action->clone(this));
		}
	}

	source->unlock();
}

GAnim::GAnim(void *unused, const char *name, int factoryId) : GResource(unused, name), _events(20), _actions(20), _morphs(20) {
	initMembers();
	_factoryId = factoryId;
}

GAnim::~GAnim() {
	unlockAll();
	unload();

	for (int32 i = 0; i < _morphs.getCount(); i++)
		static_cast<GMorph *>(*_morphs.elementAt(i))->_anim = nullptr;
}

const char *GAnim::initDefaultExtension() {
	g_engine->setAnimDefaultExtension(".anm");
	return g_engine->getAnimDefaultExtension();
}

bool GAnim::getDefaultInterpolation() {
	return g_engine->getAnimInterpolationEnabled();
}

void GAnim::setDefaultInterpolation(bool enabled) {
	g_engine->setAnimInterpolationEnabled(enabled);
}

void GAnim::initMembers() {
	_factoryId = -1;
	_flags = (g_engine->getAnimInterpolationEnabled() ? kAnimFlagInterpolate : 0) | kAnimFlagEventsOffWhileParsing;
	_curFrame = 0;
	_interp = 0.0f;
	_numFrames = 0;
	_frameRate = 0;
	_elapsedTime = 0;
	_extension = g_engine->getAnimDefaultExtension();
	_events.setOwnsItems(true);
	_actions.setOwnsItems(true);
}

GAnim *GAnim::clone(const char *name, int typeMask) {
	return new GAnim(this, name, typeMask);
}

const char *GAnim::getTypeName() {
	return "animation";
}

int32 GAnim::getFrameRate() {
	touch();

	if (_frameRate)
		return _frameRate;

	return g_engine->getFrameRate();
}

int GAnim::load() {
	if (_flags & kAnimFlagNoFile) {
		_flags &= ~kAnimFlagNoFile;
	} else if (!_loaded) {
		GResource::load();
		loadFile(0);

		if (_numFrames <= 0 && Gk3Engine::getExecutableMode() == kExecutableModeRelease)
			warning("GAnim::load(): anim(%s) has no frames!", _name);
	}

	return 0;
}

int GAnim::unload() {
	_actions.deleteAll();
	_events.deleteAll();
	return GResource::unload();
}

int GAnim::lock() {
	int result = GResource::lock();
	if (result == 1) {
		for (int32 i = 0; i < _events.getCount(); i++)
			static_cast<GAnimEventsX *>(*_events.elementAt(i))->acquire();
	}

	return result;
}

int GAnim::unlock() {
	int result = GResource::unlock();
	if (!result) {
		for (int32 i = 0; i < _events.getCount(); i++)
			static_cast<GAnimEventsX *>(*_events.elementAt(i))->release();
	}

	return result;
}

bool GAnim::isLocked() {
	return (GResource::isLocked() || (_flags & kAnimFlagPlaying) != 0) && (_flags & kAnimFlagNeverLocked) == 0;
}

void GAnim::serializeFields(Persist *persist) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;
	bool lockedOnLoad = false;

	if (!persist->isSaving()) {
		lockedOnLoad = true;
		_flags |= kAnimFlagNoFile;
	}

	GResource::serializeFields(persist);

	if (!persist->isSaving() && _lockCount <= 0) {
		lockedOnLoad = false;
		_flags &= ~kAnimFlagNoFile;
	}

	Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_CurFrame", &_curFrame, &defaultZeroInt);
	Persist::persistValue(persist, "m_Interp", &_interp, &defaultZeroFloat);
	Persist::persistValue(persist, "m_NumFrames", &_numFrames, &defaultZeroInt);
	Persist::persistValue(persist, "m_FrameRate", &_frameRate, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_ElapsedTime", &_elapsedTime, &defaultZeroInt);
	_notify.persistWithoutAutoSend(persist, "m_Notify");

	if (!persist->isSaving() && (_flags & kAnimFlagPlaying) != 0 && (g_engine->isChineseBuild() || !lockedOnLoad)) {
		int32 curFrame = _curFrame;
		float interp = _interp;

		_curFrame = -1;
		_interp = 0.0f;
		updateActions(curFrame + interp, 0);
		_curFrame = curFrame;
		_interp = interp;
	}
}

void GAnim::postLoad(Persist *persist) {
	GResource::postLoad(persist);

	if (!persist->isSaving() && !g_engine->isChineseBuild()) {
		int32 lockCount = _lockCount;
		if (lockCount > 0) {
			bool wasUnloaded = _loaded == 0;

			_lockCount = 0;
			load();
			_lockCount = lockCount;

			if (wasUnloaded && (_flags & kAnimFlagPlaying) != 0) {
				int32 curFrame = _curFrame;
				float interp = _interp;

				_curFrame = -1;
				_interp = 0.0f;
				updateActions(curFrame + interp, 0);
				_curFrame = curFrame;
				_interp = interp;
			}
		}
	}
}

void GAnim::setInterpolationEnabled(bool enabled) {
	uint32 flags = _flags;
	if (flags & kAnimFlagInterpolate) {
		if (!enabled) {
			if (_interp != 0.0f) {
				bool wasPaused = (flags & kAnimFlagPaused) != 0;
				if (wasPaused)
					_flags = flags & ~kAnimFlagPaused;

				updateToFrame((float)(_curFrame + 1), 0);

				if (wasPaused)
					_flags |= kAnimFlagPaused;
			}

			_flags &= ~kAnimFlagInterpolate;
			return;
		}
	} else if (!enabled) {
		_flags &= ~kAnimFlagInterpolate;
		return;
	}

	_flags = flags | kAnimFlagInterpolate;
}

void GAnim::getActionTransform(Matrix4x3 *outTransform, const char *actionName, int32 frame, int mesh) {
	touch();

	for (int32 i = 0; i < _actions.getCount(); i++) {
		GAnimAction *action = static_cast<GAnimAction *>(*_actions.elementAt(i));
		if (!action)
			continue;

		GModelAction *modelAction = action->getModelAction();
		if (Gk3Engine::stringsEqualIgnoreCase(modelAction->getName(), actionName)) {
			modelAction->getMeshTransform(outTransform, frame, mesh);

			if (action->hasTransform())
				outTransform->multiply(action->getTransform());

			return;
		}
	}

	error("Action %s not found in animation %s", actionName, _name);
}

void GAnim::getModelActionTransform(Matrix4x3 *outTransform, GModel *model, int32 frame, int mesh) {
	touch();

	GAnimAction *action = findActionEvent(model);
	if (action && action->getModelAction()->getModel() == model) {
		action->getModelAction()->getMeshTransform(outTransform, frame, mesh);

		if (action->hasTransform())
			outTransform->multiply(action->getTransform());
	} else {
		if (Gk3Engine::getExecutableMode() == kExecutableModeRelease)
			warning("Action for model %s not found in animation %s", model->getName(), _name);

		*outTransform = Matrix4x3::identity;
	}
}

bool GAnim::forEachEvent(EventCallback callback, int typeMask, void *argument) {
	touch();

	for (int32 i = 0; i < _events.getCount(); i++) {
		GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
		if ((typeMask & event->getCategory()) != 0 && !callback(event, argument))
			return false;
	}

	if ((typeMask & kAnimEventAction) == 0)
		return true;

	for (int32 i = 0; i < _actions.getCount(); i++) {
		if (!callback(static_cast<GAnimAction *>(*_actions.elementAt(i)), argument))
			return false;
	}

	return true;
}

void GAnim::getActionTargets(PtrArray *modelNames, PtrArray *kinds) {
	touch();

	for (int32 i = 0; i < _actions.getCount(); i++) {
		GAnimAction *action = static_cast<GAnimAction *>(*_actions.elementAt(i));
		if (!action)
			continue;

		if (modelNames) {
			const char *modelName = action->getModelAction()->getModel()->getName();
			uint32 size = strlen(modelName) + 1;
			char *copy = new char[size];

			Common::strlcpy(copy, modelName, size);
			modelNames->add(copy);
		}

		if (kinds) {
			int kind = 0;

			if (action->isAbsolute())
				kind = 2 - (action->hasTransform() ? 1 : 0);

			kinds->add((void *)(intptr)kind);
		}
	}
}

GAnimAction *GAnim::findActionEvent(GModel *model) {
	touch();

	for (int32 i = 0; i < _actions.getCount(); i++) {
		GAnimAction *action = static_cast<GAnimAction *>(*_actions.elementAt(i));
		if (action->getModelAction()->getModel() == model)
			return action;
	}

	return nullptr;
}

void GAnim::play(int loop, const Notify *notify) {
	touch();

	if (_numFrames > 0) {
		stop(0xFFFF, 0);
		lock();

		if (loop)
			_flags |= kAnimFlagLoop;
		else
			_flags &= ~kAnimFlagLoop;

		_flags = (_flags & ~kAnimFlagPaused) | kAnimFlagPlaying | kAnimFlagSkipAdvance;

		if (notify) {
			_notify.setTarget(notify->getTarget());
			_notify.setCode(notify->getCode());
		} else {
			_notify.setTarget(0);
			_notify.setCode(0);
		}

		_curFrame = -1;
		_interp = 0.0f;
		updateActions(0.0f, 0);
	}
}

void GAnim::stop(int skipMask, int keepNotify) {
	if (_flags & kAnimFlagPlaying) {
		if (!keepNotify) {
			_notify.setTarget(0);
			_notify.setCode(0);
		}

		_flags &= ~(kAnimFlagPaused | kAnimFlagLoop);
		updateToFrame((float)_numFrames, skipMask);
		_elapsedTime = 0;
		_curFrame = 0;
		_interp = 0.0f;
		_flags &= ~kAnimFlagPlaying;

		for (int32 i = 0; i < _events.getCount(); i++) {
			GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
			if (event->getFlags() & kAnimEventFlagAnimStopped)
				event->onAnimStopped(keepNotify);
		}
	}
}

void GAnim::pause() {
	if (_loaded) {
		if ((_flags & kAnimFlagPlaying) != 0 && (_flags & kAnimFlagPaused) == 0) {
			_flags |= kAnimFlagPaused;

			for (int32 i = 0; i < _events.getCount(); i++) {
				GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
				if (event->getFlags() & kAnimEventFlagPause)
					event->pause();
			}
		}
	}
}

void GAnim::resume() {
	if (_flags & kAnimFlagPaused) {
		_flags &= ~kAnimFlagPaused;

		for (int32 i = 0; i < _events.getCount(); i++) {
			GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
			if (event->getFlags() & kAnimEventFlagResume)
				event->resume();
		}
	}
}

void GAnim::initModel(GModel *model) {
	bool eventsOff = (_flags & kAnimFlagEventsOffWhileParsing) != 0;

	_flags &= ~kAnimFlagEventsOffWhileParsing;

	if (!_actions.getCount())
		loadActionsOnly();

	for (int32 i = 0; i < _actions.getCount(); i++) {
		GAnimAction *action = static_cast<GAnimAction *>(*_actions.elementAt(i));
		GModelAction *modelAction = action->getModelAction();
		GModel *actionModel = modelAction->getModel();
		if (!model || actionModel == model) {
			if (action->hasTransform())
				actionModel->setTransform(action->getTransform(), -1);

			modelAction->applyFrame(0);
			actionModel->_appliedAction = nullptr;
		}
	}

	for (int32 i = 0; i < _events.getCount(); i++) {
		GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
		if (event->getFrame() == 0) {
			if (event->getCategory() == kAnimEventModelTexture) {
				GModel *eventModel = static_cast<GAnimModelTextureEvent *>(event)->getModel();
				if (model && eventModel != model)
					continue;
			} else {
				if (event->getCategory() != kAnimEventModelVisibility)
					continue;

				GModel *eventModel = static_cast<GAnimModelVisibilityEvent *>(event)->getModel();
				if (model && eventModel != model)
					continue;
			}

			event->execute(this);
		}
	}

	if (eventsOff)
		_flags |= kAnimFlagEventsOffWhileParsing;
	else
		_flags &= ~kAnimFlagEventsOffWhileParsing;
}

void GAnim::advance(int32 elapsed, int8 skipMask) {
	if (_flags & kAnimFlagSkipAdvance) {
		_flags &= ~kAnimFlagSkipAdvance;
	} else if ((_flags & kAnimFlagPlaying) != 0 && (_flags & kAnimFlagPaused) == 0) {
		_elapsedTime += elapsed;
		touch();

		int32 frameRate = _frameRate;
		if (!frameRate)
			frameRate = g_engine->getFrameRate();

		if (frameRate == 0) {
			warning("GAnim::advance(): the frame rate of animation %s is zero", _name);
			return;
		}

		float frame = chopDiv(_elapsedTime, frameRate);

		updateToFrame(frame, skipMask);
	}
}

void GAnim::advanceFrames(int32 frames, int8 skipMask) {
	advanceToFrame(frames + _curFrame, skipMask);
}

void GAnim::advanceToFrame(int32 frame, int8 skipMask) {
	if (frame > _curFrame) {
		int32 target = frame;
		int32 partial = 0;

		if (_interp != 0.0f) {
			touch();

			int32 frameRate = _frameRate;
			if (!frameRate)
				frameRate = g_engine->getFrameRate();

			partial = (int32)chopAdd(chopMul(chopSub(1.0f, _interp), frameRate), 0.5f);
			target = frame - 1;
		}

		int32 start = _curFrame < 0 ? 0 : _curFrame;

		touch();

		int32 frameRate = _frameRate;
		if (!frameRate)
			frameRate = g_engine->getFrameRate();

		int32 elapsed = frameRate * (target - start);

		_flags &= ~kAnimFlagSkipAdvance;
		advance(elapsed + partial, skipMask);
	}
}

int32 GAnim::attachMorph(GMorph *morph) {
	return _morphs.add(morph);
}

void GAnim::detachMorph(GMorph *morph) {
	_morphs.removeElement(morph);
}

void GAnim::addEvent(GAnimEventsX *event) {
	_events.add(event);

	if (_lockCount > 0)
		event->acquire();
}

int32 GAnim::addAction(int32 frame, const char *actionName, const Matrix4x3 *transform, bool absolute) {
	touch();
	return createAction(frame, actionName, transform, absolute);
}

void GAnim::addEventLoaded(GAnimEventsX *event) {
	touch();
	addEvent(event);
}

void GAnim::addNotify(int32 frame, const char *text) {
	touch();

	if (frame >= _numFrames)
		_numFrames = frame + 1;

	addEvent(new GAnimNotifyEvent(frame, g_engine->getNotifyHandle(), 0, text));
}

void GAnim::addModelTexture(int32 frame, int model, int mesh, int group, int texture) {
	touch();
	addEvent(new GAnimModelTextureEvent(frame, model, mesh, group, texture));
}

void GAnim::addModelVisibility(int32 frame, int model, int mesh, int group, bool visible) {
	touch();
	addEvent(new GAnimModelVisibilityEvent(frame, model, mesh, group, visible));
}

void GAnim::addMorphEvent(int32 frame, int animHandle, int32 targetFrame, int32 frameCount) {
	touch();
	addEvent(new GAnimMorphEvent(frame, animHandle, targetFrame, frameCount));
}

void GAnim::addNotifyRecord(int32 frame, const Notify *notify) {
	touch();

	if (frame >= _numFrames)
		_numFrames = frame + 1;

	addEvent(new GAnimNotifyEvent(frame, notify->getTarget(), notify->getCode(), nullptr));
}

void GAnim::addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) {
	touch();
	addEvent(new GAnimSoundEvent(frame, channelType, name, volume, positional, position, model, minDistance, maxDistance));
}

void GAnim::addSceneTexture(int32 frame, int scene, const char *modelName, int texture) {
	touch();
	addEvent(new GAnimSceneTextureEvent(frame, scene, modelName, texture));
}

void GAnim::addSceneVisibility(int32 frame, int scene, const char *modelName, bool visible) {
	touch();
	addEvent(new GAnimSceneVisibilityEvent(frame, scene, modelName, visible));
}

void GAnim::loadFile(int unused) {
	int fileHandle = 0;
	char fileName[kNameBufferSize];

	openFile(&fileHandle, fileName);

	if (fileHandle) {
		bool eventsOff = (_flags & kAnimFlagEventsOffWhileParsing) != 0;
		GFileStream stream(fileHandle);

		_flags &= ~kAnimFlagEventsOffWhileParsing;
		parse(&stream, fileName);

		if (eventsOff)
			_flags |= kAnimFlagEventsOffWhileParsing;
		else
			_flags &= ~kAnimFlagEventsOffWhileParsing;

		g_engine->getFileMgr()->close(fileHandle);
	}
}

void GAnim::parse(GStream *stream, const char *fileName) {
	typedef int (GAnim::*SectionParser)(GStream *stream, int32 *lineNumber);

	struct SectionEntry {
		const char *name;
		SectionParser parser;
	};

	static const SectionEntry kSections[] = {
		{ "[HEADER]", &GAnim::parseHeader },
		{ "[ACTIONS]", &GAnim::parseActions },
		{ "[MVISIBILITY]", &GAnim::parseModelVisibility },
		{ "[MTEXTURES]", &GAnim::parseModelTextures },
		{ "[MORPHS]", &GAnim::parseMorphs },
		{ "[SVISIBILITY]", &GAnim::parseSceneVisibility },
		{ "[STEXTURES]", &GAnim::parseSceneTextures },
		{ "[SOUNDS]", &GAnim::parseSounds },
		{ "[NOTIFY]", &GAnim::parseNotify },
		{ nullptr, nullptr }
	};

	char line[600];
	char token[80];
	int32 lineNumber = 0;
	int result = 0;
	bool reported = false;

	setInterpolationEnabled(g_engine->getAnimInterpolationEnabled());

	while (result != 2 && result != 3 && Gk3Engine::readConfigLine(stream, line, 600, &lineNumber)) {
		Gk3Engine::getNextToken(token, 80, line);

		const SectionEntry *entry = kSections;
		while (entry->name && !Gk3Engine::stringsEqualIgnoreCase(entry->name, token))
			entry++;

		if (entry->name) {
			result = (this->*entry->parser)(stream, &lineNumber);
			continue;
		}

		result = checkSection(token);
		switch (result) {
		case 0:
			reported = false;
			result = parseSection(stream, &lineNumber, token);
			break;

		case 1:
			reported = true;
			break;

		case 2:
		case 3:
			if (!reported)
				warning("Unrecognized section found at %s, line %d. Ignoring...", fileName, lineNumber);

			result = 1;
			reported = true;
			break;

		default:
			break;
		}
	}

	if (result >= 0 && result <= 1) {
		preloadEvents();
		return;
	}

	if (result == 2) {
		warning("Error reading %s, line %d", fileName, lineNumber);
		return;
	}

	error("Error reading %s, line %d", fileName, lineNumber);
}

GModelAction *GAnim::findAction(GModel *model) {
	for (int32 i = 0; i < _actions.getCount(); i++) {
		GModelAction *modelAction = static_cast<GAnimAction *>(*_actions.elementAt(i))->getModelAction();

		if (modelAction->getModel() == model)
			return modelAction;
	}

	return nullptr;
}

int GAnim::checkSection(const char *sectionName) {
	return 2;
}

int GAnim::parseSection(GStream *stream, int32 *lineNumber, const char *sectionName) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[6000];
	int32 parsed = 0;

	while (Gk3Engine::readConfigLine(stream, line, 6000, lineNumber)) {
		int32 frame;
		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			break;

		int result = parseSectionLine(frame, sectionName, rest);
		if (result == 2 || result == 3)
			return result;

		parsed++;

		if (parsed >= count)
			return 0;
	}

	return 2;
}

int GAnim::parseSectionLine(int32 frame, const char *sectionName, const char *rest) {
	return 2;
}

void GAnim::updateToFrame(float frame, int skipMask) {
	int32 targetFrame = (int32)frame;

	updateActions(frame, (int8)skipMask);

	for (int32 current = _curFrame; targetFrame > current; current = _curFrame) {
		int32 numFrames = _numFrames;
		if (current >= numFrames)
			break;

		_curFrame = current + 1;

		if (_curFrame < numFrames)
			fireEventsAtFrame(skipMask);
	}

	int32 lastFrame = _numFrames - 1;
	if (_curFrame >= lastFrame) {
		_curFrame = lastFrame;
		_elapsedTime = 0;
		_interp = 0.0f;
		_flags &= ~(kAnimFlagPaused | kAnimFlagPlaying);

		stopEvents();
		g_engine->postNotify(&_notify);
		unlock();

		if (_flags & kAnimFlagLoop)
			play(_flags & kAnimFlagLoop, &_notify);
	}
}

void GAnim::fireEventsAtFrame(int skipMask) {
	for (int32 i = 0; i < _events.getCount(); i++) {
		GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
		if ((skipMask & event->getCategory()) == 0) {
			if (event->getFrame() == _curFrame)
				event->execute(this);

			if (event->getFlags() & kAnimEventFlagUpdate)
				event->update(_curFrame);
		}
	}
}

void GAnim::updateActions(float frame, int8 skipActions) {
	int32 wholeFrame = (int32)frame;

	if ((skipActions & 1) == 0) {
		if ((_flags & kAnimFlagInterpolate) == 0)
			frame = (float)wholeFrame;

		for (int32 i = 0; i < _actions.getCount(); i++)
			updateAction(frame, static_cast<GAnimAction *>(*_actions.elementAt(i)));
	}

	_interp = frame - (float)wholeFrame;
}

void GAnim::updateAction(float frame, GAnimAction *action) {
	int32 curFrame = _curFrame;
	int32 targetFrame = (int32)frame;
	float fraction = frame - (float)targetFrame;

	if (action->isActive() && (action->getFlags() & kAnimEventFlagUpdate) != 0 && curFrame < targetFrame && _interp != 0.0f) {
		action->applyInterpolated(curFrame, 1.0f);
		curFrame++;
	}

	int32 i;
	for (i = curFrame + 1; i <= targetFrame; i++) {
		if (action->getFrame() == i)
			action->execute(this);

		if (action->getFlags() & kAnimEventFlagUpdate)
			action->update(i);
	}

	if ((action->getFlags() & kAnimEventFlagUpdate) != 0 && fraction != 0.0f)
		action->applyInterpolated(i, fraction);
}

void GAnim::stopEvents() {
	for (int32 i = 0; i < _events.getCount(); i++) {
		GAnimEventsX *event = static_cast<GAnimEventsX *>(*_events.elementAt(i));
		if (event->getFlags() & kAnimEventFlagStop)
			event->stop();
	}

	for (int32 i = 0; i < _actions.getCount(); i++) {
		GAnimAction *action = static_cast<GAnimAction *>(*_actions.elementAt(i));
		if (action->getFlags() & kAnimEventFlagStop)
			action->stop();
	}
}

void GAnim::preloadEvents() {
	for (int32 i = 0; i < _events.getCount(); i++)
		static_cast<GAnimEventsX *>(*_events.elementAt(i))->preload();

	for (int32 i = 0; i < _actions.getCount(); i++)
		static_cast<GAnimAction *>(*_actions.elementAt(i))->preload();
}

int GAnim::openFile(int *fileHandle, char *nameBuffer) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;

	Common::strlcpy(nameBuffer, _name, kNameBufferSize);
	Common::strlcat(nameBuffer, _extension, kNameBufferSize);

	if (*fileHandle) {
		fileMgr->close(*fileHandle);
		*fileHandle = 0;
	}

	*fileHandle = *fileMgr->open(&handleStorage, nameBuffer, 1);
	if (!*fileHandle) {
		g_engine->reportMissingResource(getTypeName(), nameBuffer);

		Common::strlcpy(nameBuffer, "default", kNameBufferSize);
		Common::strlcat(nameBuffer, g_engine->getAnimDefaultExtension(), kNameBufferSize);

		*fileHandle = *fileMgr->open(&handleStorage, nameBuffer, 1);
	}

	if (!*fileHandle)
		error("Error opening %s", nameBuffer);

	return *fileHandle;
}

int32 GAnim::createAction(int32 frame, const char *actionName, const Matrix4x3 *transform, bool absolute) {
	GModelAction *modelAction = new GModelAction(actionName);
	return _actions.add(new GAnimAction(frame, modelAction, transform, absolute));
}

int GAnim::parseActions(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char actionName[80];
	int32 parsed = 0;

	if (_actions.getCount()) {
		while (Gk3Engine::readConfigLine(stream, line, 600, lineNumber)) {
			parsed++;

			if (parsed >= count)
				return 0;
		}

		return 2;
	}

	while (parsed < count) {
		Matrix4x3 transform;
		bool hasTransform = false;
		bool absolute = false;
		int32 frame;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(actionName, 80, rest);
		if (!rest)
			return 2;

		if (Gk3Engine::stringsEqualIgnoreCase(rest, "ABSOLUTE")) {
			absolute = true;
		} else {
			Vec3 position1;
			Vec3 position2;
			float angle1;
			float angle2;
			char *next = Gk3Engine::parseNextVec3(&position1, rest);
			if (next) {
				next = Gk3Engine::parseNextFloat(&angle1, next);
				if (!next)
					return 2;

				next = Gk3Engine::parseNextVec3(&position2, next);
				if (!next || !Gk3Engine::parseNextFloat(&angle2, next))
					return 2;

				float swapped = position1.y;

				position1.y = position1.z;
				position1.z = swapped;

				swapped = position2.y;
				position2.y = position2.z;
				position2.z = swapped;

				transform = Matrix4x3::identity;
				transform.translateX = -position1.x + transform.translateX;
				transform.translateY = -position1.y + transform.translateY;
				transform.translateZ = transform.translateZ - position1.z;

				float angle = angle2 * 0.017453292 - angle1 * 0.017453292;

				transform.rotateY(angle);
				hasTransform = true;
				absolute = true;
				transform.translateX = position2.x + transform.translateX;
				transform.translateY = position2.y + transform.translateY;
				transform.translateZ = position2.z + transform.translateZ;
			}
		}

		createAction(frame, actionName, hasTransform ? &transform : nullptr, absolute);
		parsed++;
	}

	return 0;
}

void GAnim::loadActionsOnly() {
	int fileHandle = 0;
	char fileName[kNameBufferSize];

	openFile(&fileHandle, fileName);

	if (!fileHandle)
		return;

	GFileStream stream(fileHandle);
	char line[600];
	char token[80];
	int32 lineNumber = 0;
	int result = 0;
	int32 handled = 0;

	while (result != 2 && result != 3 && handled < 4 && Gk3Engine::readConfigLine(&stream, line, 600, &lineNumber)) {
		Gk3Engine::getNextToken(token, 80, line);

		if (Gk3Engine::stringsEqualIgnoreCase(token, "[HEADER]"))
			result = parseHeader(&stream, &lineNumber);
		else if (Gk3Engine::stringsEqualIgnoreCase(token, "[ACTIONS]"))
			result = parseActions(&stream, &lineNumber);
		else if (Gk3Engine::stringsEqualIgnoreCase(token, "[MTEXTURES]"))
			result = parseModelTextures(&stream, &lineNumber);
		else if (Gk3Engine::stringsEqualIgnoreCase(token, "[MVISIBILITY]"))
			result = parseModelVisibility(&stream, &lineNumber);
		else
			continue;

		handled++;

		if (result == 2)
			warning("Error reading %s, line %d", fileName, lineNumber);
		else if (result != 0 && result != 1)
			error("Error reading %s, line %d", fileName, lineNumber);
	}

	g_engine->getFileMgr()->close(fileHandle);
}

int GAnim::parseHeader(GStream *stream, int32 *lineNumber) {
	if (Gk3Engine::readInt(stream, &_numFrames, lineNumber) && _numFrames > 1)
		return 0;

	return 2;
}

int GAnim::parseModelTextures(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char modelName[80];
	char textureName[80];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;
		int32 mesh;
		int32 group;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(modelName, 80, rest);
		if (!rest)
			return 2;

		rest = Gk3Engine::parseNextInt(&mesh, rest);
		if (!rest)
			return 2;

		rest = Gk3Engine::parseNextInt(&group, rest);
		if (!rest)
			return 2;

		Gk3Engine::getNextToken(textureName, 80, rest);
		if (!textureName[0])
			return 2;

		int model = g_engine->findOrCreateModelHandle(modelName, -1, 0);
		int texture = g_engine->loadTexture(textureName, 0, 1, 2);

		addEvent(new GAnimModelTextureEvent(frame, model, mesh, group, texture));
	}

	return 0;
}

int GAnim::parseModelVisibility(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char modelName[80];
	char state[80];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;
		int32 mesh = -1;
		int32 group = -1;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame < 0 || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(modelName, 80, rest);
		if (!modelName[0])
			return 2;

		int model = g_engine->findOrCreateModelHandle(modelName, -1, 0);
		if (!model)
			return 2;

		if (Common::isDigit(*rest)) {
			rest = Gk3Engine::parseNextInt(&mesh, rest);
			if (!rest || mesh < 0 || mesh >= g_engine->getModelMeshCount(model))
				return 2;

			if (Common::isDigit(*rest)) {
				rest = Gk3Engine::parseNextInt(&group, rest);
				if (!rest || group < 0 || group >= g_engine->getModelMeshGroupCount(model, mesh))
					return 2;
			}
		}

		if (!Gk3Engine::getNextToken(state, 80, rest))
			return 2;

		bool visible;

		if (Gk3Engine::stringsEqualIgnoreCase(state, "on"))
			visible = true;
		else if (Gk3Engine::stringsEqualIgnoreCase(state, "off"))
			visible = false;
		else
			return 2;

		addEvent(new GAnimModelVisibilityEvent(frame, model, mesh, group, visible));
	}

	return 0;
}

int GAnim::parseMorphs(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char animName[80];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;
		int32 targetFrame;
		int32 frameCount;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(animName, 80, rest);
		if (!animName[0])
			return 2;

		rest = Gk3Engine::parseNextInt(&targetFrame, rest);
		if (!rest || !Gk3Engine::parseNextInt(&frameCount, rest))
			return 2;

		int animHandle = g_engine->loadAnimHandle(animName, -1, 0);

		addEvent(new GAnimMorphEvent(frame, animHandle, targetFrame, frameCount));
	}

	return 0;
}

int GAnim::parseSceneVisibility(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char sceneName[80];
	char modelName[80];
	char state[80];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(sceneName, 80, rest);
		if (!sceneName[0])
			return 2;

		rest = Gk3Engine::getNextToken(modelName, 80, rest);
		if (!rest || !Gk3Engine::getNextToken(state, 80, rest))
			return 2;

		bool visible = !Gk3Engine::stringsEqualIgnoreCase(state, "off");
		int scene = g_engine->loadSceneHandle(sceneName, 0);

		addEvent(new GAnimSceneVisibilityEvent(frame, scene, modelName, visible));
	}

	return 0;
}

int GAnim::parseSceneTextures(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char sceneName[80];
	char modelName[80];
	char textureName[80];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(sceneName, 80, rest);
		if (!rest)
			return 2;

		rest = Gk3Engine::getNextToken(modelName, 80, rest);
		if (!rest)
			return 2;

		Gk3Engine::getNextToken(textureName, 80, rest);
		if (!textureName[0])
			return 2;

		int scene = g_engine->loadSceneHandle(sceneName, 0);
		int texture = g_engine->loadTexture(textureName, 0, 1, 2);

		addEvent(new GAnimSceneTextureEvent(frame, scene, modelName, texture));
	}

	return 0;
}

int GAnim::parseSounds(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[600];
	char soundName[80];
	char modelName[80];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;
		int32 volume = 100;
		bool positional = false;
		Vec3 position = Vec3::zero;
		float minDistance = kSoundDistanceUnset;
		float maxDistance = kSoundDistanceUnset;
		int model = 0;

		if (!Gk3Engine::readConfigLine(stream, line, 600, lineNumber))
			return 2;

		char *rest = Gk3Engine::parseNextInt(&frame, line);
		if (!rest || frame >= _numFrames)
			return 2;

		rest = Gk3Engine::getNextToken(soundName, 80, rest);
		if (!rest)
			return 2;

		rest = Gk3Engine::parseNextInt(&volume, rest);
		if (!rest || volume < 0 || volume > 100)
			return 2;

		bool namesModel = false;

		for (const char *scan = rest; *scan != '\0' && *scan != ','; scan++) {
			if (Common::isAlpha(*scan) && *scan != 'e' && *scan != 'E') {
				namesModel = true;
				break;
			}
		}

		if (namesModel) {
			char *next = Gk3Engine::getNextToken(modelName, 80, rest);
			if (next) {
				float parsedMinimum;

				model = g_engine->findOrCreateModelHandle(modelName, -1, 0);
				positional = true;
				next = Gk3Engine::parseNextFloat(&parsedMinimum, next);
				if (next) {
					minDistance = parsedMinimum;
					Gk3Engine::parseNextFloat(&maxDistance, next);
				}
			}
		} else {
			char *next = Gk3Engine::parseNextVec3(&position, rest);
			if (next) {
				float parsedMinimum;
				float swapped = position.y;

				position.y = position.z;
				position.z = swapped;
				positional = true;
				next = Gk3Engine::parseNextFloat(&parsedMinimum, next);
				if (next) {
					minDistance = parsedMinimum;
					Gk3Engine::parseNextFloat(&maxDistance, next);
				}
			}
		}

		addSound(frame, 0, soundName, volume, positional, &position, model, minDistance, maxDistance);
	}

	return 0;
}

int GAnim::parseNotify(GStream *stream, int32 *lineNumber) {
	int32 count;

	if (!Gk3Engine::readInt(stream, &count, lineNumber))
		return 2;

	if (count <= 0)
		return 0;

	char line[6000];

	for (int32 parsed = 0; parsed < count; parsed++) {
		int32 frame;

		if (!Gk3Engine::readConfigLine(stream, line, 6000, lineNumber))
			return 2;

		char *text = Gk3Engine::parseNextInt(&frame, line);
		if (!text || frame >= _numFrames)
			return 2;

		addNotify(frame, text);
	}

	return 0;
}

GAnimAction *GAnim::getAction(int32 index) {
	return static_cast<GAnimAction *>(*_actions.elementAt(index));
}

GAnimEventsX *GAnim::getEvent(int32 index) {
	return static_cast<GAnimEventsX *>(*_events.elementAt(index));
}

GAnimActionList::GAnimActionList(int32 growStep) : PtrArray(growStep) {
}

GAnimActionList::~GAnimActionList() {
	if (getOwnsItems())
		deleteAll();
}

void GAnimActionList::deleteItem(void *item) {
	delete static_cast<GAnimAction *>(item);
}

GAnimEventList::GAnimEventList(int32 growStep) : PtrArray(growStep) {
}

GAnimEventList::~GAnimEventList() {
	if (getOwnsItems())
		deleteAll();
}

void GAnimEventList::deleteItem(void *item) {
	delete static_cast<GAnimEventsX *>(item);
}

AnimTypeRegistry::AnimTypeRegistry() : hasDefaultType(false), defaultType(-1) {
}

GAnim *AnimTypeRegistry::create(const char *name, int type, int persistConstructor) {
	int wantedType = type;

	if (type == -1) {
		if (!hasDefaultType)
			return new GAnim(name, -1);

		wantedType = defaultType;
	}

	for (uint32 i = 0; i < creators.size(); i++) {
		if (creators[i].type == wantedType) {
			GAnim *anim = creators[i].create(name, wantedType, persistConstructor != 0, creators[i].extra);

			if (anim)
				return anim;

			break;
		}
	}

	return new GAnim(name, -1);
}

} // End of namespace Gk3
