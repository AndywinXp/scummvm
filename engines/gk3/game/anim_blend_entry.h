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

#ifndef GK3_GAME_ANIM_BLEND_ENTRY_H
#define GK3_GAME_ANIM_BLEND_ENTRY_H

#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"

namespace Gk3 {

class AnimBlend;
class GMesh;
class GModel;

class AnimBlendEntry {
public:
	AnimBlendEntry();
	~AnimBlendEntry();

	void lockModel();
	void unlockModel();
	bool init(GModel *model, int32 part, AnimBlend *blend);
	void visit();
	void applyFrame(int32 frame);

	int32 getPart() const { return _part; }
	GMesh *getMesh() const { return _mesh; }

private:
	int32 _part;
	GMesh *_mesh;
	Matrix4x3 *_frameTransforms;
	Matrix4x3 _baseTransform;
	bool _locked;
	bool _reloadBase;
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_BLEND_ENTRY_H
