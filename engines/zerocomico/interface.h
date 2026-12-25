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

#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace Graphics {
class Font;
struct Surface;
}

namespace ZeroComico {

class Character;
class ZeroComicoEngine;
class GameObject;
class Sound;
class TextStream;
class World;

class TextTable : public NamedNode {
public:
	int32 lineCount;
	int cursor;
	char *lines[32];

	TextTable(const char *);
	TextTable();
	~TextTable();
	void *freeLines();
	const char *getLine(uint32);
	void *rewind();
	char *next();
	void *reset();
	int addLine(const char *);
	int load(TextStream *, char *);
};

class Inventory {
public:
	int32 itemCount;
	int32 selectedCount;
	int unk08;
	int selectedIndex;
	GameObject *items[64];

	Inventory();
	~Inventory();
	int isSelectedItem(void *);
	int isSelectedIndex(int);
	void *getSelectedItemIfNamed(char *);
	void *getItem(int);
	int indexOfItem(void *);
	int indexOfName(char *);
	int insertItem(void *, int);
	int removeItem(int);
	int select(int, int);
	int deselect(int);
	int getSelectedIndex();
	int containsItem(void *);
};

class DialogSentence : public NamedNode {
public:
	Character *speaker;
	char *text;
	int32 textLength;
	ScriptCode code;

	DialogSentence(World *, char *, char *);
	~DialogSentence();
};

class DialogAnswer : public NamedNode {
public:
	int flags;
	char *text;
	char tag[32];

	DialogAnswer(char *);
	~DialogAnswer();
};

class Dialog : public NamedNode {
public:
	Character *otherSpeaker;
	NamedList sentences;
	NamedList answers;
	ScriptCode unk58;
	ScriptCode unk80;
	DialogAnswer *lastAnswer;

	Dialog();
	~Dialog();
	void freeLists();
	static char *collapseWhitespace(char *);
	int parse(World *, Character *, TextStream *);
};

class Interface : public NamedNode {
public:
	int unk2C;
	int unk30;
	int unk34;
	Entity *slotHolder;
	Entity *camera;
	Entity *entity;
	int unk44;
	int unk48;
	int unk4C;
	void *animTable;
	EntitySet *dataSet;
	Entity **slotEntities;
	Sound *samples[8];
	int state;
	int unk80;
	int unk84;
	int unk88;
	ScriptCode combineCode;
	ScriptCode hidingCode;
	ScriptCode menuCode;
	float angleStep;
	float startAngle;
	float angleSpeed;
	int32 slotCount;
	int unk114;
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
	int unk198;
	int unk19C;
	GameObject *selectedItem;
	int combineFlag;

	Interface(char *);
	~Interface();
	int parse(World *, Character *, TextStream *);
	int refreshSlots(int, Inventory *, int, int);
	int open(World *, int, int);
	int close(World *);
	int rotate(Inventory *);
	int handleSelectKey(int, int);
	int update(World *, Character *, int, Inventory *);
	int buildCarousel(Inventory *);
};

class MenuInterface : public NamedNode {
public:
	int unk2C;
	int unk30;
	int unk34;
	ScriptCode startUpCode;
	ScriptCode menuCode;
	int unk88;
	int unk8C;
	int unk90;
	int unk94;
	int unk98;
	int unk9C;
	int unkA0;

	MenuInterface(char *);
	~MenuInterface();
	static int bindSnapshotOverlays();
	int parse(World *world, Character *character, TextStream *stream);
	int open(World *);
	int close(World *);
	static Layer *createOptionsLayer();
};

class SpeechPanel {
public:
	char characterName[32];
	char animSetName[32];
	float rect[4];
	char text[512];
	Entity *entity;

	void setVisible(int);
	void setRect(float, float, float, float);
};

class SpeechIcon {
public:
	char characterName[32];
	char animSetName[32];
	float rect[4];
	char text[512];
	Entity *entity;

	void setVisible(int);
	void setRect(float, float, float, float);
};

class InterfaceSpan {
public:
	ZeroComicoEngine *engine;
	SpeechPanel panelSpans[8];
	SpeechIcon iconSpans[16];
	int32 panelSpanCount;
	int32 iconSpanCount;

	InterfaceSpan(ZeroComicoEngine *engine);
	int parsePanel(TextStream *);
	int createPanelSprites();
	void bindPanelSprites();
	int showPanelSprites(int);
	int parseIcon(TextStream *);
	int createIconSprites();
	void bindIconSprites();
	int showIconSprites(int);
	int updateIconSprites();
};

class TextFont {
public:
	uint32 backColor;
	uint32 textColor;
	int backMode;
	Graphics::Font *font;

	bool create(const char *faceName, int height);
	int drawWrapped(void *surface, int x, int y, int width, char *text, int draw);
};

class TextOverlay {
public:
	ZeroComicoEngine *engine;
	int32 textOverlayWidth;
	int textOverlayReady;
	int textOverlayFailed;
	int textDrawX;
	int textDrawY;
	float logLineSeconds;
	TextFont *textOverlayFont;
	char logRing[66048];
	int logRingHead;
	int logRingCount;
	int logRingAge;

	TextOverlay(ZeroComicoEngine *engine);
	int initState();
	TextFont *createFont(const char *faceName, float sizePercent);
	int setFont(TextFont *font);
	int setupDraw(int, int);
	double drawText(float, float, int, const char *format, ...);
	int measureText(uint32 *, float *, const char *format, ...);
	int advanceLogRing(int);
	int drawLogLines();
};

class GameImage : public NamedNode {
public:
	Graphics::Surface *surface;
	int destRect[4];
	int sourceRect[4];
	int width;
	int height;

	GameImage();
	static int loadNamedImage(char *name);
	static int drawNamedImage(char *name);
	static void loadPointerBitmap(const char *name);
	static void *loadBitmap(const char *name, int *, int *);
	static int drawBitmap(void *, void *, int xSource, int ySource, int widthSource, int heightSource);
	int load(char *fileName);
	static void *loadFile(const char *fileName, int *width, int *height);
	int blit(int);
	void setRect(int, int, int, int, int);
	void release();
};

class DisplaySurface {
public:
	static void *lock(void *, int);
	static int unlock(void *);
};

class Display {
public:
	ZeroComicoEngine *engine;
	Graphics::Surface *captureSurface;
	int cursorHideCounter;
	int cursorHotspotX;
	int cursorHotspotY;
	int frameCount;
	int framesSinceReset;

	Display(ZeroComicoEngine *engine);
	int captureFrame();
	int restoreFrame();
	int setCursorVisible(int);
	void resetFrameCounter();
	int onFrame();
};

class TextConsole {
public:
	char text[256];
	char display[256];
	int32 blinkCounter;
	int32 length;
	int cursor;
	int viewStart;
	TextFont *font;

	TextConsole();
	static void onChar(int *charCode);
	static int parseCommand(char *);
	int handleKeys();
	static int getToken(char *);
	static int printableChar(char);
	bool updateLineEditor(void *);
	int drawLine();
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_INTERFACE_H
