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
#include "gk3/anim/g_anim_model_texture_event.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

GAnimModelTextureEvent::GAnimModelTextureEvent(int32 frame, int model, int mesh, int group, int texture) : GAnimEventsX(frame, kAnimEventModelTexture, 0), _model(model), _mesh(mesh), _group(group), _texture(texture) {
}

GAnimEventsX *GAnimModelTextureEvent::clone(GAnim *anim) {
	return new GAnimModelTextureEvent(_frame, _model, _mesh, _group, _texture);
}

void GAnimModelTextureEvent::execute(GAnim *anim) {
	g_engine->setModelGroupTexture(_model, _mesh, _group, _texture);
}

void GAnimModelTextureEvent::preload() {
	g_engine->getModel(_model)->load();
	g_engine->getTexture(_texture)->load();
}

void GAnimModelTextureEvent::acquire() {
	g_engine->getModel(_model)->lock();
	g_engine->getTexture(_texture)->lock();
}

void GAnimModelTextureEvent::release() {
	g_engine->getModel(_model)->unlock();
	g_engine->getTexture(_texture)->unlock();
}

GModel *GAnimModelTextureEvent::getModel() {
	return g_engine->getModel(_model);
}

} // End of namespace Gk3
