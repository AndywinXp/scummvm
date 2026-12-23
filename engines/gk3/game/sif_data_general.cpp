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
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/game/sif_data.h"

namespace Gk3 {

bool SifData::parseGeneralLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = false;
	char label[Gk3Engine::kLineTokenSize];

	if (overflow)
		return false;

	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), label)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseGeneralLine(): unable to read label in [GENERAL], line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	if (scumm_strnicmp(label, "netpath", 7) == 0) {
		if (g_engine->parseNextToken(label)) {
			if (!_netPath.empty())
				_netPath += ";";

			_netPath += label;
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "frontclip", 8) == 0) {
		failed = !g_engine->parseFloat(&_frontClip);
	} else if (scumm_strnicmp(label, "backclip", 8) == 0) {
		failed = !g_engine->parseFloat(&_backClip);
	} else if (scumm_strnicmp(label, "scene", 5) == 0) {
		if (g_engine->parseNextToken(label))
			_sceneModel = label;
		else
			failed = true;
	} else if (scumm_strnicmp(label, "custom", 7) == 0) {
		if (g_engine->parseNextToken(label)) {
			if (scumm_stricmp(label, "CoordinateDevice") == 0) {
				_sceneType = 4;
			} else if (scumm_stricmp(label, "Circle") == 0) {
				_sceneType = 3;
			} else if (scumm_stricmp(label, "Chess") == 0) {
				_sceneType = 2;
			} else if (scumm_stricmp(label, "Laser") == 0) {
				_sceneType = 7;
			} else if (scumm_stricmp(label, "Bridge") == 0) {
				_sceneType = 1;
			} else if (scumm_stricmp(label, "Angels") == 0) {
				_sceneType = 8;
			} else if (scumm_stricmp(label, "Holy") == 0) {
				_sceneType = 9;
			} else if (scumm_stricmp(label, "Langolier") == 0) {
				_sceneType = 10;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("SifData::parseGeneralLine(): unknown custom scene type: %s", label);

				_sceneType = 0;
				failed = true;
			}
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "floor", 5) == 0) {
		if (g_engine->parseNextToken(label))
			_floorName = label;
		else
			failed = true;
	} else if (scumm_strnicmp(label, "boundary", 8) == 0) {
		if (g_engine->parseNextToken(label)) {
			_boundary.name = label;

			for (int32 i = 1; i < count; i++) {
				if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label)) {
					failed = true;
					break;
				}

				Vec2 *target = nullptr;

				if (scumm_stricmp(label, "size") == 0)
					target = &_boundary.size;
				else if (scumm_stricmp(label, "offset") == 0)
					target = &_boundary.offset;

				if (target)
					failed = !g_engine->parseVec2(target) || failed;
			}
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "cameraBounds", 12) == 0) {
		if (g_engine->parseNextToken(label)) {
			_camBounds.names.push_back(label);

			bool isDynamic = false;

			if (count > 1 && g_engine->parseFirstToken(g_engine->getLineToken(1), label))
				isDynamic = scumm_stricmp(label, "dynamic") != 0;

			_camBounds.isDynamics.push_back(isDynamic);
		} else {
			failed = true;
		}
	} else if (scumm_strnicmp(label, "globalLight", 11) == 0) {
		for (int32 i = 1; i < count; i++) {
			if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label))
				break;

			Vec3 ambient;
			Vec3 *target = nullptr;

			if (scumm_stricmp(label, "pos") == 0 || scumm_stricmp(label, "position") == 0)
				target = &_globalLight.pos;
			else if (scumm_stricmp(label, "ambient") == 0)
				target = &ambient;

			if (!target) {
				failed = true;
				continue;
			}

			failed = !g_engine->parseVec3(target) || failed;
		}
	} else if (scumm_strnicmp(label, "camera", 6) == 0) {
		for (int32 i = 1; i < count; i++) {
			if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label))
				break;

			failed = scumm_stricmp(label, "fov") != 0 || !g_engine->parseAngle(&_defaultFov) || failed;
		}
	} else if (scumm_strnicmp(label, "skybox", 6) == 0) {
		for (int32 i = 1; i < count; i++) {
			if (!g_engine->parseFirstToken(g_engine->getLineToken(i), label)) {
				failed = true;
				break;
			}

			int32 face = -1;

			if (scumm_stricmp(label, "left") == 0)
				face = 0;
			else if (scumm_stricmp(label, "right") == 0)
				face = 1;
			else if (scumm_stricmp(label, "front") == 0)
				face = 2;
			else if (scumm_stricmp(label, "back") == 0)
				face = 3;
			else if (scumm_stricmp(label, "up") == 0)
				face = 4;
			else if (scumm_stricmp(label, "down") == 0)
				face = 5;

			if (face < 0 || !g_engine->parseNextToken(label)) {
				failed = true;
				continue;
			}

			_skyNames[face] = label;
			_useSkybox = true;
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("SifData::parseGeneralLine(): error - don't know what '%s' is, line %d, file %s", label, g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (failed && Gk3Engine::isDeveloperMode())
		warning("SifData::parseGeneralLine(): error reading %s, line %d, file %s", label, g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

} // End of namespace Gk3
