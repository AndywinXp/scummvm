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
#include "gk3/base/vector3.h"
#include "gk3/game/sif_data.h"

namespace Gk3 {

bool SifData::isUnsetPosition(const Vec3 &position) {
	Vector3 vector(position.x, position.y, position.z);
	return vector.approxEquals(&Vec3::huge.x);
}

bool SifData::parseInspectCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	InspectCamSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseInspectCameraLine(): error reading inspect camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "model") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else if (spec.noun) {
				failed = true;
				stop = true;

				if (Gk3Engine::isDeveloperMode())
					warning("SifData::parseInspectCameraLine(): both model and noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
			} else {
				spec.spec.label = text;
				spec.model = text;
			}
		} else if (scumm_stricmp(text, "noun") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else if (!spec.model.empty()) {
				failed = true;
				stop = true;

				if (Gk3Engine::isDeveloperMode())
					warning("SifData::parseInspectCameraLine(): both model and noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (noun) {
					spec.noun = noun;
					spec.spec.label = text;
				} else {
					failed = true;
					stop = true;

					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseInspectCameraLine(): unknown noun %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}
			}
		} else if (scumm_stricmp(text, "angle") == 0) {
			failed = !g_engine->parseAngle2(&spec.spec.angle);
			stop = failed;
		} else if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec.spec.position);
			stop = failed;
		} else {
			if (scumm_stricmp(text, "FOV") == 0 && Gk3Engine::isDeveloperMode())
				warning("SifData::parseInspectCameraLine(): cannot set FOV for inspect cameras, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseInspectCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!failed) {
		if (!_inspectCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): duplicate inspect camera %s (model %s) found, line %d, file %s", spec.spec.label.c_str(), spec.model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (!_cameraLabels.appendReportingDuplicate(spec.spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseInspectCameraLine(): duplicate camera %s found, line %d, file %s", spec.spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseRoomCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	CameraSpec spec;
	bool isDefault = false;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): error reading room camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "angle") == 0) {
			failed = !g_engine->parseAngle2(&spec.angle);
		} else if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec.position);
		} else if (scumm_stricmp(text, "FOV") == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): cannot set FOV for room cameras, camera %s", spec.label.c_str());
		} else if (scumm_stricmp(text, "default") == 0) {
			isDefault = true;
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!failed) {
		if (_roomCams.size() >= 6) {
			if (!_cineCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): duplicate cinematic camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
		} else {
			if (!_roomCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
				warning("SifData::parseRoomCameraLine(): duplicate room camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			if (isDefault || _roomCams.size() == 1)
				_defaultCam = spec.label;
		}

		if (!_cameraLabels.appendReportingDuplicate(spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseRoomCameraLine(): duplicate camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseCinematicCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	CameraSpec spec;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseCinematicCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "angle") == 0)
			failed = !g_engine->parseAngle2(&spec.angle);
		else if (scumm_stricmp(text, "pos") == 0)
			failed = !g_engine->parseVec3(&spec.position);
		else if (scumm_stricmp(text, "FOV") == 0)
			failed = !g_engine->parseAngle(&spec.fov);

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseCinematicCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!failed) {
		if (!_cineCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): duplicate cinematic camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (!_cameraLabels.appendReportingDuplicate(spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseCinematicCameraLine(): duplicate camera %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseDialogueCameraLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	DialogueCamSpec spec;

	spec.spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): error reading camera, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "angle") == 0) {
			failed = !g_engine->parseAngle2(&spec.spec.angle);
		} else if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec.spec.position);
		} else if (scumm_stricmp(text, "FOV") == 0) {
			failed = !g_engine->parseAngle(&spec.spec.fov);
		} else if (scumm_stricmp(text, "show") == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): 'show' is no longer supported as parameter of dialogue cameras, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
		} else if (scumm_stricmp(text, "final") == 0) {
			spec.isFinal = true;
		} else if (scumm_stricmp(text, "initial") == 0) {
			spec.isInitial = true;
		} else if (scumm_stricmp(text, "dialogue") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec.dialogue = text;
		} else if (scumm_stricmp(text, "set") == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): 'set' is no longer supported as parameter of dialogue cameras, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseDialogueCameraLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.spec.angle.isApproxEqual(&Vec2::invalid)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): missing/invalid angle, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (isUnsetPosition(spec.spec.position)) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): missing/invalid pos, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (spec.dialogue.empty()) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): dialogue not specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!failed) {
		if (!_dlgCams.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): duplicate dialogue camera %s found, line %d, file %s", spec.spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (!_cameraLabels.appendReportingDuplicate(spec.spec.label, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseDialogueCameraLine(): duplicate cinematic camera %s found, line %d, file %s", spec.spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

} // End of namespace Gk3
