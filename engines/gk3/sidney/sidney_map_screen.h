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

#ifndef GK3_SIDNEY_SIDNEY_MAP_SCREEN_H
#define GK3_SIDNEY_SIDNEY_MAP_SCREEN_H

#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/analyse_window.h"
#include "gk3/sidney/language_chooser.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_main_map.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"
#include "gk3/sidney/sidney_scroll_map.h"
#include "gk3/sidney/sidney_window.h"

namespace Gk3 {

class AnagramWindow;
class AutoInputDialog;
class ClassInfo;
class ConfigFile;
class Persist;
class SidneyFile;
class SidneyGrid;
class SidneyListBox;
class SidneyMgr;
class SidneyPrimitive;

class SidneyMapScreen : public ParentControl, public GNotifyTarget {
public:
	enum MapState {
		kMapIdle = 0,
		kMapAnalysed = 3,
		kMapEnterPoints = 4
	};

	SidneyMapScreen();
	explicit SidneyMapScreen(int dynamicCtor);
	~SidneyMapScreen() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	void setVisible(bool visible) override;
	void hide() override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;

	void hideMarkerWindow();
	void showFile(SidneyFile *file);
	void analyzeFile();
	void openAnagramWindow();
	void addShapeFiles();
	void startZoomAnalysis();
	void saveArcadiaFile();
	void retrieveVerse();
	void showVerse();
	void startGeometryAnalysis();
	void translateFile();
	void extractParch2Step1();
	void extractParch2Step2();
	void extractParch2Step3();
	void extractParch2Step4();
	void extractParch1();
	void showParchmentLanguage(int language);
	void startParchment2Zoom();
	void showLanguageChooser(const Common::String &text, bool centered);
	void setStatusText(const Common::String &text, int durationMs);
	void removeUnlockedPoints();
	void removeUnlockedLines();
	void analyzeMap();
	int onPrimitivePicked(SidneyPrimitive *primitive);
	void onScreenShown();
	void showMaps();
	void hideMaps();

	int getMapState() const { return _mapState; }
	void setMapState(int mapState) { _mapState = mapState; }
	bool isSelectModeOn() const { return _selectModeOn; }
	void setSelectModeOn(bool selectModeOn) { _selectModeOn = selectModeOn; }
	SidneyMainMap *getMainMap() { return &_mainMap; }
	SidneyMenu *getMenu3() { return &_menu3; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMapScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneyMapScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	void initMapGrid();

	SidneyFile *_curFile;
	SidneyWindow _previewWindow;
	SidneyWindow _markerWindow;
	AnagramWindow *_anagramParser;
	AnalyseWindow _analyseWindow;
	LanguageChooser _languageChooser;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SidneyMenu _menu2;
	SidneyMenuName _menuName2;
	SidneyMenuName _menuName3;
	SidneyMenu _menu4;
	SidneyMenuName _menuName4;
	SidneyButton _analyzeButton;
	SpriteControl _menuBar;
	SpriteControl _background;
	TextControl _titleText;
	SpriteControl _topAngle;
	SpriteControl _topStrip;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	Timer _timer;
	SidneyMainMap _mainMap;
	SidneyScrollMap _scrollMap;
	SidneyListBox *_fileList;
	SidneyListBox *_shapeList;
	SidneyListBox *_gridDialog;
	SidneyListBox *_gridSize;
	SidneyGrid *_newGrid;
	bool _selectModeOn;
	int _mapState;
	AutoInputDialog *_inputDialog;
	TextControl _mapText;
	Timer *_textTimer;
	SidneyMenu _menu3;
	Point _gridPoints[9][9];
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MAP_SCREEN_H
