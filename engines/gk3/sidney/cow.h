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

#ifndef GK3_SIDNEY_COW_H
#define GK3_SIDNEY_COW_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/game/std_deque.h"
#include "gk3/sidney/yy_scan.h"

namespace Gk3 {

class SidneyContentNode;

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

} // End of namespace Gk3

#endif // GK3_SIDNEY_COW_H
