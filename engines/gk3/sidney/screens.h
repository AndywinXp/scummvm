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

#ifndef GK3_SIDNEY_SCREENS_H
#define GK3_SIDNEY_SCREENS_H

#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/arcadia_boxes.h"
#include "gk3/sidney/id_maker.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sidney/window.h"

namespace Gk3 {

class AnagramWindow;
class AutoInputDialog;
class ClassInfo;
class ConfigFile;
class LinkWindow;
class MouseTrap;
class Persist;
class SidneyFile;
class SidneyGrid;
class SidneyListBox;
class SidneyMapScreen;
class SidneyMgr;
class SidneyPrimitive;
class SidneyScrollMap;
class SidneyTranslateScreen;
class Timer;

class LanguageChooser : public ParentControl, public GNotifyTarget {
public:
	LanguageChooser();
	explicit LanguageChooser(int dynamicCtor);
	~LanguageChooser() override;

	void onNotifyTarget(int code) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void setVisible(bool visible) override;
	void hide() override;

	void setup(GNotifyTarget *target, ParentControl *owner);
	void setMessageCentered(bool centered);
	void setMessage(const Common::String &message);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LanguageChooser *object, Persist *persist, int version);
	static LanguageChooser *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SidneyButton _frenchButton;
	SidneyButton _englishButton;
	SidneyButton _latinButton;
	TextBox _textBox;
	Common::String _message;
	AppearanceUtil _appearance;
	ConfigFile *_sidneyFile;
	int32 _hMargin;
	int32 _vMargin;
	int32 _width;
	MouseTrap *_trap;
	ParentControl *_owner;
};

class SidneyMainMap : public SpriteControl, public GNotifyTarget {
public:
	SidneyMainMap();
	explicit SidneyMainMap(int dynamicCtor);
	~SidneyMainMap() override;

	void releaseResources() override;
	void onNotifyTarget(int code) override;
	void update(uint32 now) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onLeftDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	void draw(int surface, const RectList *clip) override;

	StdDeque<SidneyPrimitive *> getPrimitives();
	void createSprites();
	uint32 allocateCollisionColor();
	uint32 getNextCollisionColor(uint32 previousColor);
	void setMapScreen(SidneyMapScreen *mapScreen);
	void setScrollMap(SidneyScrollMap *scrollMap);
	void addPrimitive(SidneyPrimitive *primitive);
	void removePrimitive(SidneyPrimitive *primitive);
	SidneyPrimitive *getSelectedPrimitive();
	void setSelectedPrimitive(SidneyPrimitive *primitive);
	void assignCollisionColors();
	SidneyPrimitive *getPrimitiveAt(const Point *point);
	SidneyPrimitive *findPrimitiveByType(int type);
	SidneyPrimitive *findPrimitive(int type, int locked);
	SidneyPrimitive *findPointNear(int type, int locked, const Point *point);
	SidneyPrimitive *findAnyPointNear(int type, const Point *point);
	int32 findPointsNear(int type, int locked, int32 count, const Point *points, SidneyPrimitive **found, bool snap);
	void clearCollisionSprite();
	void addLockedPoint(const Point *point);
	void addLockedLine(const Point *start, const Point *end);
	void restorePrimitives(int progress);

	int getPrimitiveCount() const { return _primitives.size(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMainMap *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyMainMap *createInstance();
	static ClassInfo *initClassInfo();

	static const Point kSerpentPoint;
	static const Point kFirstLockedPoint;
	static const Point kSecondLockedPoint;
	static const Point kSerpentBodyPoints[5];

private:
	static uint32 getSpritePixel(const GAutoSprite *sprite, int32 x, int32 y);

	StdDeque<SidneyPrimitive *> _primitives;
	SidneyPrimitive *_selectedPrimitive;
	int32 _primitiveIdStart;
	GAutoSprite _spritePrimitives;
	GAutoSprite _spriteCollision;
	GAutoSprite _spriteColorTest;
	SidneyMgr *_sidneyMgr;
	SidneyScrollMap *_scrollMap;
	SidneyMapScreen *_mapScreen;
	int _mouseState;
	Point _moveOffset;
	bool _collisionColorsDirty;
};

class SidneyMainScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyMainScreen();
	explicit SidneyMainScreen(int dynamicCtor);
	~SidneyMainScreen() override;

	void onNotifyTarget(int code) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void draw(int surface, const RectList *clip) override;

	void onScreenShown();
	void startAddData();
	void startScanner();
	void processScanResult();
	void addScannedItem();
	void showFileList();

	static void awardScanScore(int scanId);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMainScreen *object, Persist *persist, int version);
	static SidneyMainScreen *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SpriteControl _background;
	SidneyListBox *_fileList;
	Button _addDataButton;
	Button _analyzeButton;
	Button _emailButton;
	Button _makeIdButton;
	Button _searchButton;
	Button _suspectsButton;
	Button _translateButton;
	Button _filesButton;
	SidneyButton _exitButton;
	SidneyStatusMessage _statusMessage;
	AutoInputDialog _addDataDialog;
	Timer *_timer;
	bool _scanning;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
};

class SidneyMakeIDScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyMakeIDScreen();
	explicit SidneyMakeIDScreen(int dynamicCtor);
	~SidneyMakeIDScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	ConfigFile *getSidneyText() const { return _sidneyText; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMakeIDScreen *object, Persist *persist, int version);
	static SidneyMakeIDScreen *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	IDMaker _idMaker;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SidneyMenu _menu2;
	SidneyMenuName _menuName2;
	SidneyMenu _menu3;
	SidneyMenuName _menuName3;
	SidneyMenu _menu4;
	SidneyMenuName _menuName4;
	SidneyMenu _menu5;
	SidneyMenuName _menuName5;
	SpriteControl _menuBar;
	SpriteControl _background;
	TextControl _titleText;
	SpriteControl _topAngle;
	SpriteControl _topStrip;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
};

class SidneyScrollMap : public SpriteControl, public GNotifyTarget {
public:
	SidneyScrollMap();
	explicit SidneyScrollMap(int dynamicCtor);
	~SidneyScrollMap() override;

	void releaseResources() override;
	void draw(int surface, const RectList *clip) override;
	int onLeftUp(const Point *point) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	void onNotifyTarget(int code) override;

	void createSprites();
	void setMainMap(SidneyMainMap *mainMap);
	void setMapScreen(SidneyMapScreen *mapScreen);
	void scrollTo(int32 x, int32 y);
	void clearCollisionSprite();

	int32 getScrollX() const { return _scrollX; }
	int32 getScrollY() const { return _scrollY; }
	int32 getScrollWidth() const { return _width; }
	int32 getScrollHeight() const { return _height; }
	const GAutoSprite *getScrollSprite() const { return &_scrollSprite; }
	const GAutoSprite *getCollisionSprite() const { return &_collisionSprite; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyScrollMap *object, Persist *persist, int version);
	static SidneyScrollMap *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SidneyMainMap *_mainMap;
	SidneyMapScreen *_mapScreen;
	GAutoSprite _scrollSprite;
	GAutoSprite _collisionSprite;
	SidneyMgr *_sidneyMgr;
	int32 _scrollX;
	int32 _scrollY;
	int32 _width;
	int32 _height;
};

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
	static void operator delete(void *block);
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

class SidneySuspectsScreen : public ParentControl, public GNotifyTarget {
public:
	static const int32 kProfileCount = 10;
	static const int32 kFileTypeCount = 38;

	SidneySuspectsScreen();
	explicit SidneySuspectsScreen(int dynamicCtor);
	~SidneySuspectsScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void onScreenShown();
	ConfigFile *getConfigFile() const { return _sidneyText; }
	void showProfile(int profile);
	void linkCurrentFile();
	void unlinkCurrentFile();
	void startMatch();
	int findProfileByFingerprintType(int fileType);
	void beginMatchAnalysis();
	void playMatchScan();
	void showNextMatchCandidate();
	void finishMatch();
	void setCurrentFile(SidneyFile *file);
	void showFileList();
	bool hasLinkedFingerprint();
	bool profileHasLinkOfType(int profile, int fileType);
	void disableMenu3Item(int index);

	bool isFileTypeLinked(int fileType) const;
	void setFileTypeLinked(int fileType, bool linked);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySuspectsScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneySuspectsScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	SidneyWindow _fileViewWindow;
	MatchWindow _matchWindow;
	Timer _matchTimer;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SidneyMenu _menu2;
	SidneyMenuName _menuName2;
	SidneyMenu _menu3;
	SidneyMenuName _menuName3;
	SpriteControl _menuBarControl;
	SpriteControl _backgroundControl;
	TextControl _screenNameText;
	SpriteControl _topAngleControl;
	SpriteControl _topStripControl;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	int _curProfile;
	LinkWindow *_profiles[kProfileCount];
	SidneyFile *_curFile;
	bool _linksList[kFileTypeCount];
	bool _match;
	int _matchProfile;
	int _matchProfileIndex;
	bool _lsrPrint;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	SidneyListBox *_fileList;
};

class TranslateWindow : public SidneyWindow {
public:
	TranslateWindow();
	explicit TranslateWindow(int dynamicCtor);
	~TranslateWindow() override;

	void setup(int32 left, int32 top, int32 right, int32 bottom);
	void onKeywordAccepted();
	void openFile(SidneyFile *file);
	void translateNow();
	void showTranslation();
	void addTextLine(const char *text);
	void addTextBlock(const char *keyPrefix);
	void selectLanguage(int languageId);
	void setParent(SidneyTranslateScreen *parent);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TranslateWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static TranslateWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _fontStr;
	SidneyControl _selectionPanel;
	TextControl _fromLabel;
	TextControl _toLabel;
	SidneyButton _translateButton;
	SidneyStickyButton _languageButtons[8];
	SpriteControl _arrows;
	bool _didTranslation;
	Timer _messageTimer;
	int _fromLanguage;
	int _toLanguage;
	SidneyListBox *_translateArea;
	int32 _textHeight;
	SidneyMgr *_sidneyMgr;
	SidneyFile *_file;
	SidneyTranslateScreen *_parent;
	ConfigFile *_sidneyFile;
};

class SidneyTranslateScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyTranslateScreen();
	explicit SidneyTranslateScreen(int dynamicCtor);
	~SidneyTranslateScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void onScreenShown();
	bool translateFile(SidneyFile *file);
	void showFileList();
	void showTranslatePrompt();
	void onInputEntered(const char *input);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyTranslateScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyTranslateScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	TranslateWindow _translateWindow;
	ArcadiaYesNoBox _yesNoBox;
	ArcadiaInputBox _inputBox;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SpriteControl _menuBarControl;
	SpriteControl _backgroundControl;
	TextControl _screenNameText;
	SpriteControl _topAngleControl;
	SpriteControl _topStripControl;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	int _curFileType;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	SidneyListBox *_fileList;
};

class SolomonLayout : public ParentControl {
public:
	SolomonLayout();
	explicit SolomonLayout(int dynamicCtor);
	~SolomonLayout() override;

	void setup();
	void setSidneyFile(ConfigFile *sidneyFile);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SolomonLayout *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SolomonLayout *createInstance();
	static ClassInfo *initClassInfo();

private:
	TextControl _solomonText1;
	TextControl _solomonText2;
	TextControl _solomonText3;
	TextBox _row1Body;
	TextControl _solomonText5;
	TextControl _solomonText6;
	TextBox _row2Body;
	TextControl _solomonText8;
	TextControl _solomonText9;
	TextBox _row3Body;
	SidneyControl _rowFrame1;
	SidneyControl _rowFrame2;
	SidneyControl _rowFrame3;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SCREENS_H
