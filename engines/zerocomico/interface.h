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

#ifndef ZEROCOMICO_INTERFACE_H
#define ZEROCOMICO_INTERFACE_H

#include "common/scummsys.h"

#include "zerocomico/jgf_image.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace Graphics {
class Font;
struct Surface;
}

namespace ZeroComico {

class Character;
class GameObject;
class Sound;
class TextStream;
class TokenReader;
class World;
class ZeroComicoEngine;

class TextTable : public NamedNode {
public:
	enum {
		kMaxLines = 32,
		kMaxLineLength = 256,
		kLineBufferSize = 0x130
	};

	int32 _lineCount;
	int _cursor;
	char *_lines[kMaxLines];

	TextTable(const char *tableName);
	TextTable();
	~TextTable() override;
	void freeLines();
	const char *getLine(uint32 index);
	void rewind();
	char *next();
	void reset();
	int addLine(const char *line);
	int load(TextStream *stream, char *speaker);
};

class Inventory {
public:
	enum {
		kMaxItems = 64
	};

	int32 _itemCount;
	int32 _selectedCount;
	int _selectedIndex;
	GameObject *_items[kMaxItems];

	Inventory();
	~Inventory();
	int isSelectedItem(GameObject *item);
	int isSelectedIndex(int index);
	GameObject *getSelectedItemIfNamed(const char *itemName);
	GameObject *getItem(int index);
	int indexOfItem(GameObject *item);
	int indexOfName(const char *itemName);
	int insertItem(GameObject *item, int index);
	int removeItem(int index);
	int select(int index);
	int deselect(int index);
	int getSelectedIndex();
	int containsItem(GameObject *item);
};

class DialogSentence : public NamedNode {
public:
	Character *_speaker;
	char *_text;
	int32 _textLength;
	ScriptCode _code;

	DialogSentence(World *world, char *nick, char *sentence, ZeroComicoEngine *engine);
	~DialogSentence() override;
};

class DialogAnswer : public NamedNode {
public:
	enum {
		kFlagFixed = 1,
		kFlagExit = 2,
		kFlagHidden = 4
	};

	int _flags;
	char *_text;
	char _tag[32];

	DialogAnswer(char *sentence, ZeroComicoEngine *engine);
	~DialogAnswer() override;
};

class Dialog : public NamedNode {
public:
	Character *_otherSpeaker;
	NamedList _sentences;
	NamedList _answers;
	ScriptCode _beforeCode;
	ScriptCode _afterCode;
	DialogAnswer *_lastAnswer;

	Dialog(ZeroComicoEngine *engine);
	~Dialog() override;
	void freeLists();
	static char *collapseWhitespace(char *text, ZeroComicoEngine *engine);
	int parse(World *world, Character *character, TextStream *stream);

private:
	ZeroComicoEngine *_engine;
};

class Interface : public NamedNode {
public:
	enum {
		kSampleCount = 8,
		kVisibleSlots = 12,
		kCarouselReach = 4
	};

	enum {
		kSampleRotateLeft = 0,
		kSampleRotateRight = 1,
		kSampleOpen = 2,
		kSampleSwitch = 3,
		kSampleSelect = 4,
		kSampleDeselect = 5,
		kSampleCombineDone = 6,
		kSampleCombineFailed = 7
	};

	enum {
		kStateOpening = 0,
		kStateIdle = 1,
		kStateRotating = 2,
		kStateExamine = 3,
		kStateClosing = 4
	};

	enum {
		kRotateNone = 0,
		kRotateLeft = 1,
		kRotateRight = 2
	};

	int _isOpen;
	int _closeRequested;
	Entity *_slotHolder;
	Entity *_camera;
	Entity *_entity;
	Entity *_savedCameraEntity;
	int _savedCameraMode;
	EntitySet *_hiddenEntities;
	AnimTableEntry *_animTable;
	EntitySet *_dataSet;
	Layer **_slotLayers;
	Sound *_samples[kSampleCount];
	int _state;
	int _rotation;
	int _ticksSinceSelect;
	int _selectKeyWasDown;
	ScriptCode _combineCode;
	ScriptCode _hidingCode;
	ScriptCode _menuCode;
	float _angleStep;
	float _startAngle;
	float _angleSpeed;
	int32 _slotCount;
	int _centerIndex;
	char _linkedTo[32];
	char _itemSlotPrefix[32];
	char _slotLayerPrefix[32];
	float _turnSpeed;
	int _animOpen;
	int _animClose;
	int _animInventoryToMenu;
	int _animMenuToInventory;
	int _animInventoryToExamine;
	int _animExamineToInventory;
	int _carouselDirty;
	GameObject *_selectedItem;
	int _combineFlag;

	Interface(char *interfaceName, ZeroComicoEngine *engine);
	~Interface() override;
	int parse(World *world, Character *character, TextStream *stream);
	int refreshSlots(int index, Inventory *inventory, int keepSelection);
	int open(World *world, Character *character, int skipCarousel);
	int close(World *world);
	int rotate(Inventory *inventory);
	int handleSelectKey(Inventory *inventory, Character *character);
	int update(World *world, Character *character, int inventoryKeyDown, Inventory *inventory);
	int buildCarousel(Inventory *inventory);

private:
	ZeroComicoEngine *_engine;

	void setSlotColor(int index, int color);
};

class MenuInterface : public NamedNode {
public:
	int _isOpen;
	ScriptCode _startUpCode;
	ScriptCode _menuCode;
	int _closeDelay;
	Entity *_savedCameraEntity;
	int _savedCameraMode;
	EntitySet *_hiddenEntities;
	int _snapshotBindPending;
	int _disabled;

	MenuInterface(char *menuName, ZeroComicoEngine *engine);
	~MenuInterface() override;
	static int bindSnapshotOverlays();
	int parse(World *world, Character *character, TextStream *stream);
	int open(World *world);
	int close(World *world);
	static Layer *createOptionsLayer();

private:
	ZeroComicoEngine *_engine;
};

class SpeechPanel {
public:
	char _characterName[32] = {};
	char _animSetName[32] = {};
	float _rect[4] = {};
	char _text[512] = {};
	Entity *_entity = nullptr;

	void setVisible(int visible);
	void setRect(float x0, float y0, float x1, float y1);
};

class SpeechIcon {
public:
	char _characterName[32] = {};
	char _animSetName[32] = {};
	float _rect[4] = {};
	char _text[512] = {};
	Entity *_entity = nullptr;

	void setVisible(int visible);
	void setRect(float x0, float y0, float x1, float y1);
};

class InterfaceSpan {
public:
	enum {
		kMaxPanels = 8,
		kMaxIcons = 16,
		kMaterialTextOffset = 256
	};

	ZeroComicoEngine *_engine;
	SpeechPanel _panelSpans[kMaxPanels];
	SpeechIcon _iconSpans[kMaxIcons];
	int32 _panelSpanCount;
	int32 _iconSpanCount;

	InterfaceSpan(ZeroComicoEngine *engine);
	int parsePanel(TextStream *stream);
	int createPanelSprites();
	void bindPanelSprites();
	int showPanelSprites(int visible);
	int parseIcon(TextStream *stream);
	int createIconSprites();
	void bindIconSprites();
	int showIconSprites(int visible);
	int updateIconSprites();
};

class TextFont {
public:
	uint32 _backColor;
	uint32 _textColor;
	int _backMode;
	Graphics::Font *_font;

	TextFont();
	~TextFont();
	bool create(const char *faceName, int height);
	int drawWrapped(Graphics::Surface *surface, int x, int y, int width, char *text, int draw);
};

struct TextOverlayLine {
	int color;
	char text[512];
};

class TextOverlay {
public:
	enum {
		kLogLineCount = 128,
		kDefaultFontHeight = 48,
		kBufferSize = 4096
	};

	ZeroComicoEngine *_engine;
	int32 _textOverlayWidth;
	int _textOverlayReady;
	int _textOverlayFailed;
	int _textOverlayPrimary;
	int _textDrawX;
	int _textDrawY;
	float _logLineSeconds;
	int _logCountdownEnabled;
	TextFont _defaultTextStyle;
	TextFont *_textOverlayFont;
	TextOverlayLine _logRing[kLogLineCount];
	int _logRingHead;
	int32 _logRingCount;
	int _logRingAge;

	TextOverlay(ZeroComicoEngine *engine);
	int initState();
	TextFont *createFont(const char *faceName, float sizePercent);
	int setFont(TextFont *font);
	int setupDraw(int primary, int width);
	double drawText(float x, float y, int color, const char *format, ...);
	int measureText(uint32 *width, float *height, const char *format, ...);
	int advanceLogRing(int force);
	int drawLogLines();

private:
	bool initTextOverlay();
};

class GameImage : public NamedNode {
public:
	Graphics::Surface *_surface;
	int _destRect[4];
	int _sourceRect[4];
	int _width;
	int _height;
	char _sourceFile[256];
	bool _displaySized;

	GameImage(ZeroComicoEngine *engine);
	~GameImage() override;
	void resizeToDisplay(int oldWidth, int oldHeight);
	static int loadNamedImage(char *name);
	static int drawNamedImage(char *name);
	static void loadPointerBitmap(const char *name);
	static Graphics::Surface *loadBitmap(const char *name, int *bitmapWidth, int *bitmapHeight);
	static int drawBitmap(Graphics::Surface *destination, const Graphics::Surface *bitmap, int xSource, int ySource, int widthSource, int heightSource);
	int load(char *fileName);
	static Graphics::Surface *loadFile(const char *fileName, int *imageWidth, int *imageHeight);
	int blit(int keyed);
	void setRect(int left, int top, int right, int bottom, int which);
	void release();

private:
	ZeroComicoEngine *_engine;
};

class DisplaySurface {
public:
	static void *lock(Graphics::Surface *surface);
	static int unlock();
};

class Display {
public:
	ZeroComicoEngine *_engine;
	Graphics::Surface *_captureSurface;
	Graphics::Surface *_cursorSurface;
	int _cursorWidth;
	int _cursorHeight;
	int _cursorVisible;
	int _cursorHideCounter;
	int _frameCount;
	int _framesSinceReset;
	ImageConverter _imageConverter;
	ConversionTables *_imageConversionTables;

	Display(ZeroComicoEngine *engine);
	~Display();
	int captureFrame();
	int restoreFrame();
	int setCursorVisible(int visible);
	void resetFrameCounter();
	int onFrame();
	bool lockBuffer(Graphics::Surface *surface, bool primary);
	void unlockBuffer();
};

class TextConsole {
public:
	enum {
		kBufferSize = 260,
		kViewWidth = 60,
		kMaxLength = 255
	};

	char _text[kBufferSize];
	char _display[kBufferSize];
	int32 _blinkCounter;
	int32 _length;
	int _cursor;
	int _viewStart;
	TextFont *_font;
	int32 _frameCounter;
	uint8 _keyBuffer[256];
	TokenReader *_tokenReader;

	TextConsole(ZeroComicoEngine *engine);
	~TextConsole();
	void clear();
	static void onChar(int *charCode);
	int parseCommand(char *command);
	int handleKeys();
	int getToken(char *token);
	static int printableChar(char character);
	void updateLineEditor(const uint8 *keys);
	int drawLine();

private:
	ZeroComicoEngine *_engine;
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_INTERFACE_H
