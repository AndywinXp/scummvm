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

#ifndef GK3_SIDNEY_SEARCH_WINDOWS_H
#define GK3_SIDNEY_SEARCH_WINDOWS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/movie_control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/content.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sidney/window.h"
#include "gk3/sidney/zoom_window.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SearchWindow;
class SidneyFile;
class SidneyListBox;
class SidneyMapScreen;
class SidneyMgr;
class SidneySearchScreen;
class SidneySuspectsScreen;
class SidneyWindow;

struct SearchDialogEntry {
	SearchDialogEntry();

	bool persist(Persist *persist, const char *name);

	int flag;
	Common::String subject;
	Common::Array<Common::String> mes;
	int lsrState;
	int lsrStateMax;
	Common::Array<bool> fnots;
	Common::Array<int> flags;
	bool oneTime;

private:
	static bool persistFlagVector(Persist *persist, const char *name, Common::Array<int> *vector, int32 kind);
};

struct SearchScoreEntry {
	SearchScoreEntry();

	bool persist(Persist *persist, const char *name);

	Common::String subject;
	int score;
	bool set;
};

class SidneySearchEditControl : public SingleLineEditBox, public GNotifyTarget {
public:
	SidneySearchEditControl();
	explicit SidneySearchEditControl(int dynamicCtor);
	~SidneySearchEditControl() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;
	void onReturnKey() override;

	void loadSearchTable();
	void moveByFontSlack(int32 deltaY);
	void setParents(SidneySearchScreen *screen, SearchWindow *window);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySearchEditControl *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneySearchEditControl *createInstance();
	static ClassInfo *initClassInfo();

private:
	AppearanceUtil _appearance;
	Common::StableMap<Common::String, Common::String, StringLessNoCase> _searchTable;
	SearchWindow *_windowParent;
	SidneySearchScreen *_screenParent;
};

class SearchWindow : public ParentControl, public GNotifyTarget {
public:
	SearchWindow();
	explicit SearchWindow(int dynamicCtor);
	~SearchWindow() override;

	void moveTo(const Point *position) override;
	void draw(int surface, const RectList *clip) override;
	int onKeyDown(int key, int modifiers) override;
	void onNotifyTarget(int code) override;

	void init();
	void loadDialogs();
	void loadScores();
	void goForward();
	void goBack();
	void setParent(SidneySearchScreen *screen);
	bool isAtNewestPage();
	bool isAtOldestPage();
	void navigateTo(Common::String page);
	void setStatusText(const Common::String &text);

	const Common::Array<Common::String> &getHistory() const { return _history; }
	SidneyContentWindow *getContentWindow() { return &_contentWindow; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SearchWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SearchWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	bool persistDialogs(Persist *persist, const char *name, int32 kind);
	bool persistScores(Persist *persist, const char *name, int32 kind);
	bool persistHistoryIterator(Persist *persist, const char *name);

	TextControl _statusText;
	SidneyControl _titleControl;
	SidneyContentWindow _contentWindow;
	SidneyControl _frameControl;
	SidneySearchEditControl _editControl;
	SidneyButton _forwardButton;
	SidneyButton _backButton;
	SidneyButton _searchButton;
	SidneyButton _resetButton;
	SidneySearchScreen *_parent;
	ConfigFile *_sidneyFile;
	Common::Array<SearchDialogEntry> _dialog;
	Common::Array<SearchScoreEntry> _scores;
	Common::Array<Common::String> _history;
	int32 _current;
	bool _historySet;
};

class SidneySearchScreen : public ParentControl, public GNotifyTarget {
public:
	static const int32 kHistoryItemCount = 10;

	SidneySearchScreen();
	explicit SidneySearchScreen(int dynamicCtor);
	~SidneySearchScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void updateHistoryMenu();
	void loadSubject(const Common::String &subject);

	ConfigFile *getSidneyText() const { return _sidneyText; }
	SidneyMgr *getSidneyMgr() const { return _sidneyMgr; }
	SearchWindow *getSearchWindow() { return &_searchWindow; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySearchScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneySearchScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	SearchWindow _searchWindow;
	SpriteControl _stretchControl;
	SpriteControl _background;
	TextControl _titleText;
	SpriteControl _topAngleControl;
	SpriteControl _topStripControl;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	Common::String _msg;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	SidneyMenu _historyMenu;
	SidneyMenuName _historyMenuName;
	Common::String _historyMenuItems[kHistoryItemCount];
};

class AnagramWindow : public ParentControl, public GNotifyTarget {
public:
	AnagramWindow();
	explicit AnagramWindow(int dynamicCtor);
	~AnagramWindow() override;

	void onNotifyTarget(int code) override;

	void setup();
	void beginWordReveal();
	void addNextWord();
	void endWordReveal();
	void startScramble();
	void scrambleCharacter(int charIndex);
	void scrambleFinalCharacter(int charIndex);
	void pickWord(const Common::String &text);
	void eraseLastWord();
	bool hasSolutionWords();
	bool areAllCharactersUsed();
	bool isDeadEnd();
	void startFinalScramble();
	void scheduleNoMatchMessage();
	void settleFinalCharacter();
	void consumeWordLetters();
	void restoreWordLetters();
	void removeSelectWord(const Common::String &text);
	void setParent(SidneyMapScreen *mapScreen);
	void setSidneyMgr(SidneyMgr *sidneyMgr);
	void setConfigFile(ConfigFile *file);

	static Common::String stripTranslation(const Common::String &text);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnagramWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static AnagramWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _parseString;
	int32 _numCharacters;
	int32 _totalNumCharacters;
	int _curAddWord;
	bool _scramble;
	Common::String _builtString;
	int _curSelectWord;
	Common::String _words[10];
	Common::String _translation[10];
	Common::String _selectWords[161];
	bool _selectWordsStatus[161];
	int32 _finalPosns[4];
	int _curFinalChar;
	bool _finalScramble[4];
	bool _solutionInProgress;
	bool _withSUM;
	int32 _numSelect;
	SidneyControl _titleBar;
	SidneyListBox *_selectArea;
	SidneyControl _selectPanel;
	SidneyControl _phrasePanel;
	SidneyControl _bottomPanel;
	SidneyTextControl _selectLabel;
	SidneyTextControl _phraseLabel;
	SidneyButton _eraseButton;
	SidneyButton _exitButton;
	TextControl _titleText;
	TextControl _parsingText;
	StdDeque<TextControl *> _characters;
	bool _charsStatus[21];
	StdDeque<SpriteControl *> _lines;
	StdDeque<TextControl *> _instructions;
	StdDeque<TextControl *> _selectedWords;
	TextControl _builtStringText;
	int _anagramCode;
	Timer _timer;
	StdDeque<Timer *> _charTimer;
	SidneyFile *_file;
	SidneyMapScreen *_parent;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyFile;
};

class AnalyseWindow : public ParentControl, public GNotifyTarget {
public:
	AnalyseWindow();
	explicit AnalyseWindow(int dynamicCtor);
	~AnalyseWindow() override;

	void hide() override;
	void onNotifyTarget(int code) override;

	void initZoomWindow();
	void startGeometryAnalysis(int analysisType);
	void onTeniersMovieAEnded();
	void playTeniersMovieB();
	void onTeniersMovieBEnded();
	void showTeniersStageC();
	void playTeniersMovieD();
	void finishGeometryAnalysis(int analysisType);
	void startZoomAnalysis(int analysisType);
	void finishZoomAnalysis();
	void startParchment2Zoom();
	void finishParchment2Zoom();
	void setSubjectSprite(const char *name);
	void hideOverlay();
	void hideIfVisible();
	void setMapScreen(SidneyMapScreen *mapScreen);
	void setSidneyText(ConfigFile *sidneyText);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnalyseWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static AnalyseWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	SidneyMapScreen *_mapScreen;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyFile;
	SpriteControl _subjectSprite;
	MovieControl _movie;
	SpriteControl _overlaySprite;
	ZoomWindow _zoomWindow;
	Timer _timer;
	uint32 _analysisType;
};

class HermeticalSymbols : public ParentControl {
public:
	HermeticalSymbols();
	explicit HermeticalSymbols(int dynamicCtor);
	~HermeticalSymbols() override;

	void setup();
	void setSidneyFile(ConfigFile *sidneyFile);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HermeticalSymbols *object, Persist *persist, int version);
	static HermeticalSymbols *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	TextControl _file1Text;
	TextControl _file2Text;
	SpriteControl _symbol1Sprite;
	SpriteControl _symbol2Sprite;
	SpriteControl _symbol3Sprite;
	SpriteControl _symbol4Sprite;
	TextControl _file3Text;
	TextControl _file4Text;
	TextControl _file5Text;
	TextControl _file6Text;
	TextControl _file7Text;
	TextControl _file8Text;
	TextControl _file9Text;
	ConfigFile *_sidneyFile;
};

class LinkWindow : public ParentControl, public GNotifyTarget {
public:
	LinkWindow();
	explicit LinkWindow(int dynamicCtor);
	~LinkWindow() override;

	void onNotifyTarget(int code) override;
	void draw(int surface, const RectList *clip) override;

	void setupProfile(int profile);
	void addLink(SidneyFile *file);
	void removeCurrentLink();
	bool isSharedLicenseLinkedElsewhere(int fileType);
	bool isSharedParchmentLinkedElsewhere(int fileType);
	bool isCorrectLink();
	bool hasLinkOfType(int fileType);
	bool hasFingerprintLink();
	int getFingerprintLinkType();
	void selectLinkOfType(int fileType);
	void setParent(SidneySuspectsScreen *parent);

	static void awardLinkScore(int fileType);
	static int getLicenseProfileNumber(int fileType);
	static void setVehicleIdentifiedFlag(int profile, int fileType);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LinkWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static LinkWindow *createInstance();
	static ClassInfo *initClassInfo();

	static const char *const kFileTypeNames[38];

private:
	SidneyWindow *_files[6];
	int _profile;
	int _curFile;
	int _lastFile;
	int _curFileType;
	SpriteControl _printSprite;
	SidneyControl _headerPanel;
	SidneyControl _bodyPanel;
	SidneyControl _footerPanel;
	SidneyControl _printPanel;
	TextControl _nameLabel;
	TextControl _nationalityLabel;
	TextControl _vehicleLabel;
	SidneyTextControl _nameText;
	SidneyTextControl _nationalityText;
	SidneyTextControl _vehicleText;
	TextControl _vehicleIdText;
	SidneyTextControl _notesLabel;
	MultiLineEditBox _notesEditBox;
	SidneyMgr *_sidneyMgr;
	SidneySuspectsScreen *_parent;
	ConfigFile *_sidneyFile;
};

class MatchWindow : public SidneyWindow {
public:
	MatchWindow();
	explicit MatchWindow(int dynamicCtor);
	~MatchWindow() override;

	void hide() override;

	void setup(int32 left, int32 top, int32 right, int32 bottom);
	void setStatusText(const char *text);
	void setPrintSprite(int fileType, bool matched);
	void setComparisonSprite(int fileType);
	void setCandidateName(int profile);
	void playScan(int fileType);
	void activateButton(int button);
	void deactivateButton(int button);
	void setParent(SidneySuspectsScreen *parent);
	void setConfigFile(ConfigFile *text);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MatchWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static MatchWindow *createInstance();
	static ClassInfo *initClassInfo();

	static const char *const kPrintSpriteNames[30];

private:
	SidneyTextControl _statusText;
	TextBox _textBox;
	TextControl _titleText;
	SidneyControl _printFrame;
	SpriteControl _printSprite;
	SpriteControl _compareSprite;
	MovieControl _matchMovie;
	SidneyButton _linkButton;
	SidneyButton _closeButton;
	SidneySuspectsScreen *_parent;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SEARCH_WINDOWS_H
