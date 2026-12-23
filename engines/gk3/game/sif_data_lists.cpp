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
#include "gk3/game/noun_list.h"
#include "gk3/game/sif_data.h"

namespace Gk3 {

bool SifData::parsePositionLine(char *line) {
	PositionSpec spec;
	bool result = parsePositionSpec(line, &spec);
	if (result && !_positions.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parsePositionLine(): duplicate position %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return result;
}

bool SifData::parsePositionSpec(char *line, PositionSpec *spec) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parsePositionSpec(): error reading position, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	spec->label = text;
	spec->position.x = Vec3::huge.x;
	spec->heading = Vec3::huge.x;

	if (count <= 1)
		return !failed;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): error reading position, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "pos") == 0) {
			failed = !g_engine->parseVec3(&spec->position);
		} else if (scumm_stricmp(text, "heading") == 0) {
			failed = !g_engine->parseAngle(&spec->heading);
		} else if (scumm_stricmp(text, "camera") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec->camera = text;
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!failed) {
		if (spec->position.x == Vec3::huge.x) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): position %s positionSpec has not been set, line %d, file %s", spec->label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			spec->position = Vec3::zero;
		}

		if (spec->heading == Vec3::huge.x) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parsePositionSpec(): position %s heading has not been set, line %d, file %s", spec->label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			spec->heading = 0.0f;
		}
	}

	return !failed;
}

bool SifData::parseRegionLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseRegionLine(): error reading region, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	RegionSpec spec;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRegionLine(): error reading region, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "rect") == 0)
			failed = !g_engine->parseRect4(&spec.rect);

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseRegionLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!failed && !_regions.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseRegionLine(): duplicate region %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

bool SifData::parseTriggerLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	TriggerSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTriggerLine(): error reading trigger, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "rect") == 0) {
			failed = !g_engine->parseRect4(&spec.rect);
			stop = failed;
		} else if (scumm_stricmp(text, "noun") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (noun) {
					spec.noun = noun;
				} else {
					failed = true;
					stop = true;

					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseTriggerLine(): unknown noun %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}
			}
		} else {
			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTriggerLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!spec.noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseTriggerLine(): no noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!failed) {
		if (!_triggers.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseTriggerLine(): duplicate trigger %s found, line %d, file %s", Gk3Engine::nounToString(spec.noun).c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		_nouns->addNoun(spec.noun, "");
	}

	return !failed;
}

bool SifData::parseListenerLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	ListenerSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseListenerLine(): error reading Listener, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "dialogue") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.dialogue = text;
		} else if (scumm_stricmp(text, "talk") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.talk = text;
		} else if (scumm_stricmp(text, "listen") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.listen = text;
		} else if (scumm_stricmp(text, "enter") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.enter = text;
		} else if (scumm_stricmp(text, "exit") == 0) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				spec.exitAnim = text;
		} else if (scumm_stricmp(text, "actor") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (failed) {
				stop = true;
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (noun) {
					spec.actor = noun;
				} else {
					failed = true;
					stop = true;

					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseListenerLine(): unknown actor %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}
			}
		} else {
			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseListenerLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.dialogue.empty()) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseListenerLine(): no dialogue specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!spec.actor) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseListenerLine(): no listener specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		failed = true;
	}

	if (!failed && !_listeners.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseListenerLine(): duplicate listener %s for dialogue %s found, line %d, file %s", Gk3Engine::nounToString(spec.actor).c_str(), spec.dialogue.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

bool SifData::parseAmbientLine(char *line) {
	if (!_soundTracks.appendReportingDuplicate(Common::String(line), false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseAmbientLine(): duplicate ambient soundtrack %s found", line);

	return true;
}

bool SifData::parseActionFileLine(char *line) {
	if (!_actionFiles.insertUnique(Common::String(line)) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseActionFileLine(): duplicate action file %s found", line);

	return true;
}

bool SifData::parseInsetFileLine(char *line) {
	if (!_insetFiles.insertUnique(Common::String(line)) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseInsetFileLine(): duplicate inset file %s found", line);

	return true;
}

bool SifData::parseTransitionLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	char text[Gk3Engine::kLineTokenSize];
	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseTransitionLine(): error reading transition, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	TransitionSpec spec;

	spec.label = text;

	for (int32 i = 1; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTransitionLine(): error reading transition, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(text, "type") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec.type = text;
		} else if (scumm_stricmp(text, "target") == 0) {
			failed = !g_engine->parseNextToken(text);
			if (!failed)
				spec.target = text;
		}

		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseTransitionLine(): error reading %s, line %d, file %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!failed && !_transitions.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("SifData::parseTransitionLine(): duplicate transition %s found, line %d, file %s", spec.label.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

} // End of namespace Gk3
