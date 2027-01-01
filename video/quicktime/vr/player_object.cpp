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

#include "video/quicktime/vr/bar.h"

#include "video/quicktime/vr/player_vr2.h"

namespace QuickTimeVr {

// The step of the volume for a press of the up and down keys.
static const int kVolumeKeyStep = 64;

ObjectView *Vr2Player::objectViewOfNode() const {
	return _view ? _views->objectView(*_view) : nullptr;
}

bool Vr2Player::objectKey(const Common::KeyState &key) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return false;

	// Space starts and stops the animation of the views, Return the one of the frames; a movie that
	// has none keeps still, and the key is taken all the same.
	if (key.keycode == Common::KEYCODE_SPACE) {
		if (object->viewAnimationEnabled() || object->sampleAnimatesViews())
			enableViewAnimation(!object->viewAnimationEnabled());

		return true;
	}

	if (key.keycode == Common::KEYCODE_RETURN) {
		if (object->frameAnimationEnabled() || object->sampleAnimatesViewFrames())
			enableFrameAnimation(!object->frameAnimationEnabled());

		return true;
	}

	return false;
}

bool Vr2Player::volumeKey(const Common::KeyState &key) {
	const bool up = key.keycode == Common::KEYCODE_UP;

	_host->setVolume(volumeAfterKey(_host->volume(), up, key.flags, kVolumeKeyStep));
	return true;
}

uint16 Vr2Player::viewStateCount() const {
	const ObjectView *object = objectViewOfNode();

	return object ? object->viewStateCount() : 0;
}

int32 Vr2Player::getViewState(uint32 kind, uint16 &state) const {
	if (kind != kViewStateDefault && kind != kViewStateCurrent && kind != kViewStateMouseDown)
		return kErrParam;

	const ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	if (kind == kViewStateDefault)
		state = object->defaultViewState();
	else if (kind == kViewStateCurrent)
		state = object->currentViewState();
	else
		state = object->mouseDownViewState();

	return kErrNone;
}

int32 Vr2Player::setViewState(uint32 kind, uint16 state) {
	if (kind != kViewStateDefault && kind != kViewStateCurrent && kind != kViewStateMouseDown)
		return kErrParam;

	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	int32 result = kErrNone;

	if (kind == kViewStateDefault)
		result = object->setDefaultViewState(state);
	else if (kind == kViewStateCurrent)
		object->setCurrentViewState(state);
	else
		result = object->setMouseDownViewState(state);

	invalidate();
	return result;
}

int32 Vr2Player::enableFrameAnimation(bool enable) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	object->enableFrameAnimation(enable);
	invalidate();
	return kErrNone;
}

int32 Vr2Player::enableViewAnimation(bool enable) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	object->enableViewAnimation(enable);
	invalidate();
	return kErrNone;
}

bool Vr2Player::frameAnimation() const {
	const ObjectView *object = objectViewOfNode();

	return object && object->frameAnimationEnabled();
}

int32 Vr2Player::getAnimationSetting(int setting, bool &enabled) const {
	const ObjectView *object = objectViewOfNode();

	if (!object) {
		enabled = false;
		return kErrUnimplemented;
	}

	return object->getAnimationSetting(setting, enabled);
}

int32 Vr2Player::setAnimationSetting(int setting, bool enabled) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	const int32 result = object->setAnimationSetting(setting, enabled);

	// The view follows the new setting, except that a release before 4.1.2 leaves a wrong one alone.
	if (result == kErrNone || _version >= QuickTime::kVersion4_12)
		invalidate();

	return result;
}

float Vr2Player::frameRate() const {
	const ObjectView *object = objectViewOfNode();

	return object ? object->frameRate() : 0.0f;
}

float Vr2Player::viewRate() const {
	const ObjectView *object = objectViewOfNode();

	return object ? object->viewRate() : 0.0f;
}

int32 Vr2Player::setFrameRate(float rate) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	const int32 result = object->setFrameRate(rate);

	// The picture follows the rate when the frames play, or when the views play at the rate of the frames.
	bool synced = false;
	object->getAnimationSetting(kAnimationSyncViewToFrameRate, synced);

	if (object->frameAnimationEnabled() || (object->viewAnimationEnabled() && synced))
		invalidate();

	return result;
}

int32 Vr2Player::setViewRate(float rate) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	const int32 result = object->setViewRate(rate);

	if (object->viewAnimationEnabled())
		invalidate();

	return result;
}

QuickTime::TimeValue Vr2Player::viewCurrentTime() {
	ObjectView *object = objectViewOfNode();

	return object ? object->viewCurrentTime() : 0;
}

int32 Vr2Player::setViewCurrentTime(QuickTime::TimeValue time) {
	ObjectView *object = objectViewOfNode();

	if (!object)
		return kErrUnimplemented;

	const int32 result = object->setViewCurrentTime(time);
	invalidate();
	return result;
}

QuickTime::TimeValue Vr2Player::currentViewDuration() const {
	const ObjectView *object = objectViewOfNode();

	return object ? object->viewDuration() : 0;
}

} // End of namespace QuickTimeVr
