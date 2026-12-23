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

static const float kFullColorScale = 0.001953125f;

bool SifData::parseActorLine(char *line) {
	ActorSpec spec;
	bool result = parseActorSpec(line, &spec);
	if (result) {
		if (spec.ego) {
			_ego = spec;
		} else if (!_actors.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode()) {
			warning("SifData::parseActorLine(): duplicate actor %s found, line %d, file %s", spec.model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
		}

		_nouns->addNoun(spec.noun, spec.model.c_str());
	}

	return result;
}

bool SifData::parseActorSpec(char *line, ActorSpec *spec) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = false;
	char key[Gk3Engine::kLineTokenSize];
	char value[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool ok = true;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), key)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseActorSpec(): error reading actor, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(key, "model") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->model = value;
		} else if (scumm_stricmp(key, "noun") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				int noun = Gk3Engine::parseNoun(value);
				if (noun) {
					spec->noun = noun;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseActorSpec(): unknown noun %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "pos") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->posLabel = value;
		} else if (scumm_stricmp(key, "idle") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->idleAnim = value;
		} else if (scumm_stricmp(key, "talk") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->talkAnim = value;
		} else if (scumm_stricmp(key, "listen") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->listenAnim = value;
		} else if (scumm_stricmp(key, "ego") == 0) {
			spec->ego = true;
		} else if (scumm_stricmp(key, "initAnim") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->initAnim = value;
		} else if (scumm_stricmp(key, "hidden") == 0) {
			spec->hidden = true;
		} else if (scumm_stricmp(key, "fullLighting") == 0) {
			spec->fixedLight = true;
			spec->fullLight.x = Vec3::one.x * 0.5f;
			spec->fullLight.y = Vec3::one.y * 0.5f;
			spec->fullLight.z = Vec3::one.z * 0.5f;
			spec->ambientRange = 0.0f;
			spec->swAmbientRange = 0.0f;
		} else if (scumm_stricmp(key, "fullColor") == 0) {
			ok = g_engine->parseVec3(&spec->fullLight);
			if (ok) {
				spec->fixedLight = true;
				spec->fullLight.x = spec->fullLight.x * kFullColorScale;
				spec->fullLight.y = spec->fullLight.y * kFullColorScale;
				spec->fullLight.z = spec->fullLight.z * kFullColorScale;
			}
		} else if (scumm_stricmp(key, "shadow") == 0) {
			spec->shadow = true;
		} else if (scumm_stricmp(key, "shadowtex") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				spec->shadow = true;
				spec->shadowTexture = value;
			}
		} else if (scumm_stricmp(key, "noShadow") == 0) {
			spec->shadow = false;
		} else if (scumm_stricmp(key, "ambientRange") == 0) {
			float range = 0.0f;

			ok = g_engine->parseFloat(&range);
			if (ok) {
				spec->ambientRange = range;
				spec->swAmbientRange = range;
			}
		} else if (scumm_stricmp(key, "hwAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->ambientRange);
		} else if (scumm_stricmp(key, "swAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->swAmbientRange);
		} else {
			ok = false;
		}

		if (!ok) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseActorSpec(): error reading %s, line %d, file %s", key, g_engine->getLineNumber(), g_engine->getLineFileName());
		}
	}

	if (spec->model.empty()) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseActorSpec(): no model specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!spec->noun) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseActorSpec(): no noun specified, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseModelLine(char *line) {
	ModelSpec spec;
	bool result = parseModelSpec(line, &spec);
	if (result) {
		if (!_models.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
			warning("SifData::parseModelLine(): duplicate model %s found, line %d, file %s", spec.model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

		if (spec.noun)
			_nouns->addNoun(spec.noun, spec.model.c_str(), spec.verb);
	}

	return result;
}

bool SifData::parseModelSpec(char *line, ModelSpec *spec) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = false;
	char key[Gk3Engine::kLineTokenSize];
	char value[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		bool ok = true;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), key)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseModelSpec(): error reading model, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(key, "model") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->model = value;
		} else if (scumm_stricmp(key, "noun") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				int noun = Gk3Engine::parseNoun(value);
				if (noun) {
					spec->noun = noun;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseModelSpec(): unknown noun %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "verb") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				int verb = 0;

				Gk3Engine::stringToVerb(value, &verb);
				if (verb) {
					spec->verb = verb;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseModelSpec(): unknown verb %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "type") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				if (scumm_stricmp(value, "scene") == 0) {
					spec->type = 4;
				} else if (scumm_stricmp(value, "prop") == 0) {
					spec->type = 2;
				} else if (scumm_stricmp(value, "gasprop") == 0) {
					spec->type = 3;
				} else if (scumm_stricmp(value, "hittest") == 0) {
					spec->type = 5;
				} else if (scumm_stricmp(value, "noclick") == 0) {
					spec->type = 6;
				} else {
					if (Gk3Engine::isDeveloperMode())
						warning("SifData::parseModelSpec(): unknown type %s, line %d, file %s", value, g_engine->getLineNumber(), g_engine->getLineFileName());

					ok = false;
				}
			}
		} else if (scumm_stricmp(key, "initAnim") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->initAnim = value;
		} else if (scumm_stricmp(key, "hidden") == 0) {
			spec->hidden = true;
		} else if (scumm_stricmp(key, "fullLighting") == 0) {
			spec->fixedLight = true;
			spec->fullLight.x = Vec3::one.x * 0.5f;
			spec->fullLight.y = Vec3::one.y * 0.5f;
			spec->fullLight.z = Vec3::one.z * 0.5f;
			spec->ambientRange = 0.0f;
			spec->swAmbientRange = 0.0f;
		} else if (scumm_stricmp(key, "fullColor") == 0) {
			ok = g_engine->parseVec3(&spec->fullLight);
			if (ok) {
				spec->fixedLight = true;
				spec->fullLight.x = spec->fullLight.x * kFullColorScale;
				spec->fullLight.y = spec->fullLight.y * kFullColorScale;
				spec->fullLight.z = spec->fullLight.z * kFullColorScale;
			}
		} else if (scumm_stricmp(key, "shadow") == 0) {
			spec->shadow = true;
		} else if (scumm_stricmp(key, "noShadow") == 0) {
			spec->shadow = false;
		} else if (scumm_stricmp(key, "shadowtex") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok) {
				spec->shadow = true;
				spec->shadowTexture = value;
			}
		} else if (scumm_stricmp(key, "gas") == 0) {
			ok = g_engine->parseNextToken(value);
			if (ok)
				spec->gasFile = value;
		} else if (scumm_stricmp(key, "ambientRange") == 0) {
			float range = 0.0f;

			ok = g_engine->parseFloat(&range);
			if (ok) {
				spec->ambientRange = range;
				spec->swAmbientRange = range;
			}
		} else if (scumm_stricmp(key, "hwAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->ambientRange);
		} else if (scumm_stricmp(key, "swAmbientRange") == 0) {
			ok = g_engine->parseFloat(&spec->swAmbientRange);
		} else {
			ok = false;
		}

		if (!ok) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseModelSpec(): error reading %s, line %d, file %s", key, g_engine->getLineNumber(), g_engine->getLineFileName());
		}
	}

	if (spec->fixedLight && (spec->type == 4 || spec->type == 5 || spec->type == 6)) {
		spec->fixedLight = false;

		if (Gk3Engine::isDeveloperMode())
			warning("SifData::parseModelSpec(): scene model %s cannot use fixed lighting, line %d, file %s", spec->model.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool SifData::parseGroupLine(char *line) {
	bool overflow = false;
	int32 count = splitLineTokens(line, &overflow);
	bool failed = true;
	ModelGroup group;
	char key[Gk3Engine::kLineTokenSize];

	for (int32 i = 0; i < count; i++) {
		if (!g_engine->parseFirstToken(g_engine->getLineToken(i), key)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseGroupLine(): error reading group, line %d, file %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (scumm_stricmp(key, "label") != 0) {
			bool duplicate = false;

			for (uint32 j = 0; j < group.modelNames.size(); j++) {
				if (group.modelNames[j].compareToIgnoreCase(key) == 0) {
					duplicate = true;
					break;
				}
			}

			group.modelNames.push_back(key);

			if (duplicate && Gk3Engine::isDeveloperMode())
				warning("SifData::parseGroupLine(): duplicate model '%s' found in group '%s', line %d, file %s", key, group.name.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		failed = !g_engine->parseNextToken(key);
		if (failed) {
			if (Gk3Engine::isDeveloperMode())
				warning("SifData::parseGroupLine(): error reading '%s', line %d, file %s", key, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}

		group.name = key;
	}

	if (!failed) {
		Common::Pair<Common::String, ModelGroup> entry(group.name, group);
		if (!_groups.insert(entry).second && Gk3Engine::isDeveloperMode())
			warning("SifData::parseGroupLine(): duplicate model group '%s' found, line %d, file %s", group.name.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return failed;
}

} // End of namespace Gk3
