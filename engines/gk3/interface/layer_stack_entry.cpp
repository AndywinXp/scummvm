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

#include "gk3/game/srep_rtti_base.h"
#include "gk3/interface/layer_stack_entry.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LayerStackEntry::LayerStackEntry() : layer(nullptr), saveAmbientSound(0) {
}

bool LayerStackEntry::persist(Persist *persist, const char *name) {
	const int defaultSaveAmbient = 0;
	bool result = true;

	persist->beginObject(name);

	if (!persist->persistInstanceReference("mLayer", (void **)&layer, ClassInfo::findByName("Layer")))
		result = false;

	SRepRttiBase *pauseBlock = pauseCookie.getBlock();
	if (!persist->persistInstanceReference("mPauseCookie", (void **)&pauseBlock, ClassInfo::findByName("SRepRttiBase")))
		result = false;

	pauseCookie.setBlock(pauseBlock);

	SRepRttiBase *sndPauseBlock = sndPauseCookie.getBlock();
	if (!persist->persistInstanceReference("mSndPauseCookie", (void **)&sndPauseBlock, ClassInfo::findByName("SRepRttiBase")))
		result = false;

	sndPauseCookie.setBlock(sndPauseBlock);

	if (!persist->persistBoolTextInt("mSaveAmbientSound", &saveAmbientSound, &defaultSaveAmbient))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
