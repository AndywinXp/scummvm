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

#include "video/quicktime/modern/text.h"

#include "common/util.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

// What the actions of a text track do to the text on show: the text of the sample is edited (its bytes, the runs of
// its style, its selection), the box, the colours and the flags are set, and a change is drawn at the next task. The next
// sample brings its own text, as it did in the original.

namespace {

// unimpErr of the headers is not what a missing selector answers: that is badComponentSelector
const ComponentResult kBadSelector = -32766;

// The modes in which the editor of the text sets a style: which of the fields of the style are taken
const int kDoFont = 1;
const int kDoFace = 2;
const int kDoSize = 4;
const int kDoColor = 8;
const int kDoAll = 15;
const int kDoToggle = 32;

// The selection that reaches the end of the text, whatever its length
const int32 kToTheEnd = 0x7FFF;

// The size of the text of a description that gives none
const int16 kDefaultSize = 12;

// The ticks between two changes of the caret
const uint32 kCaretTicks = 32;

// Whether the release has the text property calls, and which properties it sets: 4.1.2 the first fourteen, 5.02 the rest
bool setsProperty(Version version, int32 property) {
	if (version >= kVersion5_02)
		return property >= kTextPropertyText && property <= kTextPropertyEditState;

	return version >= kVersion4_12 && property >= kTextPropertyText && property <= kTextPropertyScroll;
}

} // End of anonymous namespace

// The selection, kept inside the text. The editor takes a range that is the wrong way round as the same range.
void TextMediaHandler::setSelection(int32 start, int32 end) {
	const int32 size = textSize();
	start = CLIP<int32>(start, 0, size);
	end = CLIP<int32>(end, 0, size);
	_selectionStart = MIN(start, end);
	_selectionEnd = MAX(start, end);
}

// The runs of style of the sample, made to have at least the one of the description that the text shows in
void TextMediaHandler::ensureStyles() {
	if (!_sample.styles.empty())
		return;

	TextStyle style = _description.defaultStyle;
	style.startChar = 0;
	if (style.size <= 0)
		style.size = kDefaultSize;

	chooseDefaultFont(_sample, _description, style, _sample.fonts);
	_sample.styles.push_back(style);
}

// The style of the character where the selection starts
TextStyle TextMediaHandler::styleAtSelection() const {
	if (_sample.styles.empty()) {
		TextStyle style = _description.defaultStyle;
		style.startChar = 0;
		if (style.size <= 0)
			style.size = kDefaultSize;

		return style;
	}

	uint index = 0;
	for (uint i = 0; i < _sample.styles.size(); i++) {
		if (_sample.styles[i].startChar <= _selectionStart)
			index = i;
	}

	return _sample.styles[index];
}

// A run of style starts at a character: the run that the character is in is cut there
void TextMediaHandler::splitStyles(int32 offset) {
	uint index = 0;
	for (uint i = 0; i < _sample.styles.size(); i++) {
		if (_sample.styles[i].startChar <= offset)
			index = i;
	}

	if (_sample.styles[index].startChar == offset)
		return;

	TextStyle piece = _sample.styles[index];
	piece.startChar = offset;
	_sample.styles.insert_at(index + 1, piece);
}

// The characters that are selected are given the parts of a style that the mode takes. With the toggle mode a face that all
// of them have is taken off, and otherwise it is put on all of them.
void TextMediaHandler::applyStyle(int mode, const TextStyle &style) {
	if (_selectionStart == _selectionEnd)
		return;

	ensureStyles();
	splitStyles(_selectionStart);
	if (_selectionEnd < textSize())
		splitStyles(_selectionEnd);

	bool allHaveFace = true;
	for (uint i = 0; i < _sample.styles.size(); i++) {
		const TextStyle &run = _sample.styles[i];
		if (run.startChar >= _selectionStart && run.startChar < _selectionEnd && (run.face & style.face) != style.face)
			allHaveFace = false;
	}

	for (uint i = 0; i < _sample.styles.size(); i++) {
		TextStyle &run = _sample.styles[i];
		if (run.startChar < _selectionStart || run.startChar >= _selectionEnd)
			continue;

		if (mode & kDoFont)
			run.font = style.font;

		if (mode & kDoFace) {
			if (!(mode & kDoToggle))
				run.face = style.face;
			else if (allHaveFace)
				run.face &= (uint8)~style.face;
			else
				run.face |= style.face;
		}

		if (mode & kDoSize)
			run.size = style.size;

		if (mode & kDoColor)
			run.color = style.color;
	}
}

// The selected characters go
void TextMediaHandler::deleteSelection() {
	if (_selectionStart == _selectionEnd)
		return;

	const int32 first = _selectionStart;
	const int32 count = _selectionEnd - _selectionStart;
	_sample.text.erase(_sample.text.begin() + first, _sample.text.begin() + first + count);

	// A run that started inside what went now starts where it was; a run that started after it moves up. A run that is left
	// empty is taken out.
	for (uint i = 0; i < _sample.styles.size(); i++) {
		TextStyle &run = _sample.styles[i];
		if (run.startChar >= first + count)
			run.startChar -= count;
		else if (run.startChar > first)
			run.startChar = first;
	}

	for (uint i = 0; i + 1 < _sample.styles.size();) {
		if (_sample.styles[i].startChar == _sample.styles[i + 1].startChar && i + 1 < _sample.styles.size())
			_sample.styles.remove_at(i);
		else
			i++;
	}

	_selectionEnd = _selectionStart;
}

// Characters go in before the selection, which stays after them, and have the style of the run that they join
void TextMediaHandler::insertBytes(const byte *data, uint32 size) {
	if (!size)
		return;

	const int32 first = _selectionStart;
	Common::Array<byte> inserted;
	inserted.assign(data, data + size);
	_sample.text.insert_at(first, inserted);

	for (uint i = 0; i < _sample.styles.size(); i++) {
		if (_sample.styles[i].startChar > first)
			_sample.styles[i].startChar += size;
	}

	_selectionStart += size;
	_selectionEnd += size;
}

// A key that is typed into the text: a character replaces the selection, and the keys of the editor move or erase
bool TextMediaHandler::typeKey(int16 key) {
	switch (key) {
	case 3:
	case 5:
	case 9:
	case 11:
	case 12:
	case 16:
	case 27:
		return false;
	case 1:
		setSelection(0, 0);
		break;
	case 4:
		setSelection(kToTheEnd, kToTheEnd);
		break;
	case 8:
		if (_selectionStart == _selectionEnd && _selectionStart > 0)
			_selectionStart--;

		deleteSelection();
		break;
	case 13: {
		const byte lineBreak = 13;
		deleteSelection();
		insertBytes(&lineBreak, 1);
		break;
	}
	case 28:
		setSelection(_selectionStart == _selectionEnd ? _selectionStart - 1 : _selectionStart, _selectionStart == _selectionEnd ? _selectionStart - 1 : _selectionStart);
		break;
	case 29:
		setSelection(_selectionStart == _selectionEnd ? _selectionEnd + 1 : _selectionEnd, _selectionStart == _selectionEnd ? _selectionEnd + 1 : _selectionEnd);
		break;
	case 30:
	case 31: {
		// A line up or down, at the same place across; the first line goes to the start and the last one to the end
		const Common::Point caret = _layout.pointOf(_selectionStart);
		const uint line = _layout.lineOf(_selectionStart);
		int32 target;
		if (key == 30)
			target = line == 0 ? 0 : _layout.offsetAt(Common::Point(caret.x, _layout.line(line - 1).top));
		else
			target = line + 1 >= _layout.lineCount() ? textSize() : _layout.offsetAt(Common::Point(caret.x, _layout.line(line + 1).top));

		setSelection(target, target);
		break;
	}
	default:
		if (key >= 32) {
			const byte character = (byte)key;
			deleteSelection();
			insertBytes(&character, 1);
		}

		break;
	}

	showCaret();
	textChanged();
	return true;
}

// A click in the text puts the caret at the character nearest to the place
void TextMediaHandler::clickAt(const Common::Point &where) {
	Common::Point local;
	if (!trackPoint(where, local))
		return;

	const uint32 offset = _layout.offsetAt(textPoint(local));
	setSelection((int32)offset, (int32)offset);
	showCaret();
}

// A change of the text is laid out and drawn at the next task
void TextMediaHandler::textChanged() {
	setCapabilities(kHandlerWantsTime, kHandlerWantsTime);
	relayout();
	_redrawRequested = true;
	invalidate();
}

// The characters that are highlighted and the colour: the highlight that hiliteTextSample() gave for the sample on show, else the
// one of the properties when the sample has none of its own, else the one of the sample. False when nothing is highlighted.
bool TextMediaHandler::highlightRange(int32 &start, int32 &end, TextColor &color) {
	// A highlight that was drawn goes when the sample changes
	if (_hiliteSeed && _hiliteSample != _state.sampleNumber) {
		_hiliteSeed = false;
		_hasHiliteColor = false;
		_hiliteSample = -1;
	}

	const bool fromFourOneTwo = host().version() >= kVersion4_12;
	const bool sampleActive = _state.highlightStart != -1 && _state.highlightEnd != _state.highlightStart;
	const bool handlerActive = _hiliteSample == _state.sampleNumber && _hiliteStart != -1 && _hiliteEnd != _hiliteStart;
	const bool overrideActive = fromFourOneTwo && _hasOverrides && _overrideHiliteStart != _overrideHiliteEnd;
	if (!handlerActive && !sampleActive && !overrideActive)
		return false;

	if (_hasHiliteColor)
		color = _hiliteColor;

	if (handlerActive) {
		start = _hiliteStart;
		end = _hiliteEnd;
	} else if (fromFourOneTwo && !sampleActive) {
		start = _overrideHiliteStart;
		end = _overrideHiliteEnd;
		color = _overrideHiliteColor;
	}

	_hiliteSeed = true;
	return true;
}

// The characters that a text that highlights by colour draws in the colour of the highlight: the
// ones that the handler highlighted, or else the ones of the sample or of the karaoke step. A
// highlight that was drawn goes when the sample changes, as for the highlight that is a bar.
bool TextMediaHandler::colorHighlightRange(bool continuous, int32 &start, int32 &end, TextColor &color) {
	if (_hiliteSeed && _hiliteSample != _state.sampleNumber) {
		_hiliteSeed = false;
		_hasHiliteColor = false;
		_hiliteSample = -1;
	}

	const bool sampleActive = _state.highlightStart != -1 && (_state.highlightStart != _state.highlightEnd || (_state.highlightEnd > 0 && continuous));
	const bool handlerActive = _hiliteSample == _state.sampleNumber && _hiliteStart != -1 && _hiliteEnd != _hiliteStart;
	if (!sampleActive && !handlerActive)
		return false;

	if (handlerActive) {
		start = _hiliteStart;
		end = _hiliteEnd;
	} else {
		start = _state.highlightStart;
		end = _state.highlightEnd;
	}

	// A karaoke that goes on highlights from the first character
	if (_sample.hasKaraoke && continuous)
		start = 0;

	color = _hasHiliteColor ? _hiliteColor : TextColor(0xFFFF, 0, 0xFFFF);
	_hiliteSeed = true;
	return true;
}

// Highlight characters of the sample that is on show at a movie time
ComponentResult TextMediaHandler::hiliteTextSample(TimeValue sampleTime, int16 start, int16 end, const TextColor *color) {
	if (host().version() >= kVersion5_02) {
		_state.highlightStart = -1;
		_state.highlightEnd = -1;
	}

	_hiliteStart = start;
	_hiliteEnd = end;
	_hiliteSample = sampleAt(host().edits().mediaTimeAt(sampleTime));
	_hasHiliteColor = color != nullptr;
	if (color)
		_hiliteColor = *color;

	_hiliteSeed = false;
	_redrawRequested = true;
	invalidate();
	return kNoErr;
}

// Move the box of the text by a distance, as far as the track lets it go
ComponentResult TextMediaHandler::setRelativeScroll(const TextPropertyData &data, bool &moved) {
	Common::Rect box = textBoxOf(_sample, _description);
	const Common::Rect bounds(0, 0, (int16)_width, (int16)_height);
	int16 deltaH = (int16)data.point.x;
	int16 deltaV = (int16)data.point.y;
	moved = false;

	if (deltaH) {
		bool canMove;
		if (deltaH >= 0) {
			canMove = bounds.left != box.left;
			if (canMove && (int16)(bounds.left - box.left) < deltaH)
				deltaH = (int16)(bounds.left - box.left);
		} else {
			canMove = box.right != bounds.right;
			if (canMove && (int16)(box.right - bounds.right) < -(int32)deltaH)
				deltaH = (int16)(bounds.right - box.right);
		}

		if (canMove) {
			moved = true;
			box.translate(deltaH, 0);
		}
	}

	if (deltaV) {
		bool canMove;
		if (deltaV >= 0) {
			canMove = bounds.top != box.top;
			if (canMove && (int16)(bounds.top - box.top) < deltaV)
				deltaV = (int16)(bounds.top - box.top);
		} else {
			canMove = box.bottom != bounds.bottom;
			if (canMove && (int16)(box.bottom - bounds.bottom) < -(int32)deltaV)
				deltaV = (int16)(bounds.bottom - box.bottom);
		}

		if (canMove) {
			moved = true;
			box.translate(0, deltaV);
		}
	}

	if (moved) {
		_sample.hasTextBox = true;
		_sample.textBox = box;
	}

	return kNoErr;
}

ComponentResult TextMediaHandler::setTextProperty(TimeValue mediaTime, int32 property, const TextPropertyData &data) {
	const Version version = host().version();
	if (version < kVersion4_12)
		return kBadSelector;

	// The properties that the release does not have are ignored
	if (!setsProperty(version, property))
		return kNoErr;

	const bool editing = version >= kVersion5_02;

	switch (property) {
	case kTextPropertyText:
	case kTextPropertyTextBytes:
		if (!editing) {
			// 4.1.2 puts the whole text in the place of the text that there is
			setSelection(0, kToTheEnd);
			deleteSelection();
			insertBytes(data.bytes.data(), data.bytes.size());
			break;
		}

		// 5.02 changes a text that may be changed: what is selected goes, and the text goes in its place
		if (!(_editState & 2))
			break;

		deleteSelection();
		insertBytes(data.bytes.data(), data.bytes.size());
		break;
	case kTextPropertyStyle:
		applyStyle(kDoAll, data.style);
		break;
	case kTextPropertySelection:
		setSelection(data.start, data.end);
		break;
	case kTextPropertyBackColor:
		_description.background = data.color;
		_state.background = data.color;
		break;
	case kTextPropertyForeColor: {
		TextStyle style;
		style.color = data.color;
		applyStyle(kDoColor, style);
		break;
	}
	case kTextPropertyFace: {
		// A number that has something in its upper half switches the faces on and off
		TextStyle style;
		style.face = (uint8)data.number;
		applyStyle((data.number & 0xFFFF0000) ? kDoFace | kDoToggle : kDoFace, style);
		break;
	}
	case kTextPropertyFont: {
		TextStyle style;
		style.font = (int16)data.number;
		applyStyle((data.number & 0xFFFF0000) ? kDoFont | kDoToggle : kDoFont, style);
		break;
	}
	case kTextPropertySize: {
		TextStyle style;
		style.size = (int16)data.number;
		applyStyle((data.number & 0xFFFF0000) ? kDoSize | kDoToggle : kDoSize, style);
		break;
	}
	case kTextPropertyAlignment:
		_description.justification = data.alignment;
		_state.justification = data.alignment;
		break;
	case kTextPropertyHilite:
		// The highlight of the sample is given up in favor of this one
		if (editing) {
			_state.highlightStart = -1;
			_state.highlightEnd = -1;
		}

		_overrideHiliteStart = data.start;
		_overrideHiliteEnd = data.end;
		_overrideHiliteColor = data.color;
		_hasOverrides = true;
		break;
	case kTextPropertyDropShadow:
		_sample.shadowOffsetH = (int16)data.point.x;
		_sample.shadowOffsetV = (int16)data.point.y;
		_state.shadowHorizontal = (int16)data.point.x;
		_state.shadowVertical = (int16)data.point.y;
		if (editing) {
			_sample.shadowTranslucency = data.transparency;
			_state.shadowTranslucency = data.transparency;
		}

		break;
	case kTextPropertyDisplayFlags:
		_description.displayFlags = (uint32)data.number;
		_state.displayFlags = (uint32)data.number;
		_keyed = (_state.displayFlags & kTextKeyedText) != 0;
		_overrideFlags = (uint32)data.number;
		_hasOverrides = true;
		break;
	case kTextPropertyScroll: {
		// The delay of the scroll, and what the description says about its direction; the time where the sample ends is found again
		_state.scrollDelay = data.number;
		_sample.scrollDelay = (uint32)data.number;
		setCapabilities(kHandlerWantsTime, kHandlerWantsTime);
		TimeValue end = GenericMediaHandler::nextInterestingTime(kNextTimeSyncSample, mediaTime, 0x10000, nullptr);
		if (end == -1)
			end = _media.mediaDuration;

		_state.sampleDuration = end;
		const uint32 flags = _description.displayFlags;
		_state.scrollsVertically = (flags & kTextHorizontalScroll) == 0;
		_state.scrollsSideways = (flags & kTextHorizontalScroll) != 0;
		_state.reverse = ((flags >> 8) & 1) != 0;
		_state.continuous = ((flags >> 9) & 1) != 0;
		break;
	}
	case kTextPropertyRelativeScroll: {
		bool moved = false;
		setRelativeScroll(data, moved);
		if (!moved)
			return kNoErr;

		break;
	}
	case kTextPropertyHyperTextFace:
	case kTextPropertyHyperTextColor: {
		const ComponentResult result = setHyperTextStyle(property, data);
		if (result != kNoErr)
			return result;

		break;
	}
	case kTextPropertyKeyEntry:
		if (!(_editState & 2))
			break;

		if ((uint8)data.number == 8) {
			typeKey(8);
		} else {
			const byte character = (byte)data.number;
			deleteSelection();
			insertBytes(&character, 1);
		}

		break;
	case kTextPropertyMouseDown:
		if (_editState & 2)
			clickAt(data.point);

		break;
	case kTextPropertyTextBox:
		_sample.hasTextBox = true;
		_sample.textBox = data.box;
		break;
	case kTextPropertyEditState:
		_editState = (uint16)data.number;
		break;
	default:
		return kNoErr;
	}

	textChanged();
	return kNoErr;
}

ComponentResult TextMediaHandler::getTextProperty(int32 property, TextPropertyData &data) const {
	if (host().version() < kVersion5_02)
		return kBadSelector;

	switch (property) {
	case kTextPropertyText:
		for (int32 i = _selectionStart; i < _selectionEnd; i++)
			data.bytes.push_back(_sample.text[i]);

		return kNoErr;
	case kTextPropertyStyle:
	case kTextPropertyForeColor:
	case kTextPropertyFace:
	case kTextPropertyFont:
	case kTextPropertySize: {
		const TextStyle style = styleAtSelection();
		data.style = style;
		data.color = style.color;
		data.number = property == kTextPropertyFace ? style.face : property == kTextPropertyFont ? style.font : style.size;
		return kNoErr;
	}
	case kTextPropertySelection:
		data.start = _selectionStart;
		data.end = _selectionEnd;
		return kNoErr;
	case kTextPropertyBackColor:
		data.color = _state.background;
		return kNoErr;
	case kTextPropertyAlignment:
		data.alignment = _description.justification;
		return kNoErr;
	case kTextPropertyHilite:
		data.start = _overrideHiliteStart;
		data.end = _overrideHiliteEnd;
		data.color = _overrideHiliteColor;
		return kNoErr;
	case kTextPropertyDropShadow:
		data.point = Common::Point(_state.shadowHorizontal, _state.shadowVertical);
		data.transparency = _state.shadowTranslucency;
		return kNoErr;
	case kTextPropertyDisplayFlags:
		data.number = (int32)_state.displayFlags;
		return kNoErr;
	case kTextPropertyScroll:
		data.number = _state.scrollDelay;
		return kNoErr;
	case kTextPropertyHyperTextFace:
	case kTextPropertyHyperTextColor:
		return getHyperTextStyle(property, data);
	case kTextPropertyTextBox:
		data.box = textBoxOf(_sample, _description);
		return kNoErr;
	case kTextPropertyEditState:
		data.number = _editState;
		return kNoErr;
	case kTextPropertyLength:
		data.number = textSize();
		return kNoErr;
	case kTextPropertyActiveLink:
		data.number = _hasLinkBehaviors ? (int16)_activeLink : 0;
		return kNoErr;
	case kTextPropertyActiveLinkText:
		return getActiveLinkText(data);
	default:
		return kNoErr;
	}
}

// The caret of the editor is shown after a click and after a key, when the editor is active and nothing is selected
void TextMediaHandler::showCaret() {
	if (_keyFocus && _selectionStart == _selectionEnd)
		_caretVisible = true;
}

// The editor becomes active or stops being: an active editor with nothing selected shows its caret, with a selection it
// shows the selection, and one that is not active shows neither
void TextMediaHandler::activateEditor(bool active) {
	if (active == _keyFocus)
		return;

	_keyFocus = active;
	_caretVisible = active && _selectionStart == _selectionEnd;
	_redrawRequested = true;
}

// A task of a text that takes keys: the caret blinks when the time of a blink has gone by since the last change
void TextMediaHandler::idleEditor() {
	if (!_keyFocus || _selectionStart != _selectionEnd)
		return;

	const uint32 now = eventTicks();
	if (_caretTime + kCaretTicks >= now)
		return;

	_caretVisible = !_caretVisible;
	_caretTime = now;
	_redrawRequested = true;
}

// The end of a line the way the editor counts it: where the next line starts, so that the character that breaks the line
// belongs to it
int TextMediaHandler::editorLineEnd(uint line) const {
	return line + 1 < _layout.lineCount() ? (int)_layout.line(line + 1).start : (int)_layout.length();
}

// What the editor shows over the text: the caret, a column of pixels turned to the opposite colour at the edge of the
// character where the selection is, or the selected characters with the colours of the text and of the highlight swapped
void TextMediaHandler::drawEditor(const TextPixels &pixels, int originX, int originY) {
	if (_layout.lineCount() == 0)
		return;

	Graphics::ManagedSurface &surface = _image->surface();
	Common::Array<Common::Rect> rects;
	if (_selectionStart == _selectionEnd) {
		if (!_caretVisible)
			return;

		const uint line = _layout.lineOf(_selectionStart);
		const TextLine &row = _layout.line(line);
		const int column = originX + _layout.pointOf(_selectionStart).x;
		const int top = originY + row.top;
		if (_description.justification == kTextJustifyRight)
			rects.push_back(Common::Rect(column, top, column + 1, top + row.height));
		else
			rects.push_back(Common::Rect(column - 1, top, column, top + row.height));

		invertRects(surface, rects, trackRect(), pixels);
		return;
	}

	int rangeStart = _selectionStart;
	int rangeEnd = MIN(_selectionEnd, textSize());
	const uint firstLine = _layout.lineOf(rangeStart);
	uint lastLine = MAX(_layout.lineOf(rangeEnd), firstLine);
	if ((int)_layout.line(lastLine).start == rangeEnd && lastLine > firstLine)
		lastLine--;

	const Common::Rect box = _state.textBounds;
	const Common::Rect view = trackRect();
	const uint count = lastLine - firstLine + 1;

	highlightEditorLine(rects, firstLine, rangeStart, MIN(editorLineEnd(firstLine), rangeEnd), originX, originY, view);
	if (count > 1) {
		if (count > 2) {
			// The lines between are highlighted as one block, as wide as the box of the text
			const TextLine &top = _layout.line(firstLine + 1);
			const TextLine &bottom = _layout.line(count > 3 ? lastLine - 1 : firstLine + 1);
			rects.push_back(Common::Rect(box.left, originY + top.top, box.right, originY + bottom.top + bottom.height));
		}

		highlightEditorLine(rects, lastLine, _layout.line(lastLine).start, rangeEnd, originX, originY, view);
	}

	hiliteRects(surface, rects, view, pixels.pixel(_description.background), pixels.pixel(_defaultHighlight));
}

// The rectangle that the characters of a range of a line take. A line of one character, with its line break, is highlighted
// across; a rectangle that reaches the start or the end of the line goes on to the edge of the track.
void TextMediaHandler::highlightEditorLine(Common::Array<Common::Rect> &rects, uint line, int rangeStart, int rangeEnd, int originX, int originY,
		const Common::Rect &view) const {
	const TextLine &row = _layout.line(line);
	Common::Rect rect(0, originY + row.top, 0, originY + row.top + row.height);
	if (editorLineEnd(line) - (int)row.start == 1) {
		rect.left = view.left;
		rect.right = view.right;
		rects.push_back(rect);
		return;
	}

	const int lineLeft = originX + row.left;
	const int lineRight = lineLeft + row.width;
	rect.left = originX + _layout.edgeOn(line, rangeStart);
	rect.right = originX + _layout.edgeOn(line, rangeEnd);
	if (rect.left == rect.right)
		return;

	if (rect.left > rect.right)
		SWAP(rect.left, rect.right);

	if (rect.left <= lineLeft)
		rect.left = view.left;

	if (rect.right >= lineRight)
		rect.right = view.right;

	rects.push_back(rect);
}

} // End of namespace QuickTimeModern
