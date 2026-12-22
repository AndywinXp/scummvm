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
#include "gk3/graphics/g_scene_sw.h"

namespace Gk3 {

static const uint32 kMinMemoryLimitBytes = 0x1000000;
static const uint32 kMaxMemoryLimitBytes = 209715200;

void Gk3Engine::setMemoryLimits(uint32 totalBytes, int percentSurface, int percentSceneCache) {
	uint32 total = totalBytes;

	if (totalBytes >= kMinMemoryLimitBytes) {
		if (totalBytes > 0xC800000)
			total = kMaxMemoryLimitBytes;
	} else {
		total = kMinMemoryLimitBytes;
	}

	double totalValue = (double)total;
	uint32 surfaceBytes = (uint32)(int64)((double)percentSurface * totalValue * (double)0.01f + 0.5);
	uint32 sceneCacheBytes = (uint32)(int64)((double)percentSceneCache * totalValue * (double)0.01f + 0.5);
	int32 cacheBytes = total - sceneCacheBytes - surfaceBytes;

	if (cacheBytes < 0x100000) {
		if (_softwareRenderer) {
			surfaceBytes = total / 3;
			sceneCacheBytes = total / 3;
		} else {
			surfaceBytes = total >> 1;
			sceneCacheBytes = 0;
		}

		cacheBytes = total - sceneCacheBytes - surfaceBytes;
	}

	setCacheMemoryLimit(cacheBytes);
	setSurfaceMemoryLimit(surfaceBytes);
	GSceneSW::setSurfaceCacheLimit(sceneCacheBytes);
}

} // End of namespace Gk3
