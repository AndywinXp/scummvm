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

#include "video/quicktime/runtime.h"

#include "common/textconsole.h"

#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTime {

IniValues::IniValues() : videoOptimize(false), soundForceMono(false), soundDisableAutoRateAdjust(false), soundRateAlgorithm(0),
		vrResolution(0), vrMaxCacheRows(0), mpegSearchForHeaders(false) {
}

Runtime *Runtime::create(Version version, const Options &options) {
	if (version == kVersion1_1 || version == kVersion2_01 || version == kVersion2_12)
		return QuickTimeLegacy::createRuntime(version, options);

	if (version == kVersion3_0 || version == kVersion4_12 || version == kVersion5_02)
		return QuickTimeModern::createRuntime(version, options);

	warning("QuickTime: no runtime for version %d yet", (int)version);
	return nullptr;
}

} // End of namespace QuickTime
