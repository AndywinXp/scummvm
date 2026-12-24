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

#ifndef GK3_SIDNEY_CONTENT_H
#define GK3_SIDNEY_CONTENT_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/yy_parser.h"

namespace Gk3 {

class Font;
class ScrollBar;
class SearchWindow;

class SidneyContentNode : public Control {
public:
	SidneyContentNode();
	explicit SidneyContentNode(int dynamicCtor);
	~SidneyContentNode() override;

	void draw(int surface, const RectList *clip) override = 0;

	virtual void setXY(int32 x, int32 y);
	virtual void getXY(int32 *x, int32 *y);
	virtual void setWidth(int32 width) = 0;
	virtual int32 getWidth() = 0;
	virtual int32 getHeightForWidth(int32 width) = 0;
	virtual int getNodeType() = 0;
	virtual bool isInline() = 0;
	virtual bool getLinkAt(int32 x, int32 y, Common::String &link) = 0;

	static void serializeFieldsCallback(SidneyContentNode *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int32 _x;
	int32 _y;
};

class SidneyContentNodeImage : public SidneyContentNode {
public:
	SidneyContentNodeImage();
	explicit SidneyContentNodeImage(int dynamicCtor);
	~SidneyContentNodeImage() override;

	void draw(int surface, const RectList *clip) override;
	void setXY(int32 x, int32 y) override;
	void setWidth(int32 width) override;
	int32 getWidth() override;
	int32 getHeightForWidth(int32 width) override;
	int getNodeType() override;
	bool isInline() override;
	bool getLinkAt(int32 x, int32 y, Common::String &link) override;

	void setSprite(const Common::String &name);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyContentNodeImage *object, Persist *persist, int version);
	static SidneyContentNodeImage *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool _dirty;
	int32 _width;
	int _sprite;
};

class SidneyContentNodeP : public SidneyContentNode {
public:
	SidneyContentNodeP();
	explicit SidneyContentNodeP(int dynamicCtor);
	~SidneyContentNodeP() override;

	void draw(int surface, const RectList *clip) override;
	void setXY(int32 x, int32 y) override;
	void setWidth(int32 width) override;
	int32 getWidth() override;
	int32 getHeightForWidth(int32 width) override;
	int getNodeType() override;
	bool isInline() override;
	bool getLinkAt(int32 x, int32 y, Common::String &link) override;

	void setHeight(int32 height) { _height = height; }

	static void serializeFieldsCallback(SidneyContentNodeP *object, Persist *persist, int version);
	static SidneyContentNodeP *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int32 _height;
	int32 _width;
};

class SidneyContentNodeText : public SidneyContentNode {
public:
	struct TextRun {
		TextRun();

		bool persist(Persist *persist, const char *name);

		Font *font;
		int32 num;
		int32 x;
		int32 y;
		bool bold;
		bool italic;
		Common::String link;
	};

	struct LinkArea {
		LinkArea();

		bool persist(Persist *persist, const char *name);

		Rect area;
		Common::String link;
	};

	SidneyContentNodeText();
	explicit SidneyContentNodeText(int dynamicCtor);
	~SidneyContentNodeText() override;

	void draw(int surface, const RectList *clip) override;
	void setXY(int32 x, int32 y) override;
	void setWidth(int32 width) override;
	int32 getWidth() override;
	int32 getHeightForWidth(int32 width) override;
	int getNodeType() override;
	bool isInline() override;
	bool getLinkAt(int32 x, int32 y, Common::String &link) override;

	void addText(const Common::String &text, Font *font, const Common::String &link, bool bold, bool italic);
	void layout();
	void renderText(int sprite);

	static bool isNewlineChar(char character);
	static bool isBreakChar(char character);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyContentNodeText *object, Persist *persist, int version);
	static SidneyContentNodeText *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	int32 _width;
	int32 _height;
	int32 _firstLineIndent;
	Common::String _data;
	Common::Array<TextRun> _format;
	Common::Array<LinkArea> _links;
	GAutoSprite _textSprite;
	bool _dirty;
	int32 _numLines;
	Common::Array<int32> _breakOffsets;
	Common::Array<int32> _heights;

private:
	static bool persistRuns(Persist *persist, const char *name, Common::Array<TextRun> *runs, int32 kind);
	static bool persistLinks(Persist *persist, const char *name, Common::Array<LinkArea> *links, int32 kind);
};

class SidneyContentNodeList : public SidneyContentNodeText {
public:
	SidneyContentNodeList();
	explicit SidneyContentNodeList(int dynamicCtor);
	~SidneyContentNodeList() override;

	void draw(int surface, const RectList *clip) override;
	int getNodeType() override;
	bool isInline() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyContentNodeList *object, Persist *persist, int version);
	static SidneyContentNodeList *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int _sprite;
};

class Cow : public YyScan {
public:
	Cow();
	~Cow() override;

	void yyError(const char *message, ...) override;

	StdDeque<SidneyContentNode *> *finishNodes();
	void reset();
	void setTitle(const Common::String &title);
	void setBodyColor(int kind, int color);
	void setBodyBackground(int kind, const Common::String &name);
	void finishBody();
	void setFontSize(int size);
	void endFont();
	void addText(const Common::String &text);
	void addNumber(int value);
	void setList(bool begin, bool ordered);
	void addListItem();
	void addImage(const Common::String &name);
	void modifyImageAlignment(int alignment, bool done);
	void modifyImageValue(int kind, int value, bool done);
	void setFont(const Common::String &fontName);
	void setBold(bool on);
	void setItalic(bool on);
	void setParagraph(bool begin, int alignment);
	void addLineBreak();
	void addHorizontalRule(int alignment, int width);
	void startLink(const Common::String &link);
	void addLinkToNumber(const Common::String &link, int number);
	void endLink();
	void addNameLink(const Common::String &name);
	void addVariable(const Common::String &name, const Common::String &value);
	Common::String buildFontName(Common::String baseName);
	int readTextChar();

private:
	StdDeque<SidneyContentNode *> _nodes;
	SidneyContentNode *_currentNode;
	bool _italic;
	bool _bold;
	bool _underline;
	int32 _fontSize;
	Common::Array<Common::String> _fontStack;
	Common::Array<Common::String> _linkStack;
};

class SidneyContentWindow : public ParentControl, public ScrollTarget {
public:
	SidneyContentWindow();
	explicit SidneyContentWindow(int dynamicCtor);
	~SidneyContentWindow() override;

	void draw(int surface, const RectList *clip) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMove(const Point *point) override;
	void onScroll(int position) override;

	void setup(const Rect *rect, SearchWindow *parent);
	void createParser();
	void updateBackdrop(const char *spriteName);
	void setNodes(StdDeque<SidneyContentNode *> *nodes);
	void layoutNodes();
	void clear();
	bool loadHtml(const Common::String &name);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyContentWindow *object, Persist *persist, int version);
	static SidneyContentWindow *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Cow *_parser;
	ScrollBar *_scrollBar;
	int32 _pos;
	int32 _drawWidth;
	StdDeque<SidneyContentNode *> _nodes;
	SearchWindow *_parent;
	TextControl _textControl;
	ColorControl _backdrop;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_CONTENT_H
