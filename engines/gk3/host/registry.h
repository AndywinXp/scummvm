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

#ifndef GK3_HOST_REGISTRY_H
#define GK3_HOST_REGISTRY_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"

namespace Gk3 {

class ClassInfo;
class DisplayConfig;

class Registry {
public:
	Registry();
	virtual ~Registry();

	char getLanguageLetter() const;
	bool isFirstRun() const;
	int32 getRunCount() const;
	void incrementRunCount();

	bool getSoundEnabled() const;
	bool getSfxSoundEnabled() const;
	bool getAmbientSoundEnabled() const;
	bool getDialogueSoundEnabled() const;
	bool getMusicSoundEnabled() const;
	void setSoundEnabled(bool enabled);
	void setSfxSoundEnabled(bool enabled);
	void setAmbientSoundEnabled(bool enabled);
	void setDialogueSoundEnabled(bool enabled);
	void setMusicSoundEnabled(bool enabled);

	int getVolume() const;
	int getSfxVolume() const;
	int getAmbientVolume() const;
	int getDialogueVolume() const;
	int getMusicVolume() const;
	void setVolume(int volume);
	void setSfxVolume(int volume);
	void setAmbientVolume(int volume);
	void setDialogueVolume(int volume);
	void setMusicVolume(int volume);
	static int percentFromMixerVolume(int mixerVolume);
	static int mixerVolumeFromPercent(int percent);

	int getSoundDataRate() const;
	int getSoundMax() const;
	void setSoundMax(int value);
	int getSoundMax3D() const;

	static int getKeyBindingNameId(int index);
	static const char *getKeyBindingName(int index);
	int getKeyBinding(int index) const;
	void setKeyBinding(int index, byte value);

	int getCdSpinDownTime() const;
	bool getAllowNetPath() const;
	bool getFastSpinDown() const;
	Common::String getScreenShotPath() const;

	DisplayConfig getDisplayConfig() const;
	void setDisplayConfig(int type, int width, int height, bool fullScreen);
	Point getStartPosition() const;

	int getAnimationFps() const;
	bool getSmoothMouse() const;
	bool getCameraGlide() const;
	void setCameraGlide(bool value);
	bool getCaptions() const;
	void setCaptions(bool value);
	bool getCinematics() const;
	void setCinematics(bool value);

	int32 getMaxMemoryUsage() const;
	int getMaxHwSurfaceMemoryUsage() const;
	int getMaxSwSurfaceMemoryUsage() const;
	int getMaxSwCacheMemoryUsage() const;
	float getAspectRatio() const;
	int getStretchState() const;

	bool getIncrementalRendering() const;
	void setIncrementalRendering(bool value);
	bool getMipMapping() const;
	void setMipMapping(bool value);
	bool getInterpolation() const;
	void setInterpolation(bool value);
	bool getTrilinearFiltering() const;
	void setTrilinearFiltering(bool value);
	int getMaxAnisotropyLevel() const;
	float getGamma() const;
	void setGamma(float value);
	int getLod() const;
	void setLod(int value);
	int getSurfaceQuality() const;
	void setSurfaceQuality(int value);
	int getSceneShadeMode() const;
	void setSceneShadeMode(int value);
	int getModelShadeMode() const;
	void setModelShadeMode(int value);

	int getInt(const char *section, const char *valueName, int defaultValue) const;
	bool getBool(const char *section, const char *valueName, bool defaultValue) const;
	Common::String getString(const char *section, const char *valueName, const char *defaultValue) const;

	int getGEngineDebugFlags(int defaultFlags) const;
	void loadDebugFlags();

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static const int32 kWindowCoordinateCenter;
	static const int32 kWindowCoordinateDefault;

	static Common::String makeKeyName(const char *section, const char *valueName);
	static Common::String makeBindingKeyName(const char *valueName);
	static int32 parseWindowCoordinate(const char *text);

	Common::String getRendererSection(const char *section) const;

	void setInt(const char *section, const char *valueName, int value);
	void setBool(const char *section, const char *valueName, bool value);
	void setString(const char *section, const char *valueName, const Common::String &value);
};

} // End of namespace Gk3

#endif // GK3_HOST_REGISTRY_H
