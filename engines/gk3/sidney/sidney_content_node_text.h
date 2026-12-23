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

#ifndef GK3_SIDNEY_SIDNEY_CONTENT_NODE_TEXT_H
#define GK3_SIDNEY_SIDNEY_CONTENT_NODE_TEXT_H

#include "common/array.h"

#include "gk3/base/rect.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/sidney/sidney_content_node.h"

namespace Gk3 {

class Font;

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

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_CONTENT_NODE_TEXT_H
