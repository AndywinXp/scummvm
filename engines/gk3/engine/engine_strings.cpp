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

#include "gk3/gk3.h"

namespace Gk3 {

static const char *const kBlitFunctionNames[2] = { "None", "Add" };
static const char *const kNoneOldNames[2] = { "None", "Old" };
static const char *const kShadowTypeNames[3] = { "None", "Blobby", "Model" };
static const char *const kSceneShadeModeNames[5] = { "Hide", "WireframeNoFill", "Wireframe", "Plain", "LMaps" };
static const char *const kModelShadeModeNames[6] = { "Hide", "WireframeNoFill", "Wireframe", "Plain", "Flat", "Diffuse" };
static const char *const kSurfaceQualityNames[3] = { "Low", "Normal", "High" };

const char *Gk3Engine::blitFunctionToString(int value) {
	if (value < 0 || value >= 2) {
		warning("Gk3Engine::blitFunctionToString(): value %d out of range", value);
		return "";
	}

	return kBlitFunctionNames[value];
}

bool Gk3Engine::parseBlitFunction(const char *text, int *value) {
	for (int i = 0; i < 2; i++) {
		if (scumm_stricmp(text, kBlitFunctionNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::noneOldToString(int value) {
	if (value < 0 || value >= 2) {
		warning("Gk3Engine::noneOldToString(): value %d out of range", value);
		return "";
	}

	return kNoneOldNames[value];
}

bool Gk3Engine::parseNoneOld(const char *text, int *value) {
	for (int i = 0; i < 2; i++) {
		if (scumm_stricmp(text, kNoneOldNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::shadowTypeToString(int value) {
	if (value < 0 || value >= 3) {
		warning("Gk3Engine::shadowTypeToString(): value %d out of range", value);
		return "";
	}

	return kShadowTypeNames[value];
}

bool Gk3Engine::parseShadowType(const char *text, int *value) {
	for (int i = 0; i < 3; i++) {
		if (scumm_stricmp(text, kShadowTypeNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::sceneShadeModeToString(int value) {
	if (value < 0 || value >= 5) {
		warning("Gk3Engine::sceneShadeModeToString(): value %d out of range", value);
		return "";
	}

	return kSceneShadeModeNames[value];
}

bool Gk3Engine::parseSceneShadeMode(const char *text, int *value) {
	for (int i = 0; i < 5; i++) {
		if (scumm_stricmp(text, kSceneShadeModeNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::modelShadeModeToString(int value) {
	if (value < 0 || value >= 6) {
		warning("Gk3Engine::modelShadeModeToString(): value %d out of range", value);
		return "";
	}

	return kModelShadeModeNames[value];
}

bool Gk3Engine::parseModelShadeMode(const char *text, int *value) {
	for (int i = 0; i < 6; i++) {
		if (scumm_stricmp(text, kModelShadeModeNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::surfaceQualityToString(int value) {
	if (value < 0 || value >= 3) {
		warning("Gk3Engine::surfaceQualityToString(): value %d out of range", value);
		return "";
	}

	return kSurfaceQualityNames[value];
}

bool Gk3Engine::parseSurfaceQuality(const char *text, int *value) {
	for (int i = 0; i < 3; i++) {
		if (scumm_stricmp(text, kSurfaceQualityNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

} // End of namespace Gk3
