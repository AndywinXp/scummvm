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
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

const char *const RCBarData::rcBarButtonNames[11] = {
	"closed", "open", "invExit", "hint", "radio", "camera", "cine", "cineoff", "help", "options", "exit"
};

const char *const RCBarData::optionsBarButtonNames[4] = { "optSave", "optRestore", "optAdvanced", "optQuit" };

const char *const RCBarData::advancedOptionsBarButtonNames[3] = { "advOptSound", "advOptGraphics", "advOptGame" };

const char *const RCBarData::soundOptionsBarButtonNames[4] = { "soundOptGlobal", "soundOptSfx", "soundOptDialogue", "soundOptMusic" };

const char *const RCBarData::graphicsOptionsBarButtonNames[4] = { "graphOptDriver", "graphOptResolution", "graphOptIncremental", "graphOptAdvanced" };

const char *const RCBarData::gameOptionsBarButtonNames[3] = { "gameOptGlide", "gameOptCaptions", "gameOptControls" };

const char *const RCBarData::advancedGraphicsOptionsBarButtonNames[5] = {
	"advGraphOptQual", "advGraphOptLighting", "advGraphOptMipMap", "advGraphOptInterpolation", "advGraphOptFiltering"
};

RCBarData::RCBarData() {
	initMembers();
	loadLayout();
}

RCBarData::RCBarData(int dynamicCtor) {
	initMembers();
}

RCBarData::~RCBarData() {
}

RCBarData *RCBarData::createInstance() {
	return new RCBarData(0);
}

void RCBarData::serializeFieldsCallback(RCBarData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RCBarData::serializeFields(Persist *persist, int version) {
	if (!persist->isSaving())
		loadLayout();
}

void RCBarData::initMembers() {
	rect = Rect(0, 0, 0, 0);
	backSprite = 0;
	camBackSprite = 0;
	camLinkSprite = 0;
	statusFont = nullptr;
	scoreRect = Rect(0, 0, 0, 0);
	dayRect = Rect(0, 0, 0, 0);
	timeRect = Rect(0, 0, 0, 0);
	camRect = Rect(0, 0, 0, 0);
	currInvPos = Point(0, 0);
	camLinkPos = Point(0, 0);
	dlgLinkPos = Point(0, 0);
	optLinkPos = Point(0, 0);
	advOptLinkPos = Point(0, 0);
	subOptLinkPos = Point(0, 0);
	camOffset = Point(0, 0);
	optBackSprite = 0;
	optSliderSprite = 0;
	optSliderMin = Point(0, 0);
	optSliderMax = Point(0, 0);
	soundGlobalSliderMin = Point(0, 0);
	soundSfxSliderMin = Point(0, 0);
	soundDialogueSliderMin = Point(0, 0);
	soundMusicSliderMin = Point(0, 0);
	soundNumSliderMin = Point(0, 0);
	soundGlobalSliderMax = Point(0, 0);
	soundSfxSliderMax = Point(0, 0);
	soundDialogueSliderMax = Point(0, 0);
	soundMusicSliderMax = Point(0, 0);
	soundNumSliderMax = Point(0, 0);
	gammaSliderMin = Point(0, 0);
	gammaSliderMax = Point(0, 0);
	mouseSliderMin = Point(0, 0);
	mouseSliderMax = Point(0, 0);
	detailSliderMin = Point(0, 0);
	detailSliderMax = Point(0, 0);
	advOptBackSprite = 0;
	soundOptBackSprite = 0;
	gameOptBackSprite = 0;
	graphicsOptBackSprite = 0;
	driverBoxPos = Point(0, 0);
	resolutionBoxPos = Point(0, 0);
	driverBoxSize = Point(0, 0);
	resolutionBoxSize = Point(0, 0);
	incrementalEnabled = 0;
	incrementalDisabled = 0;
	incrementalTextPos = Point(0, 0);
	gammaTextDisabled = 0;
	gammaTextPos = Point(0, 0);
	advGraphOptBackSprite = 0;
	advGraphOptQualBoxPos = Point(0, 0);
	advGraphOptLightingBoxPos = Point(0, 0);
	advGraphOptQualBoxSize = Point(0, 0);
	advGraphOptLightingBoxSize = Point(0, 0);
	advGraphOptMipMapEnabled = 0;
	advGraphOptMipMapDisabled = 0;
	advGraphOptMipMapTextPos = Point(0, 0);
	advGraphOptInterpolationEnabled = 0;
	advGraphOptInterpolationDisabled = 0;
	advGraphOptInterpolationTextPos = Point(0, 0);
	advGraphOptFilteringEnabled = 0;
	advGraphOptFilteringDisabled = 0;
	advGraphOptFilteringTextPos = Point(0, 0);
	advGraphOptLODEnabled = 0;
	advGraphOptLODDisabled = 0;
	advGraphOptLODTextPos = Point(0, 0);
}

int RCBarData::loadSpriteKey(ConfigFile *config, const char *key) {
	Common::String name = config->getString(key, "");
	return g_engine->getSprite(name.c_str(), 0, 0);
}

Point RCBarData::loadPointKey(ConfigFile *config, const char *key) {
	Point defaultPoint(0, 0);
	Point result;

	config->getPoint(&result.x, key, &defaultPoint.x);
	return result;
}

Point RCBarData::loadSizeKey(ConfigFile *config, const char *key) {
	Point defaultSize(0, 0);
	Point result;

	config->getSize(&result.x, key, &defaultSize.x);
	return result;
}

void RCBarData::loadLayout() {
	ConfigFile config("rc_layout.txt", "rc_layout");
	if (!config.load(true) && Gk3Engine::isDeveloperMode())
		warning("Unable to find/load/read right click bar layout file '%s'.", "rc_layout");

	const Rect *screen = g_engine->getScreenRect();

	rect = Rect(screen->left + 2, screen->top + 2, screen->right - 2, screen->bottom - 2);
	backSprite = loadSpriteKey(&config, "backSprite");
	camBackSprite = loadSpriteKey(&config, "camBackSprite");
	camLinkSprite = loadSpriteKey(&config, "camLinkSprite");

	Common::String fontName = config.getString("statusFont", "");

	statusFont = g_engine->getFontMgr()->getFont(fontName.c_str());

	Point size = loadSizeKey(&config, "scoreSize");
	Point position = loadPointKey(&config, "scorePos");

	scoreRect = Rect(&position, &size);
	size = loadSizeKey(&config, "daySize");
	position = loadPointKey(&config, "dayPos");
	dayRect = Rect(&position, &size);
	size = loadSizeKey(&config, "timeSize");
	position = loadPointKey(&config, "timePos");
	timeRect = Rect(&position, &size);
	size = loadSizeKey(&config, "camSize");
	position = loadPointKey(&config, "camFirstPos");
	camRect = Rect(&position, &size);
	currInvPos = loadPointKey(&config, "currInvPos");
	camLinkPos = loadPointKey(&config, "camLinkPos");
	dlgLinkPos = loadPointKey(&config, "dlgLinkPos");
	camOffset = loadSizeKey(&config, "camOffset");
	loadButtonSpecs(&config, rcButtons, rcButtons + 11, rcBarButtonNames);
	optLinkPos = loadPointKey(&config, "optLinkPos");
	optBackSprite = loadSpriteKey(&config, "optBackSprite");
	optSliderSprite = loadSpriteKey(&config, "optSliderSprite");
	optSliderMin = loadPointKey(&config, "optSliderMin");
	optSliderMax = loadPointKey(&config, "optSliderMax");
	loadButtonSpecs(&config, optionsButtons, optionsButtons + 4, optionsBarButtonNames);
	advOptLinkPos = loadPointKey(&config, "advOptLinkPos");
	subOptLinkPos = loadPointKey(&config, "subOptLinkPos");
	advOptBackSprite = loadSpriteKey(&config, "advOptBackSprite");
	loadButtonSpecs(&config, advancedOptButtons, advancedOptButtons + 3, advancedOptionsBarButtonNames);
	loadButtonSpecs(&config, soundOptButtons, soundOptButtons + 4, soundOptionsBarButtonNames);
	soundOptBackSprite = loadSpriteKey(&config, "soundOptBackSprite");
	soundGlobalSliderMin = loadPointKey(&config, "optSoundGlobalSliderMin");
	soundGlobalSliderMax = loadPointKey(&config, "optSoundGlobalSliderMax");
	soundSfxSliderMin = loadPointKey(&config, "optSoundSfxSliderMin");
	soundSfxSliderMax = loadPointKey(&config, "optSoundSfxSliderMax");
	soundDialogueSliderMin = loadPointKey(&config, "optSoundDialogueSliderMin");
	soundDialogueSliderMax = loadPointKey(&config, "optSoundDialogueSliderMax");
	soundMusicSliderMin = loadPointKey(&config, "optSoundMusicSliderMin");
	soundMusicSliderMax = loadPointKey(&config, "optSoundMusicSliderMax");
	soundNumSliderMin = loadPointKey(&config, "optSoundNumSliderMin");
	soundNumSliderMax = loadPointKey(&config, "optSoundNumSliderMax");
	graphicsOptBackSprite = loadSpriteKey(&config, "graphicsOptBackSprite");
	gammaSliderMin = loadPointKey(&config, "optGammaSliderMin");
	gammaSliderMax = loadPointKey(&config, "optGammaSliderMax");
	loadButtonSpecs(&config, graphicsOptButtons, graphicsOptButtons + 4, graphicsOptionsBarButtonNames);
	driverBoxPos = loadPointKey(&config, "graphOptDriverBoxPos");
	driverBoxSize = loadPointKey(&config, "graphOptDriverBoxSize");
	resolutionBoxPos = loadPointKey(&config, "graphOptResolutionBoxPos");
	resolutionBoxSize = loadPointKey(&config, "graphOptResolutionBoxSize");
	incrementalEnabled = loadSpriteKey(&config, "graphOptIncrementalEnabled");
	incrementalDisabled = loadSpriteKey(&config, "graphOptIncrementalDisabled");
	incrementalTextPos = loadPointKey(&config, "graphOptIncrementalTextPos");
	gammaTextDisabled = loadSpriteKey(&config, "graphOptGammaTextDisabled");
	gammaTextPos = loadPointKey(&config, "graphOptGammaTextPos");
	gameOptBackSprite = loadSpriteKey(&config, "gameOptBackSprite");
	mouseSliderMin = loadPointKey(&config, "optMouseSliderMin");
	mouseSliderMax = loadPointKey(&config, "optMouseSliderMax");
	loadButtonSpecs(&config, gameOptButtons, gameOptButtons + 3, gameOptionsBarButtonNames);
	advGraphOptBackSprite = loadSpriteKey(&config, "advGraphOptBackSprite");
	detailSliderMin = loadPointKey(&config, "optDetailSliderMin");
	detailSliderMax = loadPointKey(&config, "optDetailSliderMax");
	loadButtonSpecs(&config, advGraphOptButtons, advGraphOptButtons + 5, advancedGraphicsOptionsBarButtonNames);
	advGraphOptQualBoxPos = loadPointKey(&config, "advGraphOptQualBoxPos");
	advGraphOptQualBoxSize = loadSizeKey(&config, "advGraphOptQualBoxSize");
	advGraphOptLightingBoxPos = loadPointKey(&config, "advGraphOptLightingBoxPos");
	advGraphOptLightingBoxSize = loadPointKey(&config, "advGraphOptLightingBoxSize");
	advGraphOptMipMapEnabled = loadSpriteKey(&config, "advGraphOptMipMapEnabled");
	advGraphOptMipMapDisabled = loadSpriteKey(&config, "advGraphOptMipMapDisabled");
	advGraphOptMipMapTextPos = loadPointKey(&config, "advGraphOptMipMapTextPos");
	advGraphOptInterpolationEnabled = loadSpriteKey(&config, "advGraphOptInterpolationEnabled");
	advGraphOptInterpolationDisabled = loadSpriteKey(&config, "advGraphOptInterpolationDisabled");
	advGraphOptInterpolationTextPos = loadPointKey(&config, "advGraphOptInterpolationTextPos");
	advGraphOptFilteringEnabled = loadSpriteKey(&config, "advGraphOptFilteringEnabled");
	advGraphOptFilteringDisabled = loadSpriteKey(&config, "advGraphOptFilteringDisabled");
	advGraphOptFilteringTextPos = loadPointKey(&config, "advGraphOptFilteringTextPos");
	advGraphOptLODEnabled = loadSpriteKey(&config, "advGraphOptLODEnabled");
	advGraphOptLODDisabled = loadSpriteKey(&config, "advGraphOptLODDisabled");
	advGraphOptLODTextPos = loadPointKey(&config, "advGraphOptLODTextPos");
	cinematicEnable = g_engine->getMappedString("", "CinematicEnable", false);
	cinematicDisable = g_engine->getMappedString("", "CinematicDisable", false);
}

void RCBarData::loadButtonSpecs(ConfigFile *config, ButtonSpec *begin, ButtonSpec *end, const char *const *names) {
	for (ButtonSpec *spec = begin; spec != end; spec++) {
		int index = spec - begin;
		Common::String name = names[index];

		*spec = ButtonSpec(0, g_engine->getScreenHeight(), 0, 0, 0, 0, nullptr, nullptr, 0, true, true, 0);
		spec->upSprite = g_engine->getSprite(config->getString((name + "SpriteUp").c_str(), "").c_str(), 0, 0);
		spec->downSprite = g_engine->getSprite(config->getString((name + "SpriteDown").c_str(), "").c_str(), 0, 0);

		Common::String disabledName = config->getString((name + "SpriteDis").c_str(), "");

		spec->disabledSprite = disabledName.empty() ? 0 : g_engine->getSprite(disabledName.c_str(), 0, 0);

		Common::String hoverName = config->getString((name + "SpriteHov").c_str(), "");

		spec->hoverSprite = hoverName.empty() ? 0 : g_engine->getSprite(hoverName.c_str(), 0, 0);
		spec->position = loadPointKey(config, (name + "Pos").c_str());
		spec->notifyCode = index;
	}
}

} // End of namespace Gk3
