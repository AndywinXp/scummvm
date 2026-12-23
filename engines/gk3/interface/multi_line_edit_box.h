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

#ifndef GK3_INTERFACE_MULTI_LINE_EDIT_BOX_H
#define GK3_INTERFACE_MULTI_LINE_EDIT_BOX_H

#include "common/array.h"

#include "gk3/interface/single_line_edit_box.h"

namespace Gk3 {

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

private:
	int32 _caretY;
	bool _wordWrapDirty;
	int32 _numLines;
	Common::Array<int32> _breakOffsets;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MULTI_LINE_EDIT_BOX_H
