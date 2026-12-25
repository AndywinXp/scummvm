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

	int32 lineCount;
	int cursor;
	char *lines[kMaxLines];

	TextTable(const char *tableName);
	TextTable();
	~TextTable();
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

	int32 itemCount;
	int32 selectedCount;
	int unk08;
	int selectedIndex;
	GameObject *items[kMaxItems];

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
	int select(int index, int unused);
	int deselect(int index);
	int getSelectedIndex();
	int containsItem(GameObject *item);
};

class DialogSentence : public NamedNode {
public:
	Character *speaker;
	char *text;
	int32 textLength;
	ScriptCode code;

	DialogSentence(World *world, char *nick, char *sentence);
	~DialogSentence();
};

class DialogAnswer : public NamedNode {
public:
	enum {
		kFlagFixed = 1,
		kFlagExit = 2,
		kFlagHidden = 4
	};

	int flags;
	char *text;
	char tag[32];

	DialogAnswer(char *sentence);
	~DialogAnswer();
};

class Dialog : public NamedNode {
public:
	Character *otherSpeaker;
	NamedList sentences;
	NamedList answers;
	ScriptCode beforeCode;
	ScriptCode afterCode;
	DialogAnswer *lastAnswer;

	Dialog();
	~Dialog();
	void freeLists();
	static char *collapseWhitespace(char *text);
	int parse(World *world, Character *character, TextStream *stream);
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

	int isOpen;
	int closeRequested;
	int unk34;
	Entity *slotHolder;
	Entity *camera;
	Entity *entity;
	Entity *savedCameraEntity;
	int savedCameraMode;
	EntitySet *hiddenEntities;
	AnimTableEntry *animTable;
	EntitySet *dataSet;
	Layer **slotLayers;
	Sound *samples[kSampleCount];
	int state;
	int rotation;
	int ticksSinceSelect;
	int selectKeyWasDown;
	ScriptCode combineCode;
	ScriptCode hidingCode;
	ScriptCode menuCode;
	float angleStep;
	float startAngle;
	float angleSpeed;
	int32 slotCount;
	int centerIndex;
	char linkedTo[32];
	char slotNameA[32];
	char slotNameB[32];
	float turnSpeed;
	int unk17C;
	int animOpen;
	int animClose;
	int animInventoryToMenu;
	int animMenuToInventory;
	int animInventoryToExamine;
	int animExamineToInventory;
	int carouselDirty;
	int unk19C;
	GameObject *selectedItem;
	int combineFlag;

	Interface(char *interfaceName);
	~Interface();
	int parse(World *world, Character *character, TextStream *stream);
	int refreshSlots(int index, Inventory *inventory, int unused, int keepSelection);
	int open(World *world, Character *character, int skipCarousel);
	int close(World *world);
	int rotate(Inventory *inventory);
	int handleSelectKey(Inventory *inventory, Character *character);
	int update(World *world, Character *character, int inventoryKeyDown, Inventory *inventory);
	int buildCarousel(Inventory *inventory);
};

class MenuInterface : public NamedNode {
public:
	int unk2C;
	int unk30;
	int isOpen;
	ScriptCode startUpCode;
	ScriptCode menuCode;
	int closeDelay;
	Entity *savedCameraEntity;
	int savedCameraMode;
	EntitySet *hiddenEntities;
	int unk98;
	int unk9C;
	int disabled;

	MenuInterface(char *menuName);
	~MenuInterface();
	static int bindSnapshotOverlays();
	int parse(World *world, Character *character, TextStream *stream);
	int open(World *world);
	int close(World *world);
	static Layer *createOptionsLayer();
};

class SpeechPanel {
public:
	char characterName[32];
	char animSetName[32];
	float rect[4];
	char text[512];
	Entity *entity;

	void setVisible(int visible);
	void setRect(float x0, float y0, float x1, float y1);
};

class SpeechIcon {
public:
	char characterName[32];
	char animSetName[32];
	float rect[4];
	char text[512];
	Entity *entity;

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

	ZeroComicoEngine *engine;
	SpeechPanel panelSpans[kMaxPanels];
	SpeechIcon iconSpans[kMaxIcons];
	int32 panelSpanCount;
	int32 iconSpanCount;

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
	uint32 backColor;
	uint32 textColor;
	int backMode;
	Graphics::Font *font;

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

	ZeroComicoEngine *engine;
	int32 textOverlayWidth;
	int textOverlayReady;
	int textOverlayFailed;
	int textOverlayPrimary;
	int textDrawX;
	int textDrawY;
	float logLineSeconds;
	int logCountdownEnabled;
	TextFont defaultTextStyle;
	TextFont *textOverlayFont;
	TextOverlayLine logRing[kLogLineCount];
	int logRingHead;
	int32 logRingCount;
	int logRingAge;

	TextOverlay(ZeroComicoEngine *engine);
	int initState();
	TextFont *createFont(const char *faceName, float sizePercent);
	int setFont(TextFont *font);
	int setupDraw(int primary, int width);
	double drawText(float x, float y, int color, const char *format, ...);
	int measureText(uint32 *width, float *height, const char *format, ...);
	int advanceLogRing(int force);
	int drawLogLines();
};

class GameImage : public NamedNode {
public:
	Graphics::Surface *surface;
	int destRect[4];
	int sourceRect[4];
	int width;
	int height;
	char sourceFile[256];
	bool displaySized;

	GameImage();
	~GameImage();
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
};

class DisplaySurface {
public:
	static void *lock(Graphics::Surface *surface, int readOnly);
	static int unlock(Graphics::Surface *surface);
};

class Display {
public:
	ZeroComicoEngine *engine;
	Graphics::Surface *captureSurface;
	Graphics::Surface *cursorSurface;
	int cursorWidth;
	int cursorHeight;
	int cursorVisible;
	int cursorHideCounter;
	int frameCount;
	int framesSinceReset;
	ImageConverter imageConverter;
	ConversionTables *imageConversionTables;

	Display(ZeroComicoEngine *engine);
	~Display();
	int captureFrame();
	int restoreFrame();
	int setCursorVisible(int visible);
	void resetFrameCounter();
	int onFrame();
};

class TextConsole {
public:
	enum {
		kBufferSize = 260,
		kViewWidth = 60,
		kMaxLength = 255
	};

	char text[kBufferSize];
	char display[kBufferSize];
	int32 blinkCounter;
	int32 length;
	int cursor;
	int viewStart;
	TextFont *font;
	int32 frameCounter;
	uint8 keyBuffer[256];
	TokenReader *tokenReader;

	TextConsole();
	~TextConsole();
	void clear();
	static void onChar(int *charCode);
	int parseCommand(char *command);
	int handleKeys();
	int getToken(char *token);
	static int printableChar(char c);
	void updateLineEditor(const uint8 *keys);
	int drawLine();
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_INTERFACE_H
