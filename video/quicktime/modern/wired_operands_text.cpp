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

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/text.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_operands.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

// The operands of a text track, which QuickTime 5 has
enum TextOperand {
	kOperandTextEditable = 6144,
	kOperandTextCopyText = 6145,          // The text between two characters that the operand gives
	kOperandTextStartSelection = 6146,
	kOperandTextEndSelection = 6147,
	kOperandTextBoxLeft = 6148,
	kOperandTextBoxTop = 6149,
	kOperandTextBoxRight = 6150,
	kOperandTextBoxBottom = 6151,
	kOperandTextLength = 6152,
	kOperandTextActiveLink = 6153,
	kOperandTextActiveLinkText = 6154
};

// What the handler of a track that is not a text track answers to the call of a text property
const ComponentResult kBadSelector = -32766;

// A text that an operand gives is a text and the number that it makes
void setText(WiredValue &value, const Common::Array<byte> &bytes) {
	value.isText = true;
	value.text.clear();
	for (uint i = 0; i < bytes.size(); i++)
		value.text += (char)bytes[i];

	value.number = wiredTextToNumber(value.text);
}

// The provider of the operands of a text track
class TextOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		MediaHandler *handler = track->handler();
		TextMediaHandler *text = handler && handler->mediaType() == kTextMediaType ? static_cast<TextMediaHandler *>(handler) : nullptr;

		switch (operand) {
		case kOperandTextEditable:
		case kOperandTextActiveLink: {
			TextPropertyData data;
			const ComponentResult result = text ? text->getTextProperty(operand == kOperandTextEditable ? kTextPropertyEditState : kTextPropertyActiveLink, data) : kBadSelector;
			if (result == QuickTime::kNoErr)
				value.number = (float)(int16)data.number;

			return result;
		}
		case kOperandTextCopyText:
			return copyText(context, *track, text, actions, valueAtom, value);
		case kOperandTextStartSelection:
		case kOperandTextEndSelection: {
			TextPropertyData data;
			const ComponentResult result = text ? text->getTextProperty(kTextPropertySelection, data) : kBadSelector;
			if (result == QuickTime::kNoErr)
				value.number = (float)(operand == kOperandTextStartSelection ? data.start : data.end);

			return result;
		}
		case kOperandTextLength: {
			TextPropertyData data;
			const ComponentResult result = text ? text->getTextProperty(kTextPropertyLength, data) : kBadSelector;
			if (result == QuickTime::kNoErr)
				value.number = (float)data.number;

			return result;
		}
		case kOperandTextActiveLinkText: {
			TextPropertyData data;
			const ComponentResult result = text ? text->getTextProperty(kTextPropertyActiveLinkText, data) : kBadSelector;
			if (result == QuickTime::kNoErr)
				setText(value, data.bytes);

			return result;
		}
		default: {
			// The four edges of the box of the text
			TextPropertyData data;
			const ComponentResult result = text ? text->getTextProperty(kTextPropertyTextBox, data) : kBadSelector;
			if (result == QuickTime::kNoErr) {
				if (operand == kOperandTextBoxLeft)
					value.number = (float)data.box.left;
				else if (operand == kOperandTextBoxTop)
					value.number = (float)data.box.top;
				else if (operand == kOperandTextBoxRight)
					value.number = (float)data.box.right;
				else
					value.number = (float)data.box.bottom;
			}

			return result;
		}
		}
	}

private:
	// The characters between two that the operand names: the selection is moved there for a moment, the selected text is
	// taken, and the selection is put back
	ComponentResult copyText(WiredContext &context, ModernTrack &track, TextMediaHandler *text, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameters parameters(context, actions, valueAtom);
		TextPropertyData selection;
		ComponentResult result = parameters.readLong(1, selection.start);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(2, selection.end);
		if (result != QuickTime::kNoErr)
			return result;

		ModernMovie &movie = context.movie();
		QuickTime::TimeValue movieTime = movie.getCurrentTime();
		if (movieTime == movie.duration())
			movieTime--;

		const QuickTime::TimeValue sampleTime = track.edits().mediaTimeAt(movieTime);
		if (!text)
			return kBadSelector;

		TextPropertyData saved;
		result = text->getTextProperty(kTextPropertySelection, saved);
		if (result != QuickTime::kNoErr)
			return result;

		result = text->setTextProperty(sampleTime, kTextPropertySelection, selection);
		if (result != QuickTime::kNoErr)
			return result;

		TextPropertyData copied;
		result = text->getTextProperty(kTextPropertyText, copied);
		if (result != QuickTime::kNoErr)
			return result;

		result = text->setTextProperty(sampleTime, kTextPropertySelection, saved);
		if (result != QuickTime::kNoErr)
			return result;

		setText(value, copied.bytes);
		return result;
	}
};

} // End of anonymous namespace

void createWiredTextOperands(WiredEngine &engine) {
	TextOperands *operands = new TextOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandTextEditable, kOperandTextActiveLinkText, operands);
}

} // End of namespace QuickTimeModern
