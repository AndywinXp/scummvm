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

#include "base/plugins.h"
#include "common/config-manager.h"
#include "common/file.h"
#include "common/md5.h"
#include "common/str-array.h"
#include "common/translation.h"
#include "common/util.h"
#include "zerocomico/detection.h"
#include "zerocomico/detection_tables.h"

const DebugChannelDef ZeroComicoMetaEngineDetection::debugFlagList[] = {
	{ ZeroComico::kDebugGraphics, "Graphics", "Graphics debug level" },
	{ ZeroComico::kDebugPath, "Path", "Pathfinding debug level" },
	{ ZeroComico::kDebugFilePath, "FilePath", "File path debug level" },
	{ ZeroComico::kDebugScan, "Scan", "Scan for unrecognised games" },
	{ ZeroComico::kDebugScript, "Script", "Enable debug script dump" },
	DEBUG_CHANNEL_END
};

ZeroComicoMetaEngineDetection::ZeroComicoMetaEngineDetection() : AdvancedMetaEngineDetection(
	ZeroComico::gameDescriptions, ZeroComico::zeroComicoGames) {
	static const char *const directoryGlobs[] = { "program files", "Medusa Games", "Zero Comico", "Mpx", "gameplay", nullptr };

	_directoryGlobs = directoryGlobs;
	_maxScanDepth = 6;
}

REGISTER_PLUGIN_STATIC(ZEROCOMICO_DETECTION, PLUGIN_TYPE_ENGINE_DETECTION, ZeroComicoMetaEngineDetection);
