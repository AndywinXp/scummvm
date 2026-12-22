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

#include "gk3/gk3.h"
#include "gk3/anim/g_anim_action.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

GAnimAction::GAnimAction(int32 frame, GModelAction *action, const Matrix4x3 *transform, bool absolute) : GAnimEventsX(frame, kAnimEventAction, kAnimEventFlagUpdate), _action(action), _anim(nullptr), _absolute(absolute), _hasTransform(false), _active(false) {
	if (transform) {
		_transform = *transform;
		_hasTransform = true;
		_absolute = true;
	} else {
		_transform = Matrix4x3::identity;
	}
}

GAnimAction::GAnimAction(const GAnimAction *source, GAnim *anim) : GAnimEventsX(source->_frame, source->_category, source->_flags) {
	_action = source->_action->clone(nullptr);
	_transform = source->_transform;
	_anim = anim;
	_absolute = source->_absolute;
	_hasTransform = source->_hasTransform;
	_active = source->_active;
}

GAnimAction::~GAnimAction() {
	delete _action;
}

GAnimEventsX *GAnimAction::clone(GAnim *anim) {
	return new GAnimAction(this, anim);
}

void GAnimAction::execute(GAnim *anim) {
	_anim = anim;

	if (_hasTransform)
		_action->getModel()->setTransform(&_transform, -1);

	_active = true;
}

void GAnimAction::update(int32 frame) {
	if (frame < _frame)
		_active = false;

	if (_active)
		_active = _action->applyFrame(frame - _frame);
}

void GAnimAction::acquire() {
	_action->getModel()->lock();
}

void GAnimAction::release() {
	_action->getModel()->unlock();
}

void GAnimAction::preload() {
	g_engine->getFileMgr()->touchViewPages(_action->_frameTableView, 0, 1);
}

void GAnimAction::onAnimStopped(int keepNotify) {
	_active = false;
}

void GAnimAction::applyInterpolated(int32 frame, float fraction) {
	if (frame < _frame)
		_active = false;

	if (_active)
		_action->blendFrame(fraction);
}

} // End of namespace Gk3
