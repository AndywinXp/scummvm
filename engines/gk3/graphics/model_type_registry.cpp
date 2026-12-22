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

#include "gk3/graphics/g_model.h"
#include "gk3/graphics/model_type_registry.h"

namespace Gk3 {

ModelTypeRegistry::ModelTypeRegistry() : hasDefaultType(false), defaultType(-1) {
}

GModel *ModelTypeRegistry::create(const char *name, int type, int persistConstructor) {
	int wantedType = type;

	if (type == -1) {
		if (!hasDefaultType)
			return new GModel(name, -1);

		wantedType = defaultType;
	}

	for (uint32 i = 0; i < creators.size(); i++) {
		if (creators[i].type == wantedType) {
			GModel *model = creators[i].create(name, wantedType, persistConstructor != 0);

			if (model)
				return model;

			break;
		}
	}

	return new GModel(name, -1);
}

} // End of namespace Gk3
