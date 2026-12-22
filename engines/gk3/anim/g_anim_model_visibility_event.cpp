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
#include "gk3/anim/g_anim_model_visibility_event.h"
#include "gk3/graphics/g_model.h"

namespace Gk3 {

GAnimModelVisibilityEvent::GAnimModelVisibilityEvent(int32 frame, int model, int mesh, int group, bool visible) : GAnimEventsX(frame, kAnimEventModelVisibility, 0), _model(model), _mesh(mesh), _group(group), _visible(visible) {
}

GAnimEventsX *GAnimModelVisibilityEvent::clone(GAnim *anim) {
	return new GAnimModelVisibilityEvent(_frame, _model, _mesh, _group, _visible);
}

void GAnimModelVisibilityEvent::execute(GAnim *anim) {
	if (_mesh == -1)
		g_engine->setModelVisible(_model, _visible);
	else if (_group == -1)
		g_engine->setMeshVisible(_model, _mesh, _visible);
	else
		g_engine->setMeshGroupVisible(_model, _mesh, _group, _visible);
}

void GAnimModelVisibilityEvent::preload() {
	g_engine->getModel(_model)->load();
}

void GAnimModelVisibilityEvent::acquire() {
	g_engine->getModel(_model)->lock();
}

void GAnimModelVisibilityEvent::release() {
	g_engine->getModel(_model)->unlock();
}

GModel *GAnimModelVisibilityEvent::getModel() {
	return g_engine->getModel(_model);
}

} // End of namespace Gk3
