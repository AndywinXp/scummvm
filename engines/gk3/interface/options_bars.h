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

#ifndef GK3_INTERFACE_OPTIONS_BARS_H
#define GK3_INTERFACE_OPTIONS_BARS_H

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Button;
class ClassInfo;
class Persist;
class RCBarData;
class SelectionDisplayBox;
class SpriteControl;
class ToggleButton;

class AdvancedGraphicsOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit AdvancedGraphicsOptionsBar(RefPtr<RCBarData> spec);
	explicit AdvancedGraphicsOptionsBar(int dynamicCtor);
	~AdvancedGraphicsOptionsBar() override;

	void hide() override;
	int onLeftClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onDisable(int time) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void show();
	void updateLodSlider();
	int dragLodSlider(int deltaX);
	int setSliderPosition(int x);
	int setSliderPercent(int percent);
	void toggleQualityPopup();
	void toggleLightingPopup();
	void onMipMappingToggled();
	void onInterpolationToggled();
	void onFilteringToggled();

	static int32 valueToLogPercent(float value);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AdvancedGraphicsOptionsBar *object, Persist *persist, int version);
	static AdvancedGraphicsOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void closeSelectionBox();

	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	StdDeque<SpriteControl *> _textSprites;
	SpriteControl _lodSliderKnob;
	LockedDragUtil _lockedDragUtil;
	TextControl _qualityText;
	TextControl _lightingText;
	ToggleButton *_mipMap;
	ToggleButton *_interpolation;
	ToggleButton *_triLinear;
	SelectionDisplayBox *_selectionBox;
};

class GameOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit GameOptionsBar(RefPtr<RCBarData> spec);
	explicit GameOptionsBar(int dynamicCtor);
	~GameOptionsBar() override;

	void hide() override;
	void onNotifyTarget(int code) override;

	void show();
	void onGlideToggled();
	void onCaptionsToggled();
	void refreshCaptionsButton();

	static void openControlsLayer();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GameOptionsBar *object, Persist *persist, int version);
	static GameOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	ToggleButton *_glide;
	ToggleButton *_captions;
};

class GraphicsOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit GraphicsOptionsBar(RefPtr<RCBarData> spec);
	explicit GraphicsOptionsBar(int dynamicCtor);
	~GraphicsOptionsBar() override;

	void moveTo(const Point *position) override;
	void hide() override;
	int onLeftClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onDisable(int time) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void show();
	void syncGammaSlider();
	float dragGammaSlider(int deltaX);
	float setSliderPosition(int x);
	void setSliderGamma(float gamma);
	void setDriverText(int32 choice);
	void setResolutionText(int32 width, int32 height);
	void toggleDriverPopup();
	void toggleResolutionPopup();
	void onIncrementalToggled();
	void toggleAdvancedPanel();

	static bool isResolutionAvailable(int32 width, int32 height);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GraphicsOptionsBar *object, Persist *persist, int version);
	static GraphicsOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void closeSelectionBox();

	AdvancedGraphicsOptionsBar _advancedGraphics;
	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	SpriteControl _incrementalText;
	LockedDragUtil _sliderDrag;
	TextControl _driverText;
	TextControl _resolutionText;
	SelectionDisplayBox *_selectionBox;
	SpriteControl *_slider;
	SpriteControl *_gammaText;
	ToggleButton *_incremental;
};

class SoundOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit SoundOptionsBar(RefPtr<RCBarData> spec);
	explicit SoundOptionsBar(int dynamicCtor);
	~SoundOptionsBar() override;

	void hide() override;
	int onLeftClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onDisable(int time) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void show();
	void updateSliders();
	void refreshControls();
	int dragSelectedSlider(int deltaX);
	int setSliderPosition(int index, int x);
	int setSliderPercent(int index, int percent);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SoundOptionsBar *object, Persist *persist, int version);
	static SoundOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	RefPtr<RCBarData> _spec;
	StdDeque<SpriteControl *> _sliders;
	LockedDragUtil _lockedDragUtil;
	ButtonArray _buttons;
	ToggleButton *_soundButtons[4];
	int _selected;
};

class AdvancedOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit AdvancedOptionsBar(RefPtr<RCBarData> spec);
	explicit AdvancedOptionsBar(int dynamicCtor);
	~AdvancedOptionsBar() override;

	void moveTo(const Point *position) override;
	void hide() override;
	void onNotifyTarget(int code) override;

	void show();
	void toggleSoundPanel();
	void toggleGraphicsPanel();
	void toggleGamePanel();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AdvancedOptionsBar *object, Persist *persist, int version);
	static AdvancedOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class OptionsBar;

	void moveButtonsToMouse();

	SoundOptionsBar _sound;
	GraphicsOptionsBar _graphics;
	GameOptionsBar _game;
	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
};

class OptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit OptionsBar(RefPtr<RCBarData> spec);
	explicit OptionsBar(int dynamicCtor);
	~OptionsBar() override;

	void moveTo(const Point *position) override;
	void hide() override;
	int onLeftClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onDisable(int time) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void refreshState();
	void refreshSoundControls();
	int dragVolumeSlider(int deltaX);
	int setSliderPosition(int x);
	int setSliderPercent(int percent);
	void toggleAdvancedPanel();

	static void openSaveGameLayer();
	static void openLoadGameLayer();
	static bool requestQuit();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(OptionsBar *object, Persist *persist, int version);
	static OptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	AdvancedOptionsBar _advanced;
	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	SpriteControl _volumeSlider;
	LockedDragUtil _sliderDrag;
	Button *_restore;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_OPTIONS_BARS_H
