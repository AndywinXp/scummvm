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

#include "audio/mixer.h"
#include "common/config-manager.h"
#include "common/language.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/engine/render_options.h"
#include "gk3/graphics/display_config.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/resources/barn_file_mgr.h"

namespace Gk3 {

static const char *const kSectionApp = "App";
static const char *const kSectionResources = "Resources";
static const char *const kSectionEngine = "Engine";
static const char *const kSectionSound = "Sound";
static const char *const kSectionBindings = "Bindings";
static const char *const kSectionDebug = "Debug";

static const int32 kMinMemoryLimitBytes = 16 * 1024 * 1024;
static const int kRendererTypeGuid = 6;

static const char *const kReservedKeys[] = { "language", "aspect_ratio", "music_volume", "sfx_volume" };

static const char *const kSharedGraphicsValues[] = { "Gamma", "Mip Mapping", "Interpolation", "Trilinear Filtering", "Lod", "Surface Quality", "Scene Shade Mode", "Model Shade Mode" };

static const int kKeyBindingCount = 32;
static const int kKeyBindingNameIdBase = 24000;
static const int kKeyBindingNameIdCount = 34;

static const int kKeyBindingNameIds[kKeyBindingCount] = {
	24000, 24001, 24002, 24003, 24004, 24027, 24028, 24031,
	24032, 24029, 24030, 24033, 24006, 24007, 24008, 24009,
	24010, 24012, 24013, 24014, 24015, 24016, 24017, 24018,
	24019, 24020, 24021, 24022, 24023, 24024, 24025, 24026
};

static const char *const kKeyBindingNames[kKeyBindingNameIdCount] = {
	"Back Key", "Top Key", "Inventory Key", "Pause Key", "Pause Key 2", nullptr,
	"Skip Action Key", "Skip Glide Key", "Skip Actor Walk Key", "Skip Dialogue Key", "Skip Movie Key", nullptr,
	"Fwd Camera Key", "Back Camera Key", "Left Camera Key", "Right Camera Key",
	"Fwd Camera Key 2", "Back Camera Key 2", "Left Camera Key 2", "Right Camera Key 2",
	"Level Camera Key", "Walk Camera Mod Key", "Fly Camera Mod Key", "Strafe Camera Mod Key",
	"Pitch Camera Mod Key", "Level Camera Mod Key", "Fast Camera Mod Key",
	"QuickSave Key", "QuickLoad Key", "Help Key", "Help Key 2",
	"Gamma Up Key", "Gamma Down Key", "Console Key"
};

static const int kDefaultKeyBindings[kKeyBindingCount] = {
	27, 113, 73, 80, 19, 116, 117, 0xBB,
	0xBD, 112, 72, 0xC0, 27, 27, 27, 27,
	27, 38, 40, 37, 39, 87, 83, 65,
	68, 32, 1, 2, 4, 16, 17, 18
};

const int32 Registry::kWindowCoordinateCenter = 0x40000000;
const int32 Registry::kWindowCoordinateDefault = (int32)0x80000000;

Registry::Registry() {
	ClassInfo::registerObject("Registry", this);
}

Registry::~Registry() {
	ClassInfo::unregisterObject("Registry", this);
}

ClassInfo *Registry::initClassInfo() {
	return new ClassInfo("Registry", 1, 16, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

void *Registry::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Registry", kInstanceKindTransient);
}

void Registry::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Common::String Registry::makeKeyName(const char *section, const char *valueName) {
	Common::String sectionName(section);
	Common::String key;

	if (sectionName == kSectionBindings)
		return makeBindingKeyName(valueName);

	bool shared = false;

	for (uint32 i = 0; i < ARRAYSIZE(kSharedGraphicsValues); i++) {
		if (scumm_stricmp(valueName, kSharedGraphicsValues[i]) == 0)
			shared = true;
	}

	if (!shared && sectionName.hasSuffix("\\Software"))
		key = "sw_";
	else if (!shared && sectionName.hasSuffix("\\Hardware"))
		key = "hw_";

	Common::String name(valueName);
	name.toLowercase();

	for (uint32 i = 0; i < name.size(); i++) {
		if (name[i] == ' ')
			name.setChar('_', i);
	}

	key += name;

	for (uint32 i = 0; i < ARRAYSIZE(kReservedKeys); i++) {
		if (key == kReservedKeys[i])
			return "gk3_" + key;
	}

	return key;
}

Common::String Registry::makeBindingKeyName(const char *valueName) {
	Common::String key("binding");
	Common::String word;

	for (const char *cursor = valueName;; cursor++) {
		if (*cursor == ' ' || *cursor == '\0') {
			if (!word.empty() && word != "Key") {
				word.toLowercase();
				key += '_';
				key += word;
			}

			word.clear();

			if (*cursor == '\0')
				break;
		} else {
			word += *cursor;
		}
	}

	return key;
}

const char *Registry::getKeyBindingName(int index) {
	int nameId = getKeyBindingNameId(index);

	if (nameId < kKeyBindingNameIdBase || nameId >= kKeyBindingNameIdBase + kKeyBindingNameIdCount)
		return nullptr;

	return kKeyBindingNames[nameId - kKeyBindingNameIdBase];
}

int32 Registry::parseWindowCoordinate(const char *text) {
	if (!text || !*text || scumm_stricmp(text, "center") == 0)
		return kWindowCoordinateCenter;

	if (scumm_stricmp(text, "default") == 0)
		return kWindowCoordinateDefault;

	if ((*text >= '0' && *text <= '9') || *text == '-')
		return atoi(text);

	return kWindowCoordinateCenter;
}

int Registry::getInt(const char *section, const char *valueName, int defaultValue) const {
	Common::String key = makeKeyName(section, valueName);
	if (!ConfMan.hasKey(key))
		return defaultValue;

	return ConfMan.getInt(key);
}

bool Registry::getBool(const char *section, const char *valueName, bool defaultValue) const {
	Common::String key = makeKeyName(section, valueName);
	if (!ConfMan.hasKey(key))
		return defaultValue;

	return ConfMan.getBool(key);
}

Common::String Registry::getString(const char *section, const char *valueName, const char *defaultValue) const {
	Common::String key = makeKeyName(section, valueName);
	if (ConfMan.hasKey(key)) {
		Common::String value = ConfMan.get(key);
		if (!value.empty())
			return value;
	}

	return Common::String(defaultValue);
}

void Registry::setInt(const char *section, const char *valueName, int value) {
	ConfMan.setInt(makeKeyName(section, valueName), value);
}

void Registry::setBool(const char *section, const char *valueName, bool value) {
	ConfMan.setBool(makeKeyName(section, valueName), value);
}

void Registry::setString(const char *section, const char *valueName, const Common::String &value) {
	ConfMan.set(makeKeyName(section, valueName), value);
}

char Registry::getLanguageLetter() const {
	Common::Language language = Common::UNK_LANG;
	if (ConfMan.hasKey("language"))
		language = Common::parseLanguage(ConfMan.get("language"));

	switch (language) {
	case Common::DE_DEU:
		return 'G';
	case Common::FR_FRA:
		return 'F';
	case Common::IT_ITA:
		return 'I';
	case Common::ES_ESP:
		return 'S';
	default:
		return 'E';
	}
}

bool Registry::isFirstRun() const {
	return getRunCount() == 0;
}

int32 Registry::getRunCount() const {
	return getInt(kSectionApp, "Run Count", 0);
}

void Registry::incrementRunCount() {
	setInt(kSectionApp, "Run Count", getRunCount() + 1);
}

bool Registry::getSoundEnabled() const {
	return getBool(kSectionSound, "Sound Enabled", true);
}

bool Registry::getSfxSoundEnabled() const {
	return getBool(kSectionSound, "SFX Sound Enabled", true);
}

bool Registry::getAmbientSoundEnabled() const {
	return getBool(kSectionSound, "Ambient Sound Enabled", true);
}

bool Registry::getDialogueSoundEnabled() const {
	return getBool(kSectionSound, "Dialogue Sound Enabled", true);
}

bool Registry::getMusicSoundEnabled() const {
	return getBool(kSectionSound, "Music Sound Enabled", true);
}

void Registry::setSoundEnabled(bool enabled) {
	setBool(kSectionSound, "Sound Enabled", enabled);
}

void Registry::setSfxSoundEnabled(bool enabled) {
	setBool(kSectionSound, "SFX Sound Enabled", enabled);
}

void Registry::setAmbientSoundEnabled(bool enabled) {
	setBool(kSectionSound, "Ambient Sound Enabled", enabled);
}

void Registry::setDialogueSoundEnabled(bool enabled) {
	setBool(kSectionSound, "Dialogue Sound Enabled", enabled);
}

void Registry::setMusicSoundEnabled(bool enabled) {
	setBool(kSectionSound, "Music Sound Enabled", enabled);
}

int Registry::getVolume() const {
	return getInt(kSectionSound, "Volume", 100);
}

int Registry::getSfxVolume() const {
	return getInt(kSectionSound, "SFX Volume", 100);
}

int Registry::getAmbientVolume() const {
	return getInt(kSectionSound, "Ambient Volume", 100);
}

int Registry::getDialogueVolume() const {
	return getInt(kSectionSound, "Dialogue Volume", 100);
}

int Registry::getMusicVolume() const {
	return getInt(kSectionSound, "Music Volume", 100);
}

void Registry::setVolume(int volume) {
	setInt(kSectionSound, "Volume", volume);
}

void Registry::setSfxVolume(int volume) {
	setInt(kSectionSound, "SFX Volume", volume);
}

void Registry::setAmbientVolume(int volume) {
	setInt(kSectionSound, "Ambient Volume", volume);
}

void Registry::setDialogueVolume(int volume) {
	setInt(kSectionSound, "Dialogue Volume", volume);
}

void Registry::setMusicVolume(int volume) {
	setInt(kSectionSound, "Music Volume", volume);
}

int Registry::percentFromMixerVolume(int mixerVolume) {
	return (CLIP<int>(mixerVolume, 0, Audio::Mixer::kMaxMixerVolume) * 100 + Audio::Mixer::kMaxMixerVolume / 2) / Audio::Mixer::kMaxMixerVolume;
}

int Registry::mixerVolumeFromPercent(int percent) {
	return CLIP<int>(percent, 0, 100) * Audio::Mixer::kMaxMixerVolume / 100;
}

int Registry::getSoundDataRate() const {
	return getInt(kSectionSound, "Sound Data Rate", 44100);
}

int Registry::getSoundMax() const {
	return getInt(kSectionSound, "Sound Max", 16);
}

void Registry::setSoundMax(int value) {
	setInt(kSectionSound, "Sound Max", value);
}

int Registry::getSoundMax3D() const {
	return getInt(kSectionSound, "Sound Max 3D", -1);
}

int Registry::getKeyBindingNameId(int index) {
	if (index < 0 || index >= kKeyBindingCount)
		return 0;

	return kKeyBindingNameIds[index];
}

int Registry::getKeyBinding(int index) const {
	const char *name = getKeyBindingName(index);
	if (!name)
		return 0;

	return getInt(kSectionBindings, name, kDefaultKeyBindings[index]);
}

void Registry::setKeyBinding(int index, byte value) {
	const char *name = getKeyBindingName(index);
	if (!name) {
		warning("Registry::setKeyBinding(): key binding index %d out of range", index);
		return;
	}

	setInt(kSectionBindings, name, value);
}

int Registry::getCdSpinDownTime() const {
	int value = getInt(kSectionApp, "CD Spin Down Time", 0);
	if (value < 0)
		return 0;

	return value;
}

bool Registry::getAllowNetPath() const {
	bool defaultValue = true;
	BarnFileMgr *barnFileMgr = g_engine->getBarnFileMgr();
	if (!barnFileMgr) {
		warning("Registry::getAllowNetPath(): no barn file manager");
	} else {
		defaultValue = !barnFileMgr->hasBarnFiles();
	}

	return getBool(kSectionResources, "Allow NetPath", defaultValue);
}

bool Registry::getFastSpinDown() const {
	return getBool(kSectionResources, "Fast Spin Down", false);
}

Common::String Registry::getScreenShotPath() const {
	Common::String path = getString(kSectionApp, "Screen Shot Path", "");

	if (path.empty())
		path = Gk3Engine::findWritableDirectory(true);

	if (!path.empty() && path.lastChar() != ':' && path.lastChar() != '\\' && path.lastChar() != '/')
		path += '/';

	return path;
}

Point Registry::getStartPosition() const {
	Common::String text = getString(kSectionEngine, "Start X", "");
	int32 x = parseWindowCoordinate(text.c_str());

	text = getString(kSectionEngine, "Start Y", "");
	int32 y = parseWindowCoordinate(text.c_str());
	return Point(x, y);
}

int Registry::getAnimationFps() const {
	return getInt(kSectionEngine, "Animation FPS", 15);
}

bool Registry::getSmoothMouse() const {
	return getBool(kSectionEngine, "Smooth Mouse", true);
}

bool Registry::getCameraGlide() const {
	return getBool(kSectionEngine, "Camera Glide", false);
}

void Registry::setCameraGlide(bool value) {
	setBool(kSectionEngine, "Camera Glide", value);
}

bool Registry::getCaptions() const {
	if (g_engine->isKoreanBuild())
		return getBool(kSectionEngine, "Captions", true);

	return getBool(kSectionEngine, "Captions", !g_system->getMixer()->isReady());
}

void Registry::setCaptions(bool value) {
	setBool(kSectionEngine, "Captions", value);
}

bool Registry::getCinematics() const {
	return getBool(kSectionEngine, "Cinematics", true);
}

void Registry::setCinematics(bool value) {
	setBool(kSectionEngine, "Cinematics", value);
}

int Registry::getMaxHwSurfaceMemoryUsage() const {
	int value = getInt(kSectionEngine, "Max HW Surface Memory Usage", 50);
	if (value < 10)
		return 10;

	if (value > 90)
		return 90;

	return value;
}

int Registry::getMaxSwSurfaceMemoryUsage() const {
	int value = getInt(kSectionEngine, "Max SW Surface Memory Usage", 33);
	if (value < 10)
		return 10;

	if (value > 90)
		return 90;

	return value;
}

int Registry::getMaxSwCacheMemoryUsage() const {
	int value = getInt(kSectionEngine, "Max SW Cache Memory Usage", 33);
	if (value < 10)
		return 10;

	if (value > 90)
		return 90;

	return value;
}

float Registry::getAspectRatio() const {
	float ratio = 0.0f;
	Common::String text = getString(kSectionEngine, "Aspect Ratio", "");
	Point size;
	if (Gk3Engine::fromString(text.c_str(), &size) && size.x > 0 && size.y > 0)
		ratio = (float)((double)size.x / (double)size.y);

	return ratio;
}

int Registry::getStretchState() const {
	return getInt(kSectionEngine, "Stretch State", 0);
}

Common::String Registry::getRendererSection(const char *section) const {
	Common::String result(section);
	result += "\\";

	if (g_engine->isSoftwareRenderer())
		result += "Software";
	else
		result += "Hardware";

	return result;
}

DisplayConfig Registry::getDisplayConfig() const {
	DisplayConfig config = g_engine->getDisplayConfig();

	Common::String name = getString(kSectionEngine, "Rasterizer", "");
	Gk3Engine::parseRasterizerName(name.c_str(), &config.rendererType);

	int width = getInt(kSectionEngine, "Screen Width", 0);
	int height = getInt(kSectionEngine, "Screen Height", 0);
	Point size = Gk3Engine::resolveStartupResolution(width != 0, width, height != 0, height);
	config.width = size.x;
	config.height = size.y;
	config.fullScreen = g_system->getFeatureState(OSystem::kFeatureFullscreenMode);

	if (config.rendererType == kRendererTypeGuid)
		config.rendererType = 0;

	return config;
}

void Registry::setDisplayConfig(int type, int width, int height, bool fullScreen) {
	setString(kSectionEngine, "Rasterizer", Gk3Engine::getRasterizerTypeName(type));
	setInt(kSectionEngine, "Screen Width", width);
	setInt(kSectionEngine, "Screen Height", height);
	ConfMan.setBool("fullscreen", fullScreen);
}

int32 Registry::getMaxMemoryUsage() const {
	uint32 physicalKilobytes = Gk3Engine::getTotalPhysicalMemory() >> 10;
	int value = getInt(kSectionEngine, "Max Memory Usage", (int)physicalKilobytes);
	int32 bytes = (int32)((uint32)value << 10);
	if (bytes < kMinMemoryLimitBytes)
		return kMinMemoryLimitBytes;

	return bytes;
}

bool Registry::getIncrementalRendering() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Incremental Rendering", Gk3Engine::getDefaultIncrementalRendering());
}

void Registry::setIncrementalRendering(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Incremental Rendering", value);
}

bool Registry::getMipMapping() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Mip Mapping", true);
}

void Registry::setMipMapping(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Mip Mapping", value);
}

bool Registry::getInterpolation() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Interpolation", true);
}

void Registry::setInterpolation(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Interpolation", value);
}

bool Registry::getTrilinearFiltering() const {
	return getBool(getRendererSection(kSectionEngine).c_str(), "Trilinear Filtering", true);
}

void Registry::setTrilinearFiltering(bool value) {
	setBool(getRendererSection(kSectionEngine).c_str(), "Trilinear Filtering", value);
}

int Registry::getMaxAnisotropyLevel() const {
	return getInt(getRendererSection(kSectionEngine).c_str(), "Max Anisotropy Level", 0);
}

float Registry::getGamma() const {
	float gamma = g_engine->getRenderOptions()->getDefaultGamma();
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Gamma", "");
	if (!text.empty())
		Gk3Engine::fromString(text.c_str(), &gamma);

	return gamma;
}

void Registry::setGamma(float value) {
	setString(getRendererSection(kSectionEngine).c_str(), "Gamma", Gk3Engine::toString(value));
}

int Registry::getLod() const {
	return getInt(getRendererSection(kSectionEngine).c_str(), "Lod", 100);
}

void Registry::setLod(int value) {
	setInt(getRendererSection(kSectionEngine).c_str(), "Lod", value);
}

int Registry::getSurfaceQuality() const {
	int quality = 2;
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Surface Quality", "");
	if (text.equalsIgnoreCase("Low"))
		quality = 0;
	else if (text.equalsIgnoreCase("Medium"))
		quality = 1;
	else if (text.equalsIgnoreCase("High"))
		quality = 2;

	return quality;
}

void Registry::setSurfaceQuality(int value) {
	Common::String text;

	switch (value) {
	case 0:
		text = "Low";
		break;
	case 1:
		text = "Medium";
		break;
	case 2:
		text = "High";
		break;
	default:
		break;
	}

	setString(getRendererSection(kSectionEngine).c_str(), "Surface Quality", text);
}

int Registry::getSceneShadeMode() const {
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Scene Shade Mode", "");
	int mode = 4;
	Gk3Engine::parseSceneShadeMode(text.c_str(), &mode);
	return mode;
}

void Registry::setSceneShadeMode(int value) {
	setString(getRendererSection(kSectionEngine).c_str(), "Scene Shade Mode", Gk3Engine::sceneShadeModeToString(value));
}

int Registry::getModelShadeMode() const {
	Common::String text = getString(getRendererSection(kSectionEngine).c_str(), "Model Shade Mode", "");
	int mode = 5;
	Gk3Engine::parseModelShadeMode(text.c_str(), &mode);
	return mode;
}

void Registry::setModelShadeMode(int value) {
	setString(getRendererSection(kSectionEngine).c_str(), "Model Shade Mode", Gk3Engine::modelShadeModeToString(value));
}

int Registry::getGEngineDebugFlags(int defaultFlags) const {
	int flags = 0;
	int count = Gk3Engine::getDebugFlagCount();
	for (int i = 0; i < count; i++) {
		int mask = Gk3Engine::flagMask(i);
		Common::String name = "GEngine " + Gk3Engine::debugFlagsToString(mask);
		if (getBool(kSectionDebug, name.c_str(), (mask & defaultFlags) != 0))
			flags |= mask;
	}

	if (getBool(kSectionDebug, "GEngine All", false))
		flags = 0xFFFF;

	return flags;
}

void Registry::loadDebugFlags() {
	DebugMgr *debugMgr = g_engine->getApp()->getDebugMgr();

	for (int i = -1; i != 33; i++) {
		bool flag = getBool(kSectionDebug, Gk3Engine::debugFlagToString(i), debugMgr->getFlag(i));
		debugMgr->setFlag(i, flag);
	}
}

} // End of namespace Gk3
