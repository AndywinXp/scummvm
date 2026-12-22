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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sheep/background_sheep.h"

namespace Gk3 {

BackgroundSheep::BackgroundSheep() : _layer(nullptr) {
}

BackgroundSheep::BackgroundSheep(const Common::String &sheepName, const Common::String &functionName, Layer *layer) : _sheepName(sheepName), _functionName(functionName), _layer(layer) {
}

bool BackgroundSheep::persist(Persist *archive, const char *name) {
	archive->beginObject(name);

	bool result = Persist::persistString(archive, "mSheepName", &_sheepName);

	if (!Persist::persistString(archive, "mFunctionName", &_functionName))
		result = false;

	if (!archive->persistInstanceReference("mLayer", (void **)&_layer, ClassInfo::findByName("Layer")))
		result = false;

	archive->endObject();
	return result;
}

} // End of namespace Gk3
