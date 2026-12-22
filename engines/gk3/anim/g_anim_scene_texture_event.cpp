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
#include "gk3/anim/g_anim_scene_texture_event.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

GAnimSceneTextureEvent::GAnimSceneTextureEvent(int32 frame, int scene, const char *modelName, int texture) : GAnimEventsX(frame, kAnimEventSceneTexture, 0), _scene(scene), _texture(texture) {
	Gk3Engine::copyStringTruncating(_modelName, modelName, 32, -1);
}

GAnimEventsX *GAnimSceneTextureEvent::clone(GAnim *anim) {
	return new GAnimSceneTextureEvent(_frame, _scene, _modelName, _texture);
}

void GAnimSceneTextureEvent::execute(GAnim *anim) {
	g_engine->setSceneModelTexture(_scene, _modelName, _texture);
}

void GAnimSceneTextureEvent::preload() {
	g_engine->getScene(_scene)->load();
	g_engine->getTexture(_texture)->load();
}

void GAnimSceneTextureEvent::acquire() {
	g_engine->getScene(_scene)->lock();
	g_engine->getTexture(_texture)->lock();
}

void GAnimSceneTextureEvent::release() {
	g_engine->getScene(_scene)->unlock();
	g_engine->getTexture(_texture)->unlock();
}

} // End of namespace Gk3
