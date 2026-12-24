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
#include "gk3/graphics/surface_processors.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"

namespace Gk3 {

bool Persist::persistApproachText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::approachTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToApproachType(text.c_str(), value)) {
				warning("Persist::persistApproachText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistCaseText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getCaseName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseCaseName(text.c_str(), value)) {
				warning("Persist::persistCaseText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistNounText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::nounToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToNoun(text.c_str(), value)) {
				warning("Persist::persistNounText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistVerbText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::verbToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToVerb(text.c_str(), value)) {
				warning("Persist::persistVerbText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistModelRefText(const char *name, void **value, void *const *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::modelToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::modelFromString(text.c_str(), value)) {
				warning("Persist::persistModelRefText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistAnimRefText(const char *name, void **value, void *const *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::animToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::animFromString(text.c_str(), value)) {
				warning("Persist::persistAnimRefText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistAnimHandle(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::animHandleToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::animHandleFromString(text.c_str(), value)) {
				warning("Persist::persistAnimHandle(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistAnimHandleVector(const char *name, Common::Array<int> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	const int defaultAnimRef = 0;
	int32 count = (int32)vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);
	if (count < 0) {
		warning("Persist::persistAnimHandleVector(): negative count %d", count);
		count = 0;
	}

	vector->resize(count, 0);

	bool elementsResult = true;

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);

		if (!persistAnimHandle(key.c_str(), &(*vector)[index], &defaultAnimRef))
			elementsResult = false;
	}

	if (!elementsResult)
		result = false;

	return result;
}

bool Persist::persistSpriteHandle(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::spriteHandleToName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::spriteHandleFromName(text.c_str(), value)) {
				warning("Persist::persistSpriteHandle(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistSceneHandle(const char *name, uint32 *value, const uint32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::sceneHandleToName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::sceneHandleFromName(text.c_str(), value)) {
				warning("Persist::persistSceneHandle(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistModelHandle(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::modelHandleToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::modelHandleFromString(text.c_str(), value)) {
				warning("Persist::persistModelHandle(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistCameraAngleType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::cameraAngleTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToCameraAngleType(text.c_str(), value)) {
				warning("Persist::persistCameraAngleType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistSwingText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::swingTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToSwingType(text.c_str(), value)) {
				warning("Persist::persistSwingText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistGabeStateText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::gabeCircleStateToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToGabeCircleState(text.c_str(), value)) {
				warning("Persist::persistGabeStateText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistItemText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getInvItemName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::findInvItemByName(text.c_str(), value)) {
				warning("Persist::persistItemText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistCenterMethod(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::centerMethodToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToCenterMethod(text.c_str(), value)) {
				warning("Persist::persistCenterMethod(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistCycleModeText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::cycleModeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseCycleMode(text.c_str(), value)) {
				warning("Persist::persistCycleModeText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistDebugFlagText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::debugFlagToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseDebugFlag(text.c_str(), value)) {
				warning("Persist::persistDebugFlagText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTimeBlockText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::timeblockToCode(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseTimeblockCode(text.c_str(), value)) {
				warning("Persist::persistTimeBlockText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistInventoryStatusText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::inventoryStatusToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToInventoryStatus(text.c_str(), value)) {
				warning("Persist::persistInventoryStatusText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistIntVariableText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getIntVarName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::findIntVarByName(text.c_str(), value)) {
				warning("Persist::persistIntVariableText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistActorText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getActorName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::findActorByName(text.c_str(), value)) {
				warning("Persist::persistActorText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistChannelDisableFlagsText(const char *name, uint32 *value, const uint32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::channelDisableFlagsToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToChannelDisableFlags(text.c_str(), value)) {
				warning("Persist::persistChannelDisableFlagsText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistGameStateTypeText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::gameStateTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToGameStateType(text.c_str(), value)) {
				warning("Persist::persistGameStateTypeText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistLayerTypeText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::layerTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToLayerType(text.c_str(), value)) {
				warning("Persist::persistLayerTypeText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistBoolTextInt(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::boolToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToBool(text.c_str(), value)) {
				warning("Persist::persistBoolTextInt(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistInsetType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::insetTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToInsetType(text.c_str(), value)) {
				warning("Persist::persistInsetType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistModelObjectType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::modelObjectTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToModelObjectType(text.c_str(), value)) {
				warning("Persist::persistModelObjectType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistSpecType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getSpecTypeName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::findSpecTypeByName(text.c_str(), value)) {
				warning("Persist::persistSpecType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistUIKeyType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::uIKeyTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToUIKeyType(text.c_str(), value)) {
				warning("Persist::persistUIKeyType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistReportAction(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::reportActionToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseReportAction(text.c_str(), value)) {
				warning("Persist::persistReportAction(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistReportOutput(const char *name, uint32 *value, const uint32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::reportOutputToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseReportOutput(text.c_str(), value)) {
				warning("Persist::persistReportOutput(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistReportContent(const char *name, uint32 *value, const uint32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::reportContentToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseReportContent(text.c_str(), value)) {
				warning("Persist::persistReportContent(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistScoreName(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getScoreName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::lookupScoreName(text.c_str(), value)) {
				warning("Persist::persistScoreName(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistSceneType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::sceneTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::stringToSceneType(text.c_str(), value)) {
				warning("Persist::persistSceneType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistShadowType(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::shadowTypeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseShadowType(text.c_str(), value)) {
				warning("Persist::persistShadowType(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextureHandle(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::textureHandleToName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::textureHandleFromName(text.c_str(), value)) {
				warning("Persist::persistTextureHandle(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistHandleText(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::handleToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::handleFromString(text.c_str(), value)) {
				warning("Persist::persistHandleText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistQuality(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::surfaceQualityToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseSurfaceQuality(text.c_str(), value)) {
				warning("Persist::persistQuality(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTexture(const char *name, void **value, void *const *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::textureToName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::textureFromName(text.c_str(), value)) {
				warning("Persist::persistTexture(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistBlitFunction(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::blitFunctionToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseBlitFunction(text.c_str(), value)) {
				warning("Persist::persistBlitFunction(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistNoneOld(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::noneOldToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseNoneOld(text.c_str(), value)) {
				warning("Persist::persistNoneOld(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistBitmap8Text(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::bitmap8HandleToName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::bitmap8HandleFromName(text.c_str(), value)) {
				warning("Persist::persistBitmap8Text(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistExecutableMode(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::executableModeToString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseExecutableMode(text.c_str(), value)) {
				warning("Persist::persistExecutableMode(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistCompileMode(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getCompileModeName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseCompileMode(text.c_str(), value)) {
				warning("Persist::persistCompileMode(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistFunctionSet(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getFunctionSetName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseFunctionSet(text.c_str(), value)) {
				warning("Persist::persistFunctionSet(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistLocationName(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::locationToCode(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::parseLocationCode(text.c_str(), value)) {
				warning("Persist::persistLocationName(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistFlagName(const char *name, int *value, const int *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::getFlagName(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::findFlagByName(text.c_str(), value)) {
				warning("Persist::persistFlagName(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistBlitFx(Persist *persist, const char *name, BlitFx *value, const BlitFx *defaultValue) {
	persist->beginObject(name);

	bool failed = !persist->persistBlitFunction("mFunction", &value->function, &defaultValue->function);
	bool succeeded;

	if (persist->isTextFormat()) {
		succeeded = persist->persistTextValue("mSrcOpacity", &value->srcOpacity, &defaultValue->srcOpacity);
	} else {
		succeeded = persist->persistBinary("mSrcOpacity", &value->srcOpacity, 4);
		if (!succeeded)
			value->srcOpacity = defaultValue->srcOpacity;
	}

	if (succeeded)
		failed = false;

	if (persist->isTextFormat()) {
		succeeded = persist->persistTextValue("mDstOpacity", &value->dstOpacity, &defaultValue->dstOpacity);
	} else {
		succeeded = persist->persistBinary("mDstOpacity", &value->dstOpacity, 4);
		if (!succeeded)
			value->dstOpacity = defaultValue->dstOpacity;
	}

	if (succeeded)
		failed = false;

	if (persist->persistBitmap8Text("mAlphaChannel", &value->alphaChannel, &defaultValue->alphaChannel))
		failed = false;

	persist->endObject();
	return failed;
}

bool Persist::persistAnimRefRange(void **first, void **last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	void *const defaultValue = nullptr;

	for (void **current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistAnimRefText(key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistModelRefRange(void **first, void **last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	void *const defaultValue = nullptr;

	for (void **current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistModelRefText(key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSpriteHandleVectorElements(int *first, int *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const int defaultValue = 0;

	for (int *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistSpriteHandle(key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistModelHandleRange(int *first, int *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const int defaultValue = 0;

	for (int *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistModelHandle(key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistModelHandleRange(const char *name, int *first, int *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistModelHandleRange(first, last, &scope);
	return result;
}

bool Persist::persistVectorElements(int *first, int *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const int defaultValue = -1;

	for (int *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistUIKeyType(key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistFlagRange(int *first, int *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const int defaultValue = -1;

	for (int *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistFlagName(key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

} // End of namespace Gk3
