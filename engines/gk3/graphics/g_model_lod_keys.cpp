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

#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"

namespace Gk3 {

void GMesh::buildLodKeys(float error, int32 levels) {
	Matrix4x3 modelTransform;

	_owner->getTransform(&modelTransform, -1);

	Matrix4x3 combined = _matrix;

	combined.multiply(&modelTransform);

	for (int32 i = 0; i < _groupCount; i++)
		_groups[i]->buildLodKeys(error, levels, &combined);
}

void GModel::buildLodKeys(float distance, int32 count) {
	touch();

	for (int32 i = 0; i < _meshCount; i++)
		_meshes[i]->buildLodKeys(distance, count);
}

} // End of namespace Gk3
