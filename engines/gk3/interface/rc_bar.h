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

#ifndef GK3_INTERFACE_RC_BAR_H
#define GK3_INTERFACE_RC_BAR_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/options_bars.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class FadingTextControl;
class Font;
class Layer;
class MouseTrap;
class Persist;
class RCBar;
class Thumbnail;
class Timer;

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
	static void operator delete(void *block);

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

class CameraBar : public ParentControl, public GNotifyTarget {
public:
	explicit CameraBar(RefPtr<RCBarData> spec);
	explicit CameraBar(int dynamicCtor);
	~CameraBar() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	int32 getAvailableAngleCount();
	void refreshThumbnails();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraBar *object, Persist *persist, int version);
	static CameraBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	RefPtr<RCBarData> _spec;
	Thumbnail *_thumbs[6];
	Common::Array<Common::String> _cameraAngles;
	int32 _numCameras;
};

class RCBarPopper : public EventHandler, public GNotifyTarget {
public:
	RCBarPopper();
	explicit RCBarPopper(int dynamicCtor);
	~RCBarPopper() override;

	void onEnable(int time) override;
	void onDisable(int time) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	void onNotifyTarget(int id) override;

	RCBar *getRCBar();
	void createRCBar(const Point *point);
	void destroyRCBar();
	void showStatusText();
	void removeStatusText();

	static RCBarPopper *getInstance();
	static bool hasInstance();
	static void destroyInstance();

	void serializeFields(Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static void serializeFieldsCallback(RCBarPopper *object, Persist *persist, int version);
	static RCBarPopper *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	RefPtr<RCBarData> _spec;
	uint32 _statusState;
	RCBar *_rcBar;
	FadingTextControl *_status;
	Timer *_timer;
	Layer *_statusLayer;
};

class ButtonPtrArray : public PtrArray {
public:
	ButtonPtrArray();
	~ButtonPtrArray() override;

	void deleteItem(void *item) override;
};

class RCBar : public ParentControl, public GNotifyTarget {
public:
	RCBar(RefPtr<RCBarData> spec, const Point *point);
	explicit RCBar(int dynamicCtor);
	~RCBar() override;

	void onEnable(int time) override;
	void onDisable(int time) override;
	void onGameProgressEvent(int value) override;
	int onLeftDown(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void setRect(const Rect *rect) override;
	void onNotifyTarget(int code) override;

	void hideMouseTrap();
	void showMouseTrap();
	void bringToFront();
	void initStatusTexts();
	void updateStatusTexts();
	void createButtons();
	void createCurrentItemButton();
	void addButton(int index, bool enabled);
	void setRectMovingChildren(const Rect *rect);
	void toggleCameraBar();
	void openInventory();
	void closeInventory();
	void exitLayer();
	void toggleOptions();
	void collapse();
	void useCurrentItem();

	OptionsBar *getOptionsBar() { return &_options; }

	static bool isBusy();
	static bool hasDialogueMgr();
	static void openGameHelp();
	static void toggleCinematics();
	static void showHint();
	static void playRadioButton();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(RCBar *object, Persist *persist, int version);
	static RCBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void postPopperClose();

	OptionsBar _options;
	RefPtr<RCBarData> _spec;
	Layer *_owningLayer;
	int _topLayer;
	TextControl _scoreText;
	TextControl _dayText;
	TextControl _timeText;
	ButtonPtrArray _buttons;
	Button *_cameraButton;
	Button *_cinematicButton;
	Button *_gameHelpButton;
	Button *_inventoryButton;
	Button *_radioButton;
	Button *_hintButton;
	Button *_optionsButton;
	Button _currentItemButton;
	SpriteControl _cameraBarBack;
	CameraBar _cameraBar;
	bool _cameraBarDirty;
	MouseTrap *_trap;
	MoveResizeUtil _moveResize;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_RC_BAR_H
