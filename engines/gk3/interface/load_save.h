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

#ifndef GK3_INTERFACE_LOAD_SAVE_H
#define GK3_INTERFACE_LOAD_SAVE_H

#include "common/array.h"
#include "common/str-array.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/screen_box.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/scroll_controls.h"

namespace Gk3 {

class ClassInfo;
class ColorControl;
class GameHelpText;
class Persist;
class Plate;
class SaveGameLayer;
class ScrollBar;

class ProgressScreen : public GScreenBox {
public:
	ProgressScreen();
	~ProgressScreen() override;

	void setProgress(float progress);
	void setSlider(int handle, const Rect *rect);

private:
	int32 _lastFillWidth;
	int _sliderSprite;
	Rect _sliderSourceRect;
	Rect _sliderDestRect;
	bool _stretchSlider;
};

class CountedProgressScreen : public ProgressScreen {
public:
	CountedProgressScreen();
	~CountedProgressScreen() override;

	void setTotal(int32 total);
	void advance(int32 steps);

private:
	int32 _count;
	int32 _lastDrawnCount;
	int32 _total;
};

class LoadSaveEntry {
public:
	LoadSaveEntry() : descriptionText(nullptr), timeblockText(nullptr), score(0), scoreText(nullptr), thumbnail(0), fileTime(0) {}

	Common::String fileName;
	Common::String description;
	GameHelpText *descriptionText;
	Common::String dayTime;
	GameHelpText *timeblockText;
	int32 score;
	GameHelpText *scoreText;
	int thumbnail;
	uint64 fileTime;
};

class LoadSaveLayer : public Layer, public ScrollTarget, public GNotifyTarget {
public:
	explicit LoadSaveLayer(int mode);
	LoadSaveLayer(int dynamicCtor, bool persistTag);
	~LoadSaveLayer() override;

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onNotifyTarget(int code) override;
	void onEvent(int id) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onScroll(int position) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onKeyDown(int key, int modifiers) override;

	virtual void selectEntry(int index);
	virtual void loadSelected() = 0;

	void layoutForScreen();
	void addBorder(const Rect *rect);
	void resetLayout();
	void scrollToAndSelect(int index);

	static bool anySaveGameExists();
	static Common::StringArray listSaveFiles();
	static void showSaveLoadError(int errorCode, bool saving);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LoadSaveLayer *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int _mode;
	Button _exitButton;
	Button _actionButton;
	Rect _columnRects[3];
	ScrollBar *_scrollBar;
	Common::Array<LoadSaveEntry> _entries;
	int32 _entryCount;
	ColorControl *_backgrounds[3];
	int32 _lineExtra;
	SpriteControl _thumbnail;
	Common::Array<ColorControl *> _borders;
	int32 _selectedNum;
	int32 _firstVisible;
	int32 _lastVisible;
	bool _keyboardMovement;
};

class LoadGameLayer : public LoadSaveLayer {
public:
	LoadGameLayer();
	explicit LoadGameLayer(int dynamicCtor);
	~LoadGameLayer() override;

	void loadSelected() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LoadGameLayer *object, Persist *persist, int version);
	static LoadGameLayer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class LSRLayer : public Layer, public GNotifyTarget {
public:
	LSRLayer();
	explicit LSRLayer(int dynamicCtor);
	~LSRLayer() override;

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onLayerOpening(Layer *layer, Layer *other) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	int onKeyDown(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;

	void turnPage(bool previous);
	void showPage(int page);

	static Point *getExitButtonPosition(Point *position);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LSRLayer *object, Persist *persist, int version);
	static LSRLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	Point _origin;
	ColorControl _background;
	SpriteControl _pageSprite;
	Button _exitButton;
	StdDeque<Plate *> _lsr;
	int _currentPage;
};

class SaveGameEditControl : public SingleLineEditBox {
public:
	SaveGameEditControl();
	explicit SaveGameEditControl(int dynamicCtor);
	~SaveGameEditControl() override;

	int onChar(int key, int modifiers) override;
	void onReturnKey() override;

	void setParent(SaveGameLayer *parent);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SaveGameEditControl *object, Persist *persist, int version);
	static SaveGameEditControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SaveGameLayer *_parent;
};

class SaveGameLayer : public LoadSaveLayer {
public:
	SaveGameLayer();
	explicit SaveGameLayer(int dynamicCtor);
	~SaveGameLayer() override;

	void onLayerDeactivated(Layer *layer, Layer *other) override;
	int onLeftClick(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;
	void loadSelected() override;

	void beginEdit();
	void commitSave(const char *description);
	void cancelEdit();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SaveGameLayer *object, Persist *persist, int version);
	static SaveGameLayer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SaveGameEditControl _editControl;
	Common::String _savedFileName;
	Common::String _savedDescription;
	bool _savePending;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LOAD_SAVE_H
