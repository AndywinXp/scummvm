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

#include "common/config-manager.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

static const uint32 kMinimumDetailMemory = 32 * 1024 * 1024;
static const uint32 kMediumDetailMemory = 128 * 1024 * 1024;
static const uint32 kMaximumDetailMemory = 512 * 1024 * 1024;

uint32 Gk3Engine::getTotalPhysicalMemory() {
	if (!ConfMan.hasKey("memory_detail"))
		return kMediumDetailMemory;

	Common::String level = ConfMan.get("memory_detail");

	if (level.equalsIgnoreCase("minimum"))
		return kMinimumDetailMemory;

	if (level.equalsIgnoreCase("maximum"))
		return kMaximumDetailMemory;

	if (!level.equalsIgnoreCase("medium"))
		warning("Gk3Engine::getTotalPhysicalMemory(): unknown memory detail level '%s'", level.c_str());

	return kMediumDetailMemory;
}

const char *Gk3Engine::getComputerName() {
	return "(unknown machine)";
}

const char *Gk3Engine::getUserName() {
	return "(unknown user)";
}

} // End of namespace Gk3
