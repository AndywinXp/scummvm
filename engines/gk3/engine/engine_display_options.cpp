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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

static const int32 kResolutionWidths[6] = { 512, 640, 800, 1024, 1280, 1600 };
static const int32 kResolutionHeights[6] = { 384, 480, 600, 768, 1024, 1200 };
static const char *const kRasterizerTypeNames[7] = { "detect", "software", "hardware", "secondary", "rgb", "reference", "guid" };

Point Gk3Engine::resolveStartupResolution(bool hasWidth, int32 width, bool hasHeight, int32 height) {
	int32 resolvedWidth = width;
	int32 resolvedHeight = height;

	if (hasWidth != hasHeight) {
		if (!hasWidth) {
			int32 index = 0;

			while (index < 6 && height != kResolutionHeights[index])
				index++;

			if (index < 6)
				resolvedWidth = kResolutionWidths[index];
			else
				resolvedWidth = (int32)(int64)((double)kResolutionWidths[0] / (double)kResolutionHeights[0] * (double)height);
		} else {
			int32 index = 0;

			while (index < 6 && width != kResolutionWidths[index])
				index++;

			if (index < 6)
				resolvedHeight = kResolutionHeights[index];
			else
				resolvedHeight = (int32)(int64)((double)kResolutionHeights[0] / (double)kResolutionWidths[0] * (double)width);
		}
	}

	if (!resolvedWidth || !resolvedHeight) {
		resolvedWidth = 640;
		resolvedHeight = 480;
	}

	return Point(resolvedWidth, resolvedHeight);
}

bool Gk3Engine::parseRasterizerName(const char *name, int *type) {
	for (int32 i = 0; i < 7; i++) {
		if (scumm_stricmp(kRasterizerTypeNames[i], name) == 0) {
			*type = i;
			return true;
		}
	}

	if (scumm_stricmp("primary", name) == 0) {
		*type = 2;
		return true;
	}

	return false;
}

Common::String Gk3Engine::getRasterizerTypeName(int type) {
	if (type < 0 || type >= 7) {
		warning("Gk3Engine::getRasterizerTypeName(): type %d out of range", type);
		return "";
	}

	return kRasterizerTypeNames[type];
}

} // End of namespace Gk3
