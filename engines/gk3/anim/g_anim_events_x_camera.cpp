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
#include "gk3/anim/g_anim_events_x_camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXCamera::GAnimEventsXCamera(int32 frame, const char *cameraAngleName, bool glide) : GAnimEventsXDerived(frame, 0, kAnimEventXCamera), _cameraAngleName(cameraAngleName), _glide(glide) {
}

GAnimEventsXCamera::GAnimEventsXCamera(const GAnimEventsXCamera *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _cameraAngleName(source->_cameraAngleName), _glide(source->_glide) {
}

GAnimEventsX *GAnimEventsXCamera::clone(GAnim *anim) {
	return new GAnimEventsXCamera(this);
}

GAnimEventsX *GAnimEventsXCamera::parse(int32 frame, char *text) {
	if (!Gk3Engine::hasApp())
		return nullptr;

	char angleName[100];
	char glideName[20];
	char *next = Gk3Engine::getNextToken(angleName, 100, text);
	if (!next)
		return nullptr;

	if (!g_engine->getApp()->getCameraAngleMgr()->getAngle(angleName)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: camera angle '%s' does not exist.", angleName);

		return nullptr;
	}

	bool glide = false;

	if (Gk3Engine::getNextToken(glideName, 20, next))
		glide = Gk3Engine::stringsEqualIgnoreCase(glideName, "glide");

	return new GAnimEventsXCamera(frame, angleName, glide);
}

void GAnimEventsXCamera::execute(GAnim *anim) {
	Generics *generics = g_engine->getApp()->getGenerics();

	if (!_glide)
		generics->cutToCameraAngle(_cameraAngleName.c_str(), 0);
	else
		generics->glideToCameraAngle(nullptr, _cameraAngleName.c_str(), 0.0f);
}

} // End of namespace Gk3
