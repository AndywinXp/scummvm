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

#include "gk3/anim/g_anim.h"
#include "gk3/game/anim_blend.h"
#include "gk3/game/anim_blend_entry.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"

namespace Gk3 {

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

} // End of namespace Gk3
