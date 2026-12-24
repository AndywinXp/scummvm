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
#include "common/system.h"
#include "common/textconsole.h"
#include "common/translation.h"
#include "common/util.h"

#include "graphics/font.h"

#include "gui/gui-manager.h"
#include "gui/ThemeEval.h"
#include "gui/widget.h"
#include "gui/widgets/popup.h"

#include "gk3/gk3.h"
#include "gk3/metaengine.h"
#include "gk3/config/config_file.h"
#include "gk3/config/static_config.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/display_config.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/options_bar.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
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

int Gk3Engine::mapVolumeFromConfig(const char *key, int enginePercent, bool startup) {
	if (startup && !ConfMan.hasKey(key)) {
		ConfMan.setInt(key, Registry::mixerVolumeFromPercent(enginePercent));
		_soundConfigDirty = true;
		return enginePercent;
	}

	return Registry::percentFromMixerVolume(ConfMan.getInt(key));
}

bool Gk3Engine::mapFlagFromConfig(const char *key, bool engineValue, bool inverted, bool startup) {
	if (startup && !ConfMan.hasKey(key)) {
		ConfMan.setBool(key, inverted ? !engineValue : engineValue);
		_soundConfigDirty = true;
		return engineValue;
	}

	bool value = ConfMan.getBool(key);

	return inverted ? !value : value;
}

void Gk3Engine::applySoundConfig(bool startup) {
	int music = mapVolumeFromConfig("music_volume", _registry->getMusicVolume(), startup);
	int sfx = mapVolumeFromConfig("sfx_volume", _registry->getSfxVolume(), startup);
	int dialogue = mapVolumeFromConfig("speech_volume", _registry->getDialogueVolume(), startup);
	bool musicEnabled = mapFlagFromConfig("music_mute", _registry->getMusicSoundEnabled(), true, startup);
	bool sfxEnabled = mapFlagFromConfig("sfx_mute", _registry->getSfxSoundEnabled(), true, startup);
	bool dialogueEnabled = mapFlagFromConfig("speech_mute", _registry->getDialogueSoundEnabled(), true, startup);
	bool captions = mapFlagFromConfig("subtitles", _registry->getCaptions(), false, startup);

	if (startup) {
		if (music != _registry->getMusicVolume())
			_registry->setMusicVolume(music);

		if (sfx != _registry->getSfxVolume()) {
			_registry->setSfxVolume(sfx);
			_registry->setAmbientVolume(sfx);
		}

		if (dialogue != _registry->getDialogueVolume())
			_registry->setDialogueVolume(dialogue);

		if (musicEnabled != _registry->getMusicSoundEnabled())
			_registry->setMusicSoundEnabled(musicEnabled);

		if (sfxEnabled != _registry->getSfxSoundEnabled()) {
			_registry->setSfxSoundEnabled(sfxEnabled);
			_registry->setAmbientSoundEnabled(sfxEnabled);
		}

		if (dialogueEnabled != _registry->getDialogueSoundEnabled())
			_registry->setDialogueSoundEnabled(dialogueEnabled);

		if (captions != _registry->getCaptions())
			_registry->setCaptions(captions);

		_syncedMusicVolume = music;
		_syncedSfxVolume = sfx;
		_syncedDialogueVolume = dialogue;
		_syncedMusicEnabled = musicEnabled;
		_syncedSfxEnabled = sfxEnabled;
		_syncedDialogueEnabled = dialogueEnabled;
		_syncedCaptions = captions;
		return;
	}

	if (music != _syncedMusicVolume) {
		_syncedMusicVolume = music;
		_registry->setMusicVolume(music);
		setChannelVolume(kChannelMusic, music);
	}

	if (sfx != _syncedSfxVolume) {
		_syncedSfxVolume = sfx;
		_registry->setSfxVolume(sfx);
		_registry->setAmbientVolume(sfx);
		setChannelVolume(kChannelSfx | kChannelAmbient, sfx);
	}

	if (dialogue != _syncedDialogueVolume) {
		_syncedDialogueVolume = dialogue;
		_registry->setDialogueVolume(dialogue);
		setChannelVolume(kChannelDialogue, dialogue);
	}

	if (musicEnabled != _syncedMusicEnabled) {
		_syncedMusicEnabled = musicEnabled;
		_registry->setMusicSoundEnabled(musicEnabled);
		setChannelEnabled(kChannelMusic, musicEnabled);
	}

	if (sfxEnabled != _syncedSfxEnabled) {
		_syncedSfxEnabled = sfxEnabled;
		_registry->setSfxSoundEnabled(sfxEnabled);
		_registry->setAmbientSoundEnabled(sfxEnabled);
		setChannelEnabled(kChannelSfx | kChannelAmbient, sfxEnabled);
	}

	if (dialogueEnabled != _syncedDialogueEnabled) {
		_syncedDialogueEnabled = dialogueEnabled;
		_registry->setDialogueSoundEnabled(dialogueEnabled);
		setChannelEnabled(kChannelDialogue, dialogueEnabled);
	}

	if (captions != _syncedCaptions) {
		_syncedCaptions = captions;
		_registry->setCaptions(captions);

		if (hasCaptionMgr())
			_app->getLayerMgr()->getCaptionMgr()->setCaptionsEnabled(captions);
	}
}

void Gk3Engine::applyMixerSettings() {
	bool mute = ConfMan.getBool("mute");

	for (int type = Audio::Mixer::kPlainSoundType; type <= Audio::Mixer::kSpeechSoundType; type++) {
		_mixer->muteSoundType((Audio::Mixer::SoundType)type, mute);
		_mixer->setVolumeForSoundType((Audio::Mixer::SoundType)type, Audio::Mixer::kMaxMixerVolume);
	}
}

void Gk3Engine::refreshSoundControls() {
	if (!_rcBarPopper)
		return;

	RCBar *bar = _rcBarPopper->getRCBar();

	if (bar)
		bar->getOptionsBar()->refreshSoundControls();
}

void Gk3Engine::syncSoundSettings() {
	if (_soundSyncActive || !_soundMgr)
		return;

	_soundSyncActive = true;
	applySoundConfig(false);
	applyMixerSettings();
	refreshSoundControls();
	_soundSyncActive = false;
}

void Gk3Engine::mirrorChannelVolume(uint32 channelMask, int percent) {
	if (_soundSyncActive)
		return;

	int volume = Registry::mixerVolumeFromPercent(percent);

	if ((channelMask & (kChannelSfx | kChannelAmbient)) != 0 && percent != _syncedSfxVolume) {
		_syncedSfxVolume = percent;
		ConfMan.setInt("sfx_volume", volume);
		_soundConfigDirty = true;
	}

	if ((channelMask & kChannelDialogue) != 0 && percent != _syncedDialogueVolume) {
		_syncedDialogueVolume = percent;
		ConfMan.setInt("speech_volume", volume);
		_soundConfigDirty = true;
	}

	if ((channelMask & kChannelMusic) != 0 && percent != _syncedMusicVolume) {
		_syncedMusicVolume = percent;
		ConfMan.setInt("music_volume", volume);
		_soundConfigDirty = true;
	}
}

void Gk3Engine::mirrorChannelEnabled(uint32 channelMask, bool enabled) {
	if (_soundSyncActive)
		return;

	if ((channelMask & (kChannelSfx | kChannelAmbient)) != 0 && enabled != _syncedSfxEnabled) {
		_syncedSfxEnabled = enabled;
		ConfMan.setBool("sfx_mute", !enabled);
		_soundConfigDirty = true;
	}

	if ((channelMask & kChannelDialogue) != 0 && enabled != _syncedDialogueEnabled) {
		_syncedDialogueEnabled = enabled;
		ConfMan.setBool("speech_mute", !enabled);
		_soundConfigDirty = true;
	}

	if ((channelMask & kChannelMusic) != 0 && enabled != _syncedMusicEnabled) {
		_syncedMusicEnabled = enabled;
		ConfMan.setBool("music_mute", !enabled);
		_soundConfigDirty = true;
	}

	flushSoundConfig();
}

void Gk3Engine::mirrorCaptions(bool enabled) {
	if (_soundSyncActive)
		return;

	if (enabled != _syncedCaptions) {
		_syncedCaptions = enabled;
		ConfMan.setBool("subtitles", enabled);
		_soundConfigDirty = true;
	}

	flushSoundConfig();
}

void Gk3Engine::flushSoundConfig() {
	if (!_soundConfigDirty)
		return;

	_soundConfigDirty = false;
	ConfMan.flushToDisk();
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
	applySoundConfig(true);
	applyMixerSettings();
	flushSoundConfig();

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

	if (!ConfMan.hasKey("gk3_restore") && ConfMan.getInt("save_slot") >= 0) {
		Common::String target = ConfMan.getActiveDomainName();
		Common::String fileName = Gk3MetaEngine::getFileOfSlot(target, ConfMan.getInt("save_slot"));

		if (fileName.empty())
			warning("Gk3Engine::applyCommandLine(): no saved game in slot %d", ConfMan.getInt("save_slot"));
		else
			_startupLoadGame = fileName.substr(target.size() + 1);
	}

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

int32 Gk3Engine::getResolutionCount() {
	return (int32)ARRAYSIZE(kResolutionWidths);
}

Point Gk3Engine::getResolution(int32 index) {
	if (index < 0 || index >= getResolutionCount()) {
		warning("Gk3Engine::getResolution(): index %d out of range", index);
		return Point(0, 0);
	}

	return Point(kResolutionWidths[index], kResolutionHeights[index]);
}

void Gk3Engine::selectResolution(int32 width, int32 height) {
	DisplayConfig config = getRegistry()->getDisplayConfig();

	ConfMan.setBool("native_resolution", false);
	getRegistry()->setDisplayConfig(config.rendererType, width, height, config.fullScreen);
	postRestartMessage();
}

int32 Gk3Engine::getFrameBufferMegabytes() const {
	return _frameBufferMBsHardware;
}

enum {
	kGammaChangedCmd = 'GK01',
	kLodChangedCmd = 'GK02'
};

enum {
	kRenderingSoftware = 0,
	kRenderingTinyGL = 1,
	kRenderingOpenGL = 2
};

enum {
	kGammaSliderMin = 50,
	kGammaSliderMax = 258,
	kLodSliderMax = 100
};

static int getIntOption(const char *key, const Common::String &domain, int defaultValue) {
	if (!ConfMan.hasKey(key, domain))
		return defaultValue;

	return ConfMan.getInt(key, domain);
}

static bool getBoolOption(const char *key, const Common::String &domain, bool defaultValue) {
	if (!ConfMan.hasKey(key, domain))
		return defaultValue;

	return ConfMan.getBool(key, domain);
}

static Common::String getStringOption(const char *key, const Common::String &domain) {
	if (!ConfMan.hasKey(key, domain))
		return Common::String();

	return ConfMan.get(key, domain);
}

static int getHardwareRenderingChoice(const Common::String &renderer) {
#if defined(USE_OPENGL_GAME) && defined(USE_TINYGL)
	return renderer.equalsIgnoreCase("tinygl") ? kRenderingTinyGL : kRenderingOpenGL;
#elif defined(USE_OPENGL_GAME)
	(void)renderer;
	return kRenderingOpenGL;
#elif defined(USE_TINYGL)
	(void)renderer;
	return kRenderingTinyGL;
#else
	(void)renderer;
	return kRenderingSoftware;
#endif
}

class LauncherOptionsWidget : public GUI::OptionsContainerWidget {
public:
	LauncherOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &domain);

	void load() override;
	bool save() override;
	void handleCommand(GUI::CommandSender *sender, uint32 cmd, uint32 data) override;

private:
	void defineLayout(GUI::ThemeEval &layouts, const Common::String &layoutName, const Common::String &overlayedLayout) const override;

	void updateGammaLabel();
	void updateLodLabel();

	GUI::PopUpWidget *_renderingPopUp;
	GUI::PopUpWidget *_resolutionPopUp;
	GUI::SliderWidget *_gammaSlider;
	GUI::StaticTextWidget *_gammaValue;
	GUI::CheckboxWidget *_mipMapping;
	GUI::CheckboxWidget *_trilinearFiltering;
	GUI::CheckboxWidget *_interpolation;
	GUI::PopUpWidget *_qualityPopUp;
	GUI::PopUpWidget *_lightingPopUp;
	GUI::SliderWidget *_lodSlider;
	GUI::StaticTextWidget *_lodValue;
	GUI::CheckboxWidget *_smoothCamera;
	GUI::CheckboxWidget *_developerMode;
};

LauncherOptionsWidget::LauncherOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &domain) : OptionsContainerWidget(boss, name, "Gk3GameOptionsDialog", domain) {
	GUI::StaticTextWidget *text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.GraphicsLabel", _("Graphics:"));

	text->setAlign(Graphics::kTextAlignStart);

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.RenderingLabel", _("Rasterizer:"), _("Software uses the original software rasterizer. Hardware uses the 3D renderer selected here."));
	text->setAlign(Graphics::kTextAlignStart);

	_renderingPopUp = new GUI::PopUpWidget(widgetsBoss(), "Gk3GameOptionsDialog.Rendering", _("Software uses the original software rasterizer. Hardware uses the 3D renderer selected here."));
	_renderingPopUp->appendEntry(_("Software"), kRenderingSoftware);
#if defined(USE_TINYGL)
	_renderingPopUp->appendEntry(_("Hardware (TinyGL)"), kRenderingTinyGL);
#endif
#if defined(USE_OPENGL_GAME)
	_renderingPopUp->appendEntry(_("Hardware (OpenGL)"), kRenderingOpenGL);
#endif

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.ResolutionLabel", _("Resolution:"));
	text->setAlign(Graphics::kTextAlignStart);

	_resolutionPopUp = new GUI::PopUpWidget(widgetsBoss(), "Gk3GameOptionsDialog.Resolution", _("Native follows the size of the window, which can be resized freely (4:3). It only works with the Hardware (OpenGL) rasterizer."));

	for (int32 i = 0; i < Gk3Engine::getResolutionCount(); i++) {
		Point size = Gk3Engine::getResolution(i);

		_resolutionPopUp->appendEntry(Common::String::format("%d x %d", size.x, size.y), i);
	}

	_resolutionPopUp->appendEntry(_("Native"), Gk3Engine::getResolutionCount());

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.GammaLabel", _("Gamma:"), _("Brightness of the picture. 1.00 leaves the colors unchanged."));
	text->setAlign(Graphics::kTextAlignStart);

	_gammaSlider = new GUI::SliderWidget(widgetsBoss(), "Gk3GameOptionsDialog.Gamma", _("Brightness of the picture. 1.00 leaves the colors unchanged."), kGammaChangedCmd);
	_gammaSlider->setMinValue(kGammaSliderMin);
	_gammaSlider->setMaxValue(kGammaSliderMax);
	_gammaValue = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.GammaValue", Common::String("1.00"));
	_gammaValue->setAlign(Graphics::kTextAlignStart);

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.AdvancedLabel", _("Advanced graphics:"));
	text->setAlign(Graphics::kTextAlignStart);

	_mipMapping = new GUI::CheckboxWidget(widgetsBoss(), "Gk3GameOptionsDialog.MipMapping", _("Mipmapping"), _("Use smaller versions of the textures for distant surfaces."));
	_trilinearFiltering = new GUI::CheckboxWidget(widgetsBoss(), "Gk3GameOptionsDialog.Filtering", _("Trilinear filtering"), _("Blend between the mipmap levels of a texture."));
	_interpolation = new GUI::CheckboxWidget(widgetsBoss(), "Gk3GameOptionsDialog.Interpolation", _("Animation interpolation"), _("Interpolate between the frames of the animations."));

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.QualityLabel", _("Texture quality:"));
	text->setAlign(Graphics::kTextAlignStart);

	_qualityPopUp = new GUI::PopUpWidget(widgetsBoss(), "Gk3GameOptionsDialog.Quality");
	_qualityPopUp->appendEntry(_("Low"), 0);
	_qualityPopUp->appendEntry(_("Medium"), 1);
	_qualityPopUp->appendEntry(_("High"), 2);

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.LightingLabel", _("Lighting quality:"));
	text->setAlign(Graphics::kTextAlignStart);

	_lightingPopUp = new GUI::PopUpWidget(widgetsBoss(), "Gk3GameOptionsDialog.Lighting", _("Low: no lighting. Medium: lightmaps on the scenery. High: lightmaps and lighting on the models."));
	_lightingPopUp->appendEntry(_("Low"), 0);
	_lightingPopUp->appendEntry(_("Medium"), 1);
	_lightingPopUp->appendEntry(_("High"), 2);

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.LodLabel", _("Model detail:"), _("Distance at which the models switch to simpler versions."));
	text->setAlign(Graphics::kTextAlignStart);

	_lodSlider = new GUI::SliderWidget(widgetsBoss(), "Gk3GameOptionsDialog.Lod", _("Distance at which the models switch to simpler versions."), kLodChangedCmd);
	_lodSlider->setMinValue(0);
	_lodSlider->setMaxValue(kLodSliderMax);
	_lodValue = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.LodValue", Common::String("100%"));
	_lodValue->setAlign(Graphics::kTextAlignStart);

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.ControlsLabel", _("Controls:"));
	text->setAlign(Graphics::kTextAlignStart);

	_smoothCamera = new GUI::CheckboxWidget(widgetsBoss(), "Gk3GameOptionsDialog.SmoothCamera", _("Smoother camera controls"), _("Scale the keyboard camera movement by the elapsed time so that it is slower and smoother than the per-frame steps of the original."));

	text = new GUI::StaticTextWidget(widgetsBoss(), "Gk3GameOptionsDialog.DeveloperLabel", _("Developer:"));
	text->setAlign(Graphics::kTextAlignStart);

	_developerMode = new GUI::CheckboxWidget(widgetsBoss(), "Gk3GameOptionsDialog.DeveloperMode", _("Developer mode"), _("Enable the developer tools of the debug build: console, Construction Mode and debug keys. Saved games are written in the debug format and may not be compatible with the original game. A warning is shown at every start."));
}

void LauncherOptionsWidget::defineLayout(GUI::ThemeEval &layouts, const Common::String &layoutName, const Common::String &overlayedLayout) const {
	int baseScale = g_gui.xmlEval()->getVar("Globals.Line.Height", 16);

	layouts.addDialog(layoutName, overlayedLayout);
	layouts.addLayout(GUI::ThemeLayout::kLayoutVertical).addPadding(0, 0, 0, 0);

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 4, 2)
		.addWidget("GraphicsLabel", "OptionsLabel", baseScale * 12, baseScale)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutVertical).addPadding(baseScale, 0, 0, 0);

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0)
		.addWidget("RenderingLabel", "OptionsLabel")
		.addWidget("Rendering", "PopUp", baseScale * 10)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0)
		.addWidget("ResolutionLabel", "OptionsLabel")
		.addWidget("Resolution", "PopUp", baseScale * 10)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0)
		.addWidget("GammaLabel", "OptionsLabel")
		.addWidget("Gamma", "SliderWidget", baseScale * 10)
		.addWidget("GammaValue", "StaticTextWidget", baseScale * 3)
		.closeLayout();

	layouts.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 12, 2)
		.addWidget("AdvancedLabel", "OptionsLabel", baseScale * 12, baseScale)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutVertical).addPadding(baseScale, 0, 0, 0);

	layouts.addWidget("MipMapping", "Checkbox");
	layouts.addWidget("Filtering", "Checkbox");
	layouts.addWidget("Interpolation", "Checkbox");

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0)
		.addWidget("QualityLabel", "OptionsLabel")
		.addWidget("Quality", "PopUp", baseScale * 10)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0)
		.addWidget("LightingLabel", "OptionsLabel")
		.addWidget("Lighting", "PopUp", baseScale * 10)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0)
		.addWidget("LodLabel", "OptionsLabel")
		.addWidget("Lod", "SliderWidget", baseScale * 10)
		.addWidget("LodValue", "StaticTextWidget", baseScale * 3)
		.closeLayout();

	layouts.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 12, 2)
		.addWidget("ControlsLabel", "OptionsLabel", baseScale * 12, baseScale)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutVertical).addPadding(baseScale, 0, 0, 0)
		.addWidget("SmoothCamera", "Checkbox")
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 12, 2)
		.addWidget("DeveloperLabel", "OptionsLabel", baseScale * 12, baseScale)
		.closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutVertical).addPadding(baseScale, 0, 0, 0)
		.addWidget("DeveloperMode", "Checkbox")
		.closeLayout();

	layouts.closeLayout().closeDialog();
}

void LauncherOptionsWidget::updateGammaLabel() {
	int value = _gammaSlider->getValue();

	_gammaValue->setLabel(Common::String::format("%d.%02d", value / 100, value % 100));
}

void LauncherOptionsWidget::updateLodLabel() {
	_lodValue->setLabel(Common::String::format("%d%%", _lodSlider->getValue()));
}

void LauncherOptionsWidget::handleCommand(GUI::CommandSender *sender, uint32 cmd, uint32 data) {
	switch (cmd) {
	case kGammaChangedCmd:
		updateGammaLabel();
		break;
	case kLodChangedCmd:
		updateLodLabel();
		break;
	default:
		OptionsContainerWidget::handleCommand(sender, cmd, data);
		break;
	}
}

void LauncherOptionsWidget::load() {
	int rendering = kRenderingSoftware;

	if (getStringOption("rasterizer", _domain).equalsIgnoreCase("hardware"))
		rendering = getHardwareRenderingChoice(getStringOption("renderer", _domain));

	_renderingPopUp->setSelectedTag(rendering);

	int resolution = 0;
	int width = getIntOption("screen_width", _domain, 0);

	for (int32 i = 0; i < Gk3Engine::getResolutionCount(); i++) {
		if (Gk3Engine::getResolution(i).x == width)
			resolution = i;
	}

	if (getBoolOption("native_resolution", _domain, false))
		resolution = Gk3Engine::getResolutionCount();

	_resolutionPopUp->setSelectedTag(resolution);

	float gamma = 1.0f;
	Common::String gammaText = getStringOption("gamma", _domain);

	if (!gammaText.empty())
		Gk3Engine::fromString(gammaText.c_str(), &gamma);

	int gammaValue = (int)(gamma * 100.0f + 0.5f);

	if (gammaValue < kGammaSliderMin)
		gammaValue = kGammaSliderMin;

	if (gammaValue > kGammaSliderMax)
		gammaValue = kGammaSliderMax;

	_gammaSlider->setValue(gammaValue);
	updateGammaLabel();

	_mipMapping->setState(getBoolOption("mip_mapping", _domain, true));
	_trilinearFiltering->setState(getBoolOption("trilinear_filtering", _domain, true));
	_interpolation->setState(getBoolOption("interpolation", _domain, true));

	int quality = 2;
	Common::String qualityText = getStringOption("surface_quality", _domain);

	if (qualityText.equalsIgnoreCase("Low"))
		quality = 0;
	else if (qualityText.equalsIgnoreCase("Medium"))
		quality = 1;

	_qualityPopUp->setSelectedTag(quality);

	int sceneMode = 4;
	int modelMode = 5;

	Gk3Engine::parseSceneShadeMode(getStringOption("scene_shade_mode", _domain).c_str(), &sceneMode);
	Gk3Engine::parseModelShadeMode(getStringOption("model_shade_mode", _domain).c_str(), &modelMode);

	int lighting = 2;

	if (sceneMode == 3 && modelMode == 3)
		lighting = 0;
	else if (sceneMode == 4 && modelMode == 3)
		lighting = 1;

	_lightingPopUp->setSelectedTag(lighting);

	int lod = getIntOption("lod", _domain, kLodSliderMax);

	if (lod < 0)
		lod = 0;

	if (lod > kLodSliderMax)
		lod = kLodSliderMax;

	_lodSlider->setValue(lod);
	updateLodLabel();

	_smoothCamera->setState(getBoolOption("smooth_camera", _domain, true));
	_developerMode->setState(getBoolOption("developer_mode", _domain, false));
}

bool LauncherOptionsWidget::save() {
	uint32 rendering = _renderingPopUp->getSelectedTag();

	if (rendering == kRenderingSoftware) {
		ConfMan.set("rasterizer", "software", _domain);
	} else {
		ConfMan.set("rasterizer", "hardware", _domain);
		ConfMan.set("renderer", rendering == kRenderingOpenGL ? "opengl" : "tinygl", _domain);
	}

	int32 resolution = (int32)_resolutionPopUp->getSelectedTag();

	if (resolution == Gk3Engine::getResolutionCount()) {
		ConfMan.setBool("native_resolution", true, _domain);
	} else {
		Point size = Gk3Engine::getResolution(resolution);

		ConfMan.setBool("native_resolution", false, _domain);
		ConfMan.setInt("screen_width", size.x, _domain);
		ConfMan.setInt("screen_height", size.y, _domain);
	}

	ConfMan.set("gamma", Gk3Engine::toString((float)_gammaSlider->getValue() / 100.0f), _domain);

	ConfMan.setBool("mip_mapping", _mipMapping->getState(), _domain);
	ConfMan.setBool("trilinear_filtering", _trilinearFiltering->getState(), _domain);
	ConfMan.setBool("interpolation", _interpolation->getState(), _domain);

	static const char *const qualityNames[3] = { "Low", "Medium", "High" };

	ConfMan.set("surface_quality", qualityNames[_qualityPopUp->getSelectedTag()], _domain);

	int sceneMode = 4;
	int modelMode = 5;

	if (_lightingPopUp->getSelectedTag() == 0) {
		sceneMode = 3;
		modelMode = 3;
	} else if (_lightingPopUp->getSelectedTag() == 1) {
		modelMode = 3;
	}

	ConfMan.set("scene_shade_mode", Gk3Engine::sceneShadeModeToString(sceneMode), _domain);
	ConfMan.set("model_shade_mode", Gk3Engine::modelShadeModeToString(modelMode), _domain);
	ConfMan.setInt("lod", _lodSlider->getValue(), _domain);
	ConfMan.setBool("smooth_camera", _smoothCamera->getState(), _domain);
	ConfMan.setBool("developer_mode", _developerMode->getState(), _domain);
	return true;
}

GUI::OptionsContainerWidget *createLauncherOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &domain) {
	return new LauncherOptionsWidget(boss, name, domain);
}

} // End of namespace Gk3
