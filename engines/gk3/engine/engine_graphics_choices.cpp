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

#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/graphics/display_config.h"
#include "gk3/host/registry.h"

namespace Gk3 {

struct RasterizerChoiceEntry {
	const char *name;
	int rendererType;
};

static const RasterizerChoiceEntry kRasterizerChoices[] = {
	{ "ScummVM", 1 }
};

static const int32 kResolutionWidths[3] = { 640, 800, 1024 };
static const int32 kResolutionHeights[3] = { 480, 600, 768 };
static const int32 kFrameBufferMegabytes = 16;

int32 Gk3Engine::getRasterizerChoiceCount() const {
	return (int32)ARRAYSIZE(kRasterizerChoices);
}

Common::String Gk3Engine::getRasterizerChoiceName(int32 index) const {
	if (index < 0 || index >= getRasterizerChoiceCount()) {
		warning("Gk3Engine::getRasterizerChoiceName(): index %d out of range", index);
		return Common::String();
	}

	return kRasterizerChoices[index].name;
}

int32 Gk3Engine::getRasterizerChoiceIndex() const {
	return 0;
}

void Gk3Engine::selectRasterizerChoice(int32 index) {
	if (index < 0 || index >= getRasterizerChoiceCount()) {
		warning("Gk3Engine::selectRasterizerChoice(): index %d out of range", index);
		return;
	}

	DisplayConfig config = getRegistry()->getDisplayConfig();
	Point size(0, 0);

	for (int i = 0; i < getResolutionCount(); i++) {
		if (kResolutionWidths[i] == getScreenWidth()) {
			size = getResolution(i);
			break;
		}
	}

	getRegistry()->setDisplayConfig(kRasterizerChoices[index].rendererType, size.x, size.y, config.fullScreen);
	postRestartMessage();
}

int32 Gk3Engine::getResolutionCount() const {
	return (int32)ARRAYSIZE(kResolutionWidths);
}

Point Gk3Engine::getResolution(int32 index) const {
	if (index < 0 || index >= getResolutionCount()) {
		warning("Gk3Engine::getResolution(): index %d out of range", index);
		return Point(0, 0);
	}

	return Point(kResolutionWidths[index], kResolutionHeights[index]);
}

void Gk3Engine::selectResolution(int32 width, int32 height) {
	DisplayConfig config = getRegistry()->getDisplayConfig();

	getRegistry()->setDisplayConfig(config.rendererType, width, height, config.fullScreen);
	postRestartMessage();
}

int32 Gk3Engine::getFrameBufferMegabytes() const {
	return kFrameBufferMegabytes;
}

} // End of namespace Gk3
