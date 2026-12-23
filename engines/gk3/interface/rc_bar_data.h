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

#ifndef GK3_INTERFACE_RC_BAR_DATA_H
#define GK3_INTERFACE_RC_BAR_DATA_H

#include "common/str.h"

#include "gk3/base/rect.h"
#include "gk3/interface/button_spec.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Font;
class Persist;

class RCBarData {
public:
	RCBarData();
	explicit RCBarData(int dynamicCtor);
	~RCBarData();

	void loadLayout();
	void loadButtonSpecs(ConfigFile *config, ButtonSpec *begin, ButtonSpec *end, const char *const *names);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(RCBarData *object, Persist *persist, int version);
	static RCBarData *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	static const char *const rcBarButtonNames[11];
	static const char *const optionsBarButtonNames[4];
	static const char *const advancedOptionsBarButtonNames[3];
	static const char *const soundOptionsBarButtonNames[4];
	static const char *const graphicsOptionsBarButtonNames[4];
	static const char *const gameOptionsBarButtonNames[3];
	static const char *const advancedGraphicsOptionsBarButtonNames[5];

	Rect rect;
	int backSprite;
	int camBackSprite;
	int camLinkSprite;
	Font *statusFont;
	Rect scoreRect;
	Rect dayRect;
	Rect timeRect;
	Rect camRect;
	Point currInvPos;
	Point camLinkPos;
	Point dlgLinkPos;
	Point optLinkPos;
	Point advOptLinkPos;
	Point subOptLinkPos;
	Point camOffset;
	int optBackSprite;
	int optSliderSprite;
	Point optSliderMin;
	Point optSliderMax;
	Point soundGlobalSliderMin;
	Point soundSfxSliderMin;
	Point soundDialogueSliderMin;
	Point soundMusicSliderMin;
	Point soundNumSliderMin;
	Point soundGlobalSliderMax;
	Point soundSfxSliderMax;
	Point soundDialogueSliderMax;
	Point soundMusicSliderMax;
	Point soundNumSliderMax;
	Point gammaSliderMin;
	Point gammaSliderMax;
	Point mouseSliderMin;
	Point mouseSliderMax;
	Point detailSliderMin;
	Point detailSliderMax;
	int advOptBackSprite;
	int soundOptBackSprite;
	int gameOptBackSprite;
	int graphicsOptBackSprite;
	Point driverBoxPos;
	Point resolutionBoxPos;
	Point driverBoxSize;
	Point resolutionBoxSize;
	int incrementalEnabled;
	int incrementalDisabled;
	Point incrementalTextPos;
	int gammaTextDisabled;
	Point gammaTextPos;
	int advGraphOptBackSprite;
	Point advGraphOptQualBoxPos;
	Point advGraphOptLightingBoxPos;
	Point advGraphOptQualBoxSize;
	Point advGraphOptLightingBoxSize;
	int advGraphOptMipMapEnabled;
	int advGraphOptMipMapDisabled;
	Point advGraphOptMipMapTextPos;
	int advGraphOptInterpolationEnabled;
	int advGraphOptInterpolationDisabled;
	Point advGraphOptInterpolationTextPos;
	int advGraphOptFilteringEnabled;
	int advGraphOptFilteringDisabled;
	Point advGraphOptFilteringTextPos;
	int advGraphOptLODEnabled;
	int advGraphOptLODDisabled;
	Point advGraphOptLODTextPos;
	ButtonSpec rcButtons[11];
	ButtonSpec optionsButtons[4];
	ButtonSpec soundOptButtons[4];
	ButtonSpec advancedOptButtons[3];
	ButtonSpec graphicsOptButtons[4];
	ButtonSpec gameOptButtons[3];
	ButtonSpec advGraphOptButtons[5];
	Common::String cinematicEnable;
	Common::String cinematicDisable;

private:
	void initMembers();
	int loadSpriteKey(ConfigFile *config, const char *key);
	Point loadPointKey(ConfigFile *config, const char *key);
	Point loadSizeKey(ConfigFile *config, const char *key);
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_RC_BAR_DATA_H
