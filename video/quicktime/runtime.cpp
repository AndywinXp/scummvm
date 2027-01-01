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
#include "common/util.h"

#include "video/quicktime/api.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTime {

IniValues::IniValues() : videoOptimize(false), soundForceMono(false), soundDisableAutoRateAdjust(false), soundRateAlgorithm(0),
		vrResolution(0), vrMaxCacheRows(0), mpegSearchForHeaders(false) {
}

Runtime::~Runtime() {
	delete _api;
}

Api &Runtime::api() {
	if (!_api)
		_api = new Api(*this);

	return *_api;
}

bool Runtime::supportsDepth(Version version, uint depth) {
	static const uint kDepths[] = {1, 2, 4, 8, 15, 16, 24, 32};
	static const Version kVersions[] = {kVersion1_1, kVersion2_01, kVersion2_12, kVersion3_0, kVersion4_12, kVersion5_02};
	bool knownVersion = false;
	bool knownDepth = false;

	for (uint i = 0; i < ARRAYSIZE(kVersions); i++)
		knownVersion = knownVersion || kVersions[i] == version;

	for (uint i = 0; i < ARRAYSIZE(kDepths); i++)
		knownDepth = knownDepth || kDepths[i] == depth;

	return knownVersion && knownDepth;
}

Runtime *Runtime::create(Version version, const Options &options) {
	if (!supportsDepth(version, options.display.depth)) {
		warning("QuickTime: release %d does not work at %d bits", (int)version, (int)options.display.depth);
		return nullptr;
	}

	if (version == kVersion1_1 || version == kVersion2_01 || version == kVersion2_12)
		return QuickTimeLegacy::createRuntime(version, options);

	if (version == kVersion3_0 || version == kVersion4_12 || version == kVersion5_02)
		return QuickTimeModern::createRuntime(version, options);

	warning("QuickTime: no runtime for version %d yet", (int)version);
	return nullptr;
}

} // End of namespace QuickTime
