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

#ifndef GK3_GAME_CAMERA_ANGLE_MGR_H
#define GK3_GAME_CAMERA_ANGLE_MGR_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"

namespace Gk3 {

class CameraAngle;
class ClassInfo;
class Notify;
class Persist;
class ReportScope;

class CameraAngleMgr {
public:
	CameraAngleMgr();
	explicit CameraAngleMgr(int dynamicCtor);
	virtual ~CameraAngleMgr();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraAngleMgr *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static CameraAngleMgr *createInstance();
	static ClassInfo *initClassInfo();

	void glideTo(const char *name, const Notify *notify, bool requireCinematics, float steps, bool remember);
	void cutTo(const char *name, bool requireCinematics, bool remember);
	void addAngle(const char *name, const CameraAngle *angle);
	void setAngle(const char *name, const CameraAngle *angle);
	CameraAngle *getAngle(const char *name);
	int32 getAngleNamesByType(Common::Array<Common::String> *outNames, int type, bool includeOutOfBounds);
	int32 getAngleCount() const;
	Common::String getAngleName(int32 index);
	void clear();

	void dump(const ReportScope *parent) const;

private:
	Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> _angles;
};

} // End of namespace Gk3

#endif // GK3_GAME_CAMERA_ANGLE_MGR_H
