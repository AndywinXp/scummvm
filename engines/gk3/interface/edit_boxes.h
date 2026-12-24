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

#ifndef GK3_INTERFACE_EDIT_BOXES_H
#define GK3_INTERFACE_EDIT_BOXES_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;

class SingleLineEditBox : public Control {
public:
	explicit SingleLineEditBox(const Rect *rect);
	SingleLineEditBox();
	explicit SingleLineEditBox(int dynamicCtor);
	~SingleLineEditBox() override;

	void draw(int surface, const RectList *clip) override;
	void update(uint32 now) override;
	int onKeyDown(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	int onLeftDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;

	virtual void setText(const char *text);
	virtual uint32 insertText(int pos, const char *text);
	virtual void deleteText(int pos, int count);
	virtual void clear();
	virtual void ensureCaretVisible();
	virtual void setScrollPos(int pos);
	virtual void setCaretPos(int pos);
	virtual void setModified(bool modified);
	virtual void clearModified();
	virtual void onReturnKey();
	virtual void setCaretFromPoint(const Point *point);
	virtual void sanitizeText(int pos, int count);
	virtual bool isCaretInView();
	virtual void updateCaretX();
	virtual void invalidateCaret(bool force);

	void setFont(Font *font);
	void setAutoScroll(bool autoScroll);
	void limitToChars(int maxChars);
	void limitToWidth();
	void setCaretColor(uint32 color);
	void setCaretDelay(uint32 delay);
	void cut();
	void copy();
	void paste();
	void updateMetrics();
	void resetCaretBlink();
	void moveCaretByWord(bool forward);
	uint32 getFittingLength(const char *text, uint32 length);
	void trimToWidth();
	void trimToLength(int length);
	void clampPositions();

	const Common::String &getText() const { return _text; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SingleLineEditBox *object, Persist *persist, int version);
	static SingleLineEditBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	Font *_font;
	bool _autoScroll;
	int _limits;
	int32 _maxChars;
	Point _caretSize;
	int32 _borderWidth;
	uint32 _caretColor;
	int32 _caretDelay;
	Common::String _text;
	int32 _scrollPos;
	int32 _caretPos;
	int32 _caretX;
	bool _caretVisible;
	uint32 _caretNextTime;
	bool _modified;

private:
	void init();
};

class MultiLineEditBox : public SingleLineEditBox {
public:
	MultiLineEditBox();
	explicit MultiLineEditBox(int dynamicCtor);
	~MultiLineEditBox() override;

	void draw(int surface, const RectList *clip) override;
	int onKeyDown(int key, int modifiers) override;

	uint32 insertText(int pos, const char *text) override;
	void setModified(bool modified) override;
	void onReturnKey() override;
	void setCaretFromPoint(const Point *point) override;
	void sanitizeText(int pos, int count) override;
	bool isCaretInView() override;
	void updateCaretX() override;
	void invalidateCaret(bool force) override;

	void limitToBox();
	void rewrapText(bool force);
	void moveCaretDown();
	void moveCaretUp();
	void moveCaretToLineStart();
	void moveCaretToLineEnd();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MultiLineEditBox *object, Persist *persist, int version);
	static MultiLineEditBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int32 _caretY;
	bool _wordWrapDirty;
	int32 _numLines;
	Common::Array<int32> _breakOffsets;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_EDIT_BOXES_H
