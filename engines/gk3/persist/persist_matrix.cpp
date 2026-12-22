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

#include "gk3/base/matrix4x3.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

bool Persist::persistMatrix4x3(Persist *persist, const char *name, Matrix4x3 *matrix) {
	const float defaultZeroFloat = 0.0f;
	bool result = true;

	persist->beginObject(name);

	if (!persistValue(persist, "v00", &matrix->m00, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v01", &matrix->m01, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v02", &matrix->m02, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v10", &matrix->m10, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v11", &matrix->m11, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v12", &matrix->m12, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v20", &matrix->m20, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v21", &matrix->m21, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v22", &matrix->m22, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v30", &matrix->translateX, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v31", &matrix->translateY, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v32", &matrix->translateZ, &defaultZeroFloat))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
