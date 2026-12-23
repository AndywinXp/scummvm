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
#include "gk3/base/rect.h"
#include "gk3/game/actor_face_forehead.h"

namespace Gk3 {

ActorFaceForehead::ActorFaceForehead(int16 type, int flags) : ActorFaceComponent(type, flags), _defaultSpriteHandle(0) {
}

ActorFaceForehead::~ActorFaceForehead() {
}

bool ActorFaceForehead::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (!ActorFaceComponent::attach(owner, faceData))
		return false;

	if (owner && (faceData->forehead.foreheadOffset.x != 0 || faceData->forehead.foreheadOffset.y != 0)) {
		const FaceForeheadData *forehead = &getFaceDataRef()->forehead;

		_defaultSpriteHandle = g_engine->getSprite(forehead->foreheadName.c_str(), 0, 1);

		const Point *size = g_engine->getSpriteSize(_defaultSpriteHandle);
		Rect rect(forehead->foreheadOffset.x, forehead->foreheadOffset.y, forehead->foreheadOffset.x + size->x, forehead->foreheadOffset.y + size->y);

		setRect(&rect);
		setSpriteHandle(_defaultSpriteHandle);
	}

	return true;
}

void ActorFaceForehead::setTexture(int id, const char *name, const BlitFx *colorKey) {
	setSpriteHandle(g_engine->getSprite(name, 0, 1));
	setColorKey(colorKey);
}

void ActorFaceForehead::resetTexture(int id) {
	setSpriteHandle(_defaultSpriteHandle);
	clearColorKey();
}

} // End of namespace Gk3
