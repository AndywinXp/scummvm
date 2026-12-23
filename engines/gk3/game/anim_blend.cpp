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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/game/anim_blend.h"
#include "gk3/game/anim_blend_entry.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"

namespace Gk3 {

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
