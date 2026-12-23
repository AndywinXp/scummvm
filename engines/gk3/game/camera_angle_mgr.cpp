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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

typedef Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> CameraAngleMap;

CameraAngleMgr::CameraAngleMgr() {
}

CameraAngleMgr::CameraAngleMgr(int dynamicCtor) {
}

CameraAngleMgr::~CameraAngleMgr() {
	clear();
}

CameraAngleMgr *CameraAngleMgr::createInstance() {
	return new CameraAngleMgr(0);
}

void CameraAngleMgr::serializeFieldsCallback(CameraAngleMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraAngleMgr::serializeFields(Persist *persist, int version) {
	persist->persistMapStringCameraAngle("mAngles", &_angles, 1);
}

void CameraAngleMgr::glideTo(const char *name, const Notify *notify, bool requireCinematics, float steps, bool remember) {
	CameraAngle *angle = getAngle(name);
	if (angle)
		g_engine->getApp()->getCamera()->glideTo(angle, notify, requireCinematics, steps, remember);
	else if (Gk3Engine::isDeveloperMode())
		warning("CameraAngleMgr::glideTo(): camera angle '%s' does not exist", name);
}

void CameraAngleMgr::cutTo(const char *name, bool requireCinematics, bool remember) {
	CameraAngle *angle = getAngle(name);
	if (angle)
		g_engine->getApp()->getCamera()->cutTo(angle, requireCinematics, remember);
	else if (Gk3Engine::isDeveloperMode())
		warning("CameraAngleMgr::cutTo(): camera angle '%s' does not exist", name);
}

void CameraAngleMgr::addAngle(const char *name, const CameraAngle *angle) {
	if (getAngle(name) && Gk3Engine::isDeveloperMode())
		warning("CameraAngleMgr::addAngle(): attempt to insert duplicate camera angle %s", name);

	setAngle(name, angle);
}

void CameraAngleMgr::setAngle(const char *name, const CameraAngle *angle) {
	CameraAngle *copy = new CameraAngle();

	copy->copySpecFrom(angle);

	CameraAngleMap::iterator found = _angles.find(name);
	if (found == _angles.end()) {
		_angles[name] = copy;
	} else {
		delete found->second;
		found->second = copy;
	}
}

CameraAngle *CameraAngleMgr::getAngle(const char *name) {
	CameraAngleMap::iterator found = _angles.find(name);
	if (found == _angles.end())
		return nullptr;

	return found->second;
}

int32 CameraAngleMgr::getAngleNamesByType(Common::Array<Common::String> *outNames, int type, bool includeOutOfBounds) {
	int32 count = 0;

	for (CameraAngleMap::iterator it = _angles.begin(); it != _angles.end(); ++it) {
		if (type != -1 && it->second->spec.type != type)
			continue;

		Vec3 position;
		it->second->spec.getPosition(&position.x);

		bool inBounds = g_engine->getApp()->getCamera()->isPathInBounds(&position.x);
		if (!inBounds && !includeOutOfBounds) {
			if (Gk3Engine::isDeveloperMode())
				warning("CameraAngleMgr::getAngleNamesByType(): camera ('%s') outside bounds", it->first.c_str());
		} else {
			outNames->push_back(it->first);
			count++;

			if (!inBounds && Gk3Engine::isDeveloperMode())
				warning("CameraAngleMgr::getAngleNamesByType(): camera ('%s') outside bounds", it->first.c_str());
		}
	}

	return count;
}

int32 CameraAngleMgr::getAngleCount() const {
	return _angles.size();
}

Common::String CameraAngleMgr::getAngleName(int32 index) {
	if (index < 0 || index >= (int32)_angles.size()) {
		warning("CameraAngleMgr::getAngleName(): index %d out of range", index);
		return Common::String();
	}

	CameraAngleMap::iterator it = _angles.begin();

	for (int32 i = 0; i < index; i++)
		++it;

	return it->first;
}

void CameraAngleMgr::clear() {
	for (CameraAngleMap::iterator it = _angles.begin(); it != _angles.end(); ++it)
		delete it->second;

	_angles.clear();
}

} // End of namespace Gk3
