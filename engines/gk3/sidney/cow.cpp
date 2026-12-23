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

#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/sidney/cow.h"
#include "gk3/sidney/sidney_content_node.h"
#include "gk3/sidney/sidney_content_node_image.h"
#include "gk3/sidney/sidney_content_node_list.h"
#include "gk3/sidney/sidney_content_node_p.h"
#include "gk3/sidney/sidney_content_node_text.h"

namespace Gk3 {

static const int32 kParagraphNodeHeight = 15;
static const int32 kLineBreakNodeHeight = 0;

Cow::Cow() : YyScan(100), _currentNode(nullptr), _italic(false), _bold(false), _underline(false), _fontSize(0) {
	_fontStack.push_back("f_times");
	_linkStack.push_back("");
}

Cow::~Cow() {
}

void Cow::yyError(const char *message, ...) {
	if (Gk3Engine::isDeveloperMode())
		warning("Syntax not Handled.");
}

StdDeque<SidneyContentNode *> *Cow::finishNodes() {
	if (_currentNode) {
		_nodes.push_back(_currentNode);
		_currentNode = nullptr;
	}

	return &_nodes;
}

void Cow::reset() {
	while (_nodes.size())
		_nodes.pop_back();

	while (_fontStack.size() > 1)
		_fontStack.pop_back();

	delete _currentNode;
	_currentNode = nullptr;
	_bold = false;
	_italic = false;
}

void Cow::setTitle(const Common::String &title) {
	if (Gk3Engine::isDeveloperMode())
		warning("Title string: %s", title.c_str());
}

void Cow::setBodyColor(int kind, int color) {
	if (kind == 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Background color change to %d.", color);
	}
}

void Cow::setBodyBackground(int kind, const Common::String &name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Background change picture to %s.", name.c_str());
}

void Cow::finishBody() {
	if (Gk3Engine::isDeveloperMode())
		warning("Background finished. Process it now.");
}

void Cow::setFontSize(int size) {
	if (Gk3Engine::isDeveloperMode())
		warning("Font change to %d.", size);
}

void Cow::endFont() {
	if (Gk3Engine::isDeveloperMode())
		warning("End last font, go to default.");

	if (_fontStack.size() > 1)
		_fontStack.pop_back();
}

void Cow::addText(const Common::String &text) {
	if (Gk3Engine::isDeveloperMode())
		warning("Text Added.");

	Common::String source = text;
	uint32 position = 0;

	while (true) {
		uint32 found = source.find(' ', position);

		if (found == Common::String::npos)
			found = source.find('\t', position);

		if (found == Common::String::npos)
			found = source.find('\r', position);

		if (found == Common::String::npos)
			found = source.find('\n', position);

		if (found == Common::String::npos)
			break;

		position = found;

		if (found != source.size()) {
			do {
				if (!Common::isSpace(source[position]))
					break;

				position++;
			} while (source.size() != position);
		}

		source.replace(found, position - found, " ");
	}

	SidneyContentNodeText *textNode;

	if (_currentNode && (_currentNode->getNodeType() == 0 || _currentNode->getNodeType() == 2)) {
		textNode = static_cast<SidneyContentNodeText *>(_currentNode);
	} else {
		if (_currentNode)
			_nodes.push_back(_currentNode);

		textNode = new SidneyContentNodeText();
		_currentNode = textNode;
	}

	Font *font = g_engine->getFontMgr()->getFont(buildFontName(_fontStack.back()).c_str());

	textNode->addText(source, font, _linkStack.back(), _bold, _italic);
}

void Cow::addNumber(int value) {
	if (Gk3Engine::isDeveloperMode())
		warning("Number as text to add: %d.", value);

	addText(Common::String::format("%d", value));
}

void Cow::setList(bool begin, bool ordered) {
	if (ordered) {
		if (begin) {
			if (Gk3Engine::isDeveloperMode())
				warning("Ordered List started.");
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Ordered List finished.");
		}
	} else if (begin) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unordered List started.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Unordered List finished.");
	}

	if (!begin) {
		if (_currentNode)
			_nodes.push_back(_currentNode);

		_currentNode = nullptr;
	}
}

void Cow::addListItem() {
	if (Gk3Engine::isDeveloperMode())
		warning("Next list item being processed.");

	if (_currentNode)
		_nodes.push_back(_currentNode);

	_currentNode = new SidneyContentNodeList();
}

void Cow::addImage(const Common::String &name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Add picture: %s.", name.c_str());

	Common::String spriteName;

	if (name.empty())
		warning("Cow::addImage(): the image name is empty");
	else if (name.size() > 1)
		spriteName = Common::String(name.c_str() + 1, name.size() - 2);

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeImage *imageNode = new SidneyContentNodeImage();

	_currentNode = imageNode;
	imageNode->setSprite(spriteName);
}

void Cow::modifyImageAlignment(int alignment, bool done) {
	if (Gk3Engine::isDeveloperMode())
		warning("Modify picture alignment, enum: %d , Done? %d.", alignment, done);
}

void Cow::modifyImageValue(int kind, int value, bool done) {
	if (Gk3Engine::isDeveloperMode())
		warning("Modify picture with alignment: %d, Done? %d.", kind, done);
}

void Cow::setFont(const Common::String &fontName) {
	if (Gk3Engine::isDeveloperMode())
		warning("Font change to %s.", fontName.c_str());

	Common::String name;

	if (fontName.empty())
		warning("Cow::setFont(): the font name is empty");
	else if (fontName.size() > 1)
		name = Common::String(fontName.c_str() + 1, fontName.size() - 2);

	if (g_engine->getFontMgr()->getFont(name.c_str()))
		_fontStack.push_back(name);
}

void Cow::setBold(bool on) {
	if (on) {
		if (Gk3Engine::isDeveloperMode())
			warning("setting font to bold.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("clearing font from bold.");
	}

	_bold = on;
}

void Cow::setItalic(bool on) {
	if (on) {
		if (Gk3Engine::isDeveloperMode())
			warning("setting font to italic.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("clearing font from italic.");
	}

	_italic = on;
}

void Cow::setParagraph(bool begin, int alignment) {
	if (alignment) {
		switch (alignment) {
		case 1:
			if (Gk3Engine::isDeveloperMode())
				warning("Paragraph started aligned to the left.");

			break;
		case 2:
			if (Gk3Engine::isDeveloperMode())
				warning("Paragraph started aligned to the right.");

			break;
		case 3:
			if (Gk3Engine::isDeveloperMode())
				warning("Paragraph started aligned to center.");

			break;
		default:
			break;
		}
	} else if (begin) {
		if (Gk3Engine::isDeveloperMode())
			warning("Paragraph started.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Paragraph ending.");
	}

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeP *paragraphNode = new SidneyContentNodeP();

	paragraphNode->setHeight(kParagraphNodeHeight);
	_currentNode = paragraphNode;
}

void Cow::addLineBreak() {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a line break.");

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeP *lineBreakNode = new SidneyContentNodeP();

	lineBreakNode->setHeight(kLineBreakNodeHeight);
	_currentNode = lineBreakNode;
}

void Cow::addHorizontalRule(int alignment, int width) {
	if (alignment) {
		switch (alignment) {
		case 1:
			if (width) {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line left with width %d.", width);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line left.");
			}

			break;
		case 2:
			if (width) {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line right with width %d.", width);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line right.");
			}

			break;
		case 3:
			if (width) {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line center with width %d.", width);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line center.");
			}

			break;
		default:
			break;
		}
	} else if (width) {
		if (Gk3Engine::isDeveloperMode())
			warning("Horiz. Line no alignment with width %d.", width);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Horiz. Line no alignment, no width.");
	}

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeImage *imageNode = new SidneyContentNodeImage();

	imageNode->setSprite("horizontalrule");
	_currentNode = imageNode;
}

void Cow::startLink(const Common::String &link) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a link: %s.", link.c_str());

	Common::String target;

	if (link.empty())
		warning("Cow::startLink(): the link is empty");
	else if (link.size() > 1)
		target = Common::String(link.c_str() + 1, link.size() - 2);

	_linkStack.push_back(target);
}

void Cow::addLinkToNumber(const Common::String &link, int number) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a link: %s to the integer %d.", link.c_str(), number);
}

void Cow::endLink() {
	if (_linkStack.size() > 1)
		_linkStack.pop_back();
}

void Cow::addNameLink(const Common::String &name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a name link: %s.", name.c_str());
}

void Cow::addVariable(const Common::String &name, const Common::String &value) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a variable: %s with value: %s.", name.c_str(), value.c_str());
}

Common::String Cow::buildFontName(Common::String baseName) {
	if (_italic)
		baseName += "_i";

	if (_bold)
		baseName += "_b";

	if (_linkStack.size() > 1)
		baseName += "_l";
	else if (_underline)
		baseName += "_u";

	if (_fontSize > 0) {
		baseName += Common::String::format("%d", _fontSize);
		baseName += "_2";
	}

	return baseName;
}

int Cow::readTextChar() {
	int character = yyReadChar();

	if (character == 60)
		return -1;

	if (character <= 0) {
		yyError("unterminated string");
		yyUnput(character);
		return -1;
	}

	if (character <= 10) {
		character = yyReadChar();

		if (character == 60)
			return -1;
	}

	if (character != 92)
		return character;

	int result = yyReadChar();

	if (result <= 102) {
		if (result == 102)
			return 12;

		if (result < 48)
			return result;

		if (result > 55) {
			switch (result) {
			case '?':
				return 63;
			case 'a':
				return 7;
			case 'b':
				return 8;
			default:
				break;
			}

			return result;
		}

		int value = result - 48;
		int next;

		for (int digits = 1;; digits++) {
			next = yyReadChar();

			if (next < 48 || next > 55 || digits > 3)
				break;

			value = next + 8 * value - 48;
		}

		yyUnput(next);
		return value;
	}

	switch (result) {
	case 'n':
		return 10;
	case 'r':
		return 13;
	case 't':
		return 9;
	case 'v':
		return 11;
	default:
		break;
	}

	if (result != 120)
		return result;

	int value = 0;
	int count = 1;
	int digit;

	while (true) {
		digit = yyReadChar();

		if (digit >= 48 && digit <= 57)
			digit -= 48;
		else if (digit >= 97 && digit <= 102)
			digit -= 87;
		else if (digit >= 65 && digit <= 70)
			digit -= 55;
		else
			break;

		value = digit + 16 * value;
		count++;

		if (count > 3)
			break;
	}

	yyUnput(digit);

	if (count == 1)
		return 120;

	return value;
}

} // End of namespace Gk3
