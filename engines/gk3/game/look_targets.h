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

#ifndef GK3_GAME_LOOK_TARGETS_H
#define GK3_GAME_LOOK_TARGETS_H

#include "common/scummsys.h"

#include "gk3/base/math_types.h"

namespace Gk3 {

class LookTarget {
public:
	virtual ~LookTarget();

	virtual const float *getPosition();
	virtual void setNeedsUpdate();
	virtual void setPosition(const float *position);
	virtual void updatePosition();

protected:
	LookTarget();

	Vec3 _position;
	bool _needsUpdate;
	bool _continuous;
};

class ModelLookTarget : public LookTarget {
public:
	ModelLookTarget(int model, int mesh, int anchorType, const float *offsetVector);
	~ModelLookTarget() override;

	void updatePosition() override;

private:
	int _modelHandle;
	int _meshIndex;
	int _anchor;
	Vec3 _offset;
};

class MouseLookTarget : public LookTarget {
public:
	MouseLookTarget();
	~MouseLookTarget() override;

	void updatePosition() override;
};

class PlayerLookTarget : public LookTarget {
public:
	PlayerLookTarget();
	~PlayerLookTarget() override;

	void updatePosition() override;
};

class PointLookTarget : public LookTarget {
public:
	explicit PointLookTarget(const float *position);
	~PointLookTarget() override;
};

} // End of namespace Gk3

#endif // GK3_GAME_LOOK_TARGETS_H
