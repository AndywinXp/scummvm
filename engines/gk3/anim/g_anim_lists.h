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

#ifndef GK3_ANIM_G_ANIM_LISTS_H
#define GK3_ANIM_G_ANIM_LISTS_H

#include "common/scummsys.h"

#include "gk3/anim/g_anim_events_x.h"
#include "gk3/base/math_types.h"
#include "gk3/base/ptr_containers.h"

namespace Gk3 {

class GModelAction;

class GAnimAction : public GAnimEventsX {
public:
	GAnimAction(int32 frame, GModelAction *action, const Matrix4x3 *transform, bool absolute);
	GAnimAction(const GAnimAction *source, GAnim *anim);
	~GAnimAction() override;

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;
	void onAnimStopped(int keepNotify) override;
	void update(int32 frame) override;

	void applyInterpolated(int32 frame, float fraction);

	GModelAction *getModelAction() const { return _action; }
	const Matrix4x3 *getTransform() const { return &_transform; }
	bool isAbsolute() const { return _absolute; }
	bool hasTransform() const { return _hasTransform; }
	bool isActive() const { return _active; }

private:
	GModelAction *_action;
	Matrix4x3 _transform;
	GAnim *_anim;
	bool _absolute;
	bool _hasTransform;
	bool _active;
};

class GAnimActionList : public PtrArray {
public:
	explicit GAnimActionList(int32 growStep);
	~GAnimActionList() override;

	void deleteItem(void *item) override;
};

class GAnimEventList : public PtrArray {
public:
	explicit GAnimEventList(int32 growStep);
	~GAnimEventList() override;

	void deleteItem(void *item) override;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_LISTS_H
