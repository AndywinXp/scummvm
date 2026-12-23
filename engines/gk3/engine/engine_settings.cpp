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

#include "common/config-manager.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/config/static_config.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/display_config.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const uint32 kChannelSfx = 1;
static const uint32 kChannelAmbient = 2;
static const uint32 kChannelMusic = 4;
static const uint32 kChannelDialogue = 8;
static const uint32 kChannelGlobal = 16;

static const uint32 kStartupNoGlobal = 1;
static const uint32 kStartupNoAmbient = 2;
static const uint32 kStartupNoMusic = 4;
static const uint32 kStartupNoSfx = 8;
static const uint32 kStartupNoDialogue = 0x10;

static const int32 kResolutionWidths[3] = { 640, 800, 1024 };
static const int32 kResolutionHeights[3] = { 480, 600, 768 };

void Gk3Engine::setChannelEnabled(uint32 channelMask, bool enabled) {
	for (uint32 channel = 1; channel != 0; channel <<= 1) {
		if ((channelMask & channel) == 0)
			continue;

		if (channel == kChannelGlobal)
			_soundMgr->setEnabled(enabled);
		else
			_soundMgr->setChannelEnabled(channel, enabled);
	}
}

bool Gk3Engine::isChannelEnabled(int channel) {
	if (channel == kChannelGlobal)
		return _soundMgr->isEnabled();

	return _soundMgr->isChannelEnabled(channel);
}

void Gk3Engine::setChannelVolume(uint32 channelMask, int volume) {
	for (uint32 channel = 1; channel != 0; channel <<= 1) {
		if ((channelMask & channel) == 0)
			continue;

		if (channel == kChannelGlobal)
			_soundMgr->setMasterVolume((float)volume);
		else
			_soundMgr->setChannelVolume(channel, (float)volume);
	}
}

void Gk3Engine::setListener(const Vec3 *position, float yaw, float pitch) {
	if (_soundMgr)
		_soundMgr->setListener(position, yaw, pitch);
}

int Gk3Engine::getChannelVolume(int channel) {
	double volume;

	if (channel == kChannelGlobal) {
		volume = _soundMgr->getMasterVolume();
	} else {
		const ChannelSettings *settings = _soundMgr->findChannel(channel);
		if (!settings) {
			warning("Gk3Engine::getChannelVolume(): channel %d does not exist", channel);
			return 0;
		}

		volume = settings->volume;
	}

	return (int)(volume + 0.5);
}

double Gk3Engine::logPercentToValue(int percent) {
	return exp((double)percent * 0.01f * 1.3862944f) * 1.0;
}

void Gk3Engine::setFrameRateLimit(int fps) {
	int clamped = 1;

	if (fps >= 1)
		clamped = fps;

	if (clamped > 1000)
		clamped = 1000;

	_frameRate = 1000 / clamped;
}

void Gk3Engine::applyRegistrySettings() {
	for (int channel = 16; channel != 0; channel >>= 1) {
		if (channel != 16) {
			ChannelSettings &settings = _soundMgr->getChannelMap()[channel];

			settings.enabled = true;
			settings.volume = 100.0f;
		}
	}

	setFrameRateLimit(_registry->getAnimationFps());

	if (_registry->getMipMapping())
		_engineFlags &= ~0x10000u;
	else
		_engineFlags |= 0x10000u;

	setChannelVolume(kChannelGlobal, _registry->getVolume());
	setChannelVolume(kChannelSfx, _registry->getSfxVolume());
	setChannelVolume(kChannelAmbient, _registry->getAmbientVolume());
	setChannelVolume(kChannelDialogue, _registry->getDialogueVolume());
	setChannelVolume(kChannelMusic, _registry->getMusicVolume());
	applyGraphicsSettings();
	applyMemorySettings();
	_animInterpolationEnabled = _registry->getInterpolation();

	bool enabled = (_startupFlags & kStartupNoGlobal) != 0 ? false : _registry->getSoundEnabled();

	setChannelEnabled(kChannelGlobal, enabled);
	enabled = (_startupFlags & kStartupNoSfx) != 0 ? false : _registry->getSfxSoundEnabled();
	setChannelEnabled(kChannelSfx, enabled);
	enabled = (_startupFlags & kStartupNoAmbient) != 0 ? false : _registry->getAmbientSoundEnabled();
	setChannelEnabled(kChannelAmbient, enabled);
	enabled = (_startupFlags & kStartupNoDialogue) != 0 ? false : _registry->getDialogueSoundEnabled();
	setChannelEnabled(kChannelDialogue, enabled);
	enabled = (_startupFlags & kStartupNoMusic) != 0 ? false : _registry->getMusicSoundEnabled();
	setChannelEnabled(kChannelMusic, enabled);
}

void Gk3Engine::applyGraphicsSettings() {
	_renderOptions->setSurfaceQuality(_registry->getSurfaceQuality());
	_renderOptions->setSceneShadeMode(_registry->getSceneShadeMode());
	_renderOptions->setModelShadeMode(_registry->getModelShadeMode());
	_renderOptions->setLodScale((float)logPercentToValue(_registry->getLod()));

	if (_registry->getTrilinearFiltering())
		_renderOptions->setFlags(_renderOptions->getFlags() | 1);
	else
		_renderOptions->setFlags(_renderOptions->getFlags() & ~1u);

	int anisotropyLevel = _registry->getMaxAnisotropyLevel();
	if (anisotropyLevel >= 0)
		_renderOptions->setMaxAnisotropyLevel(anisotropyLevel);

	if (_displayFallbackFlags) {
		DisplayConfig config = _displayConfig;

		if ((_displayFallbackFlags & 1) != 0) {
			DisplayConfig defaultConfig;

			config = defaultConfig;
			config.width = _displayConfig.width;
			config.height = _displayConfig.height;
		}

		if ((_displayFallbackFlags & 2) != 0) {
			config.width = _screenSize.x;
			config.height = _screenSize.y;
		}

		_registry->setDisplayConfig(config.rendererType, config.width, config.height, config.fullScreen);
	}
}

void Gk3Engine::applySceneSettings() {
	StaticConfig *staticConfig = _app->getStaticConfig();

	staticConfig->ConfigFile::setSection("Scene");
	_renderOptions->setMaxLighting2x(staticConfig->ConfigFile::getFloat("Max Model 2x Lighting", 0.8f));

	bool incrementalRendering = _registry->getIncrementalRendering();

	_incrementalRendering = !incrementalRendering;
	setIncrementalRendering(incrementalRendering, false);
}

void Gk3Engine::applyMemorySettings() {
	uint32 maxMemoryUsage = (uint32)_registry->getMaxMemoryUsage();
	int cacheUsage = 0;
	int surfaceUsage;

	if (_softwareRenderer) {
		surfaceUsage = _registry->getMaxSwSurfaceMemoryUsage();
		cacheUsage = _registry->getMaxSwCacheMemoryUsage();
	} else {
		surfaceUsage = _registry->getMaxHwSurfaceMemoryUsage();
	}

	setMemoryLimits(maxMemoryUsage, surfaceUsage, cacheUsage);
}

void Gk3Engine::initGraphicsResources() {
	applySceneSettings();

	if (isDeveloperMode())
		_registry->loadDebugFlags();

	int shadowTexture = loadTexture("shadow", 0, 1, 2);

	lockTexture(shadowTexture);
	setShadowType(1, shadowTexture);
	_shadowLightPosition.x = 10.0f;
	_shadowLightPosition.y = 10.0f;
	_shadowLightPosition.z = 10.0f;

	int32 tileSize[2];
	const int32 zeroSize[2] = { 0, 0 };

	_app->getStaticConfig()->ConfigFile::getSize(tileSize, "Tile Shader Size", zeroSize);

	if (tileSize[0] != zeroSize[0] || tileSize[1] != zeroSize[1])
		warning("Gk3Engine::initGraphicsResources(): the surface pool tile size %d x %d cannot be applied", tileSize[0], tileSize[1]);
}

void Gk3Engine::applyCommandLine() {
	_smoothCameraControls = !ConfMan.hasKey("smooth_camera") || ConfMan.getBool("smooth_camera");

	if (ConfMan.hasKey("gk3_nosound") && ConfMan.getBool("gk3_nosound"))
		_startupFlags |= kStartupNoGlobal;

	if (ConfMan.hasKey("gk3_nosfx") && ConfMan.getBool("gk3_nosfx"))
		_startupFlags |= kStartupNoSfx;

	if (ConfMan.hasKey("gk3_noambient") && ConfMan.getBool("gk3_noambient"))
		_startupFlags |= kStartupNoAmbient;

	if (ConfMan.hasKey("gk3_nodialogue") && ConfMan.getBool("gk3_nodialogue"))
		_startupFlags |= kStartupNoDialogue;

	if (ConfMan.hasKey("gk3_nomusic") && ConfMan.getBool("gk3_nomusic"))
		_startupFlags |= kStartupNoMusic;

	if (ConfMan.hasKey("gk3_path"))
		addSearchDirectory(ConfMan.get("gk3_path").c_str(), true);

	if (ConfMan.hasKey("gk3_sheep"))
		_startupSheep = ConfMan.get("gk3_sheep");

	if (ConfMan.hasKey("gk3_restore"))
		_startupLoadGame = ConfMan.get("gk3_restore");

	if (ConfMan.hasKey("gk3_restrack") && ConfMan.getBool("gk3_restrack"))
		_engineFlags |= 0x10000000;
}

void Gk3Engine::serializeGameEngineFields(Persist *persist, int version) {
	const uint32 defaultStartupFlags = 0;
	const uint32 defaultZeroUnsigned = 0;
	const double defaultTimeMultiplier = 0.0;
	const bool defaultFalse = false;

	persist->persistChannelDisableFlagsText("mStartupFlags", &_startupFlags, &defaultStartupFlags);
	persist->persistInstanceReference("mApp", (void **)&_app, ClassInfo::findByName("App"));
	Persist::persistBool(persist, "mIgnoreSceneChanged", &_ignoreSceneChanged, &defaultFalse);
	Persist::persistString(persist, "mStartupSheep", &_startupSheep);

	if (isDeveloperMode()) {
		Persist::persistValue(persist, "mBaseSystemTime", &_baseSystemTime, &defaultZeroUnsigned);
		Persist::persistDouble(persist, "mTimeMultiplier", &_timeMultiplier, &defaultTimeMultiplier);
	}

	Persist::persistBool(persist, "mMouseSmoothingEnabled", &_mouseSmoothingEnabled, &defaultFalse);
	Persist::persistBool(persist, "mMouseSmoothingAllowed", &_mouseSmoothingAllowed, &defaultFalse);
}

int32 Gk3Engine::getRasterizerChoiceCount() const {
	if (getHardwareRendererKind() != 0)
		return 2;

	return 1;
}

Common::String Gk3Engine::getRasterizerChoiceName(int32 index) const {
	if (index < 0 || index >= getRasterizerChoiceCount()) {
		warning("Gk3Engine::getRasterizerChoiceName(): index %d out of range", index);
		return Common::String();
	}

	if (index == 0)
		return "Software (original rasteriser)";

	return Common::String("Hardware (") + getHardwareRendererName(getHardwareRendererKind()) + ")";
}

int32 Gk3Engine::getRasterizerChoiceIndex() const {
	return _rasterizerChoiceIndex;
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

	getRegistry()->setDisplayConfig(index == 0 ? 1 : 2, size.x, size.y, config.fullScreen);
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
	return _frameBufferMBsHardware;
}

} // End of namespace Gk3
