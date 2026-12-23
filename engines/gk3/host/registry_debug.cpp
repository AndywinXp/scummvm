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
#include "gk3/dev/debug_flag.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const char *const kSectionDebug = "Debug";

int Registry::getGEngineDebugFlags(int defaultFlags) const {
	int flags = 0;
	int count = Gk3Engine::getDebugFlagCount();
	for (int i = 0; i < count; i++) {
		int mask = Gk3Engine::flagMask(i);
		Common::String name = "GEngine " + Gk3Engine::debugFlagsToString(mask);
		if (getBool(kSectionDebug, name.c_str(), (mask & defaultFlags) != 0))
			flags |= mask;
	}

	if (getBool(kSectionDebug, "GEngine All", false))
		flags = 0xFFFF;

	return flags;
}

void Registry::loadDebugFlags() {
	DebugMgr *debugMgr = g_engine->getApp()->getDebugMgr();

	for (int i = -1; i != 33; i++) {
		bool flag = getBool(kSectionDebug, Gk3Engine::debugFlagToString(i), debugMgr->getFlag(i));
		debugMgr->setFlag(i, flag);
	}
}

} // End of namespace Gk3
