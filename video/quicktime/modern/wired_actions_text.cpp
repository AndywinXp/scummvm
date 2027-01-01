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

#include "common/endian.h"
#include "common/events.h"
#include "common/system.h"
#include "common/util.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/text.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_params.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

// The actions of a text track, which QuickTime 5 has: 12288 to 12310 (12289 and 12290 are not actions)
enum TextAction {
	kActionTextPasteText = 12288,
	kActionTextSetTextBox = 12291,
	kActionTextSetTextStyle = 12292,
	kActionTextSetSelection = 12293,
	kActionTextSetBackgroundColor = 12294,
	kActionTextSetForegroundColor = 12295,
	kActionTextSetFace = 12296,
	kActionTextSetFont = 12297,
	kActionTextSetSize = 12298,
	kActionTextSetAlignment = 12299,
	kActionTextSetHilite = 12300,
	kActionTextSetDropShadow = 12301,
	kActionTextSetDisplayFlags = 12302,
	kActionTextSetScroll = 12303,
	kActionTextRelativeScroll = 12304,
	kActionTextFindText = 12305,
	kActionTextSetHyperTextFace = 12306,
	kActionTextSetHyperTextColor = 12307,
	kActionTextKeyEntry = 12308,
	kActionTextMouseDown = 12309,
	kActionTextSetEditable = 12310
};

// The codes from the end of the movie track actions to the first text action go to the handler of the text too, which answers
// that it does not have them
const int32 kFirstRoutedCode = 11267;

const ComponentResult kMediaTypesDontMatch = -2018;

// The size of a text style as a movie keeps it: the font, the face and the flags, the size and the colour
const uint kTextStyleSize = 12;

// The style that the 12 bytes of a movie make: numbers in big endian
TextStyle textStyleOf(const Common::Array<byte> &bytes) {
	byte raw[kTextStyleSize];
	memset(raw, 0, sizeof(raw));
	memcpy(raw, bytes.data(), MIN<uint>(bytes.size(), sizeof(raw)));

	TextStyle style;
	style.font = (int16)READ_BE_UINT16(raw);
	style.face = raw[2];
	style.flags = raw[3];
	style.size = (int16)READ_BE_UINT16(raw + 4);
	style.color = TextColor(READ_BE_UINT16(raw + 6), READ_BE_UINT16(raw + 8), READ_BE_UINT16(raw + 10));
	return style;
}

// Where the pointer is, in the coordinates of the movie: the place of the event that runs the actions when it has one, otherwise
// the place that the host says
Common::Point pointerOf(WiredContext &context) {
	const WiredEvent *event = context.event();
	if (event) {
		switch (event->type) {
		case kWiredEventClick:
		case kWiredEventClickEnd:
		case kWiredEventClickEndTrigger:
		case kWiredEventEnter:
		case kWiredEventExit:
		case kWiredEventMove:
			return event->where;
		default:
			break;
		}
	}

	if (g_system && g_system->getEventManager())
		return g_system->getEventManager()->getMousePos();

	return Common::Point();
}

// The handler of the actions of a text track
class TextActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		ModernTrack *track = context.resolveTrack(actions, action);
		if (!track)
			return kTrackNotInMovie;

		MediaHandler *handler = track->handler();
		if (!handler || handler->mediaType() != kTextMediaType)
			return kMediaTypesDontMatch;

		TextMediaHandler &text = *static_cast<TextMediaHandler *>(handler);

		// The time of the text that the action is for: now, or the last tick of a movie that is at its end
		ModernMovie &movie = context.movie();
		QuickTime::TimeValue movieTime = movie.getCurrentTime();
		if (movieTime == movie.duration())
			movieTime--;

		const QuickTime::TimeValue sampleTime = track->edits().mediaTimeAt(movieTime);
		WiredParameters parameters(context, actions, action);
		WiredParameterReader reader(context, actions, action);

		switch (command) {
		case kActionTextPasteText:
			return pasteText(text, sampleTime, parameters, reader);
		case kActionTextSetTextBox:
			return setTextBox(text, sampleTime, parameters);
		case kActionTextSetTextStyle:
			return setTextStyle(text, sampleTime, reader);
		case kActionTextSetSelection:
			return setSelection(text, sampleTime, parameters);
		case kActionTextSetBackgroundColor:
		case kActionTextSetForegroundColor:
			return setColor(text, sampleTime, parameters, command == kActionTextSetBackgroundColor ? kTextPropertyBackColor : kTextPropertyForeColor);
		case kActionTextSetFace:
			return setNumber(text, sampleTime, parameters, kTextPropertyFace);
		case kActionTextSetFont:
			return setNumber(text, sampleTime, parameters, kTextPropertyFont);
		case kActionTextSetSize:
			return setNumber(text, sampleTime, parameters, kTextPropertySize);
		case kActionTextSetDisplayFlags:
			return setNumber(text, sampleTime, parameters, kTextPropertyDisplayFlags);
		case kActionTextSetScroll:
			return setNumber(text, sampleTime, parameters, kTextPropertyScroll);
		case kActionTextSetAlignment:
			return setAlignment(text, sampleTime, parameters);
		case kActionTextSetHilite:
			return setHilite(text, sampleTime, parameters);
		case kActionTextSetDropShadow:
			return setDropShadow(text, sampleTime, parameters, reader);
		case kActionTextRelativeScroll:
			return relativeScroll(text, sampleTime, parameters);
		case kActionTextFindText:
			return findText(context, text, sampleTime, parameters);
		case kActionTextSetHyperTextFace:
			return setHyperTextFace(text, sampleTime, parameters);
		case kActionTextSetHyperTextColor:
			return setHyperTextColor(text, sampleTime, parameters);
		case kActionTextKeyEntry:
		case kActionTextSetEditable:
			return setShort(text, sampleTime, parameters, command == kActionTextKeyEntry ? kTextPropertyKeyEntry : kTextPropertyEditState);
		case kActionTextMouseDown: {
			TextPropertyData data;
			data.point = pointerOf(context);
			return text.setTextProperty(sampleTime, kTextPropertyMouseDown, data);
		}
		default:
			return kParamErr;
		}
	}

private:
	// The text, the selection, and then the text is put in its place
	ComponentResult pasteText(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters, WiredParameterReader &reader) {
		TextPropertyData pasted;
		ComponentResult result = reader.readCStringBytes(1, pasted.bytes);
		if (result != QuickTime::kNoErr)
			return result;

		// The string ends with a 0 that is not part of the text
		if (!pasted.bytes.empty())
			pasted.bytes.pop_back();

		TextPropertyData selection;
		result = parameters.readLong(2, selection.start);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(3, selection.end);
		if (result != QuickTime::kNoErr)
			return result;

		result = text.setTextProperty(sampleTime, kTextPropertySelection, selection);
		if (result != QuickTime::kNoErr)
			return result;

		return text.setTextProperty(sampleTime, kTextPropertyText, pasted);
	}

	ComponentResult setTextBox(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		int16 edges[4];
		for (uint i = 0; i < 4; i++) {
			const ComponentResult result = parameters.readShort(i + 1, edges[i]);
			if (result != QuickTime::kNoErr)
				return result;
		}

		// The parameters are the left, the top, the right and the bottom
		TextPropertyData data;
		data.box = Common::Rect(edges[0], edges[1], edges[2], edges[3]);
		return text.setTextProperty(sampleTime, kTextPropertyTextBox, data);
	}

	ComponentResult setTextStyle(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameterReader &reader) {
		Common::Array<byte> bytes;
		const ComponentResult result = reader.readBytes(1, bytes);
		if (result != QuickTime::kNoErr)
			return result;

		TextPropertyData data;
		data.style = textStyleOf(bytes);
		return text.setTextProperty(sampleTime, kTextPropertyStyle, data);
	}

	ComponentResult setSelection(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		TextPropertyData data;
		ComponentResult result = parameters.readLong(1, data.start);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(2, data.end);
		if (result != QuickTime::kNoErr)
			return result;

		return text.setTextProperty(sampleTime, kTextPropertySelection, data);
	}

	// A colour that is given as the colour of a graphics mode
	ComponentResult setColor(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters, int32 property) {
		GraphicsMode mode;
		const ComponentResult result = parameters.readGraphicsMode(1, mode);
		if (result != QuickTime::kNoErr)
			return result;

		TextPropertyData data;
		data.color = TextColor(mode.opColor[0], mode.opColor[1], mode.opColor[2]);
		return text.setTextProperty(sampleTime, property, data);
	}

	// A property that is one number of 32 bits
	ComponentResult setNumber(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters, int32 property) {
		TextPropertyData data;
		const ComponentResult result = parameters.readLong(1, data.number);
		if (result != QuickTime::kNoErr)
			return result;

		return text.setTextProperty(sampleTime, property, data);
	}

	// A property that is one number of 16 bits, of which the text takes the number that the number says
	ComponentResult setShort(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters, int32 property) {
		int16 value = 0;
		const ComponentResult result = parameters.readShort(1, value);
		if (result != QuickTime::kNoErr)
			return result;

		TextPropertyData data;
		data.number = value;
		return text.setTextProperty(sampleTime, property, data);
	}

	ComponentResult setAlignment(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		TextPropertyData data;
		const ComponentResult result = parameters.readShort(1, data.alignment);
		if (result != QuickTime::kNoErr)
			return result;

		return text.setTextProperty(sampleTime, kTextPropertyAlignment, data);
	}

	ComponentResult setHilite(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		TextPropertyData data;
		GraphicsMode mode;
		ComponentResult result = parameters.readLong(1, data.start);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(2, data.end);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readGraphicsMode(3, mode);
		if (result != QuickTime::kNoErr)
			return result;

		data.color = TextColor(mode.opColor[0], mode.opColor[1], mode.opColor[2]);
		return text.setTextProperty(sampleTime, kTextPropertyHilite, data);
	}

	ComponentResult setDropShadow(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters, WiredParameterReader &reader) {
		TextPropertyData data;
		ComponentResult result = reader.readPoint(1, data.point, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readShort(2, data.transparency);
		if (result != QuickTime::kNoErr)
			return result;

		return text.setTextProperty(sampleTime, kTextPropertyDropShadow, data);
	}

	ComponentResult relativeScroll(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		int16 deltaH = 0;
		int16 deltaV = 0;
		ComponentResult result = parameters.readShort(1, deltaH);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readShort(2, deltaV);
		if (result != QuickTime::kNoErr)
			return result;

		TextPropertyData data;
		data.point = Common::Point(deltaH, deltaV);
		return text.setTextProperty(sampleTime, kTextPropertyRelativeScroll, data);
	}

	// Look for a text, go to the time where it is, and highlight it
	ComponentResult findText(WiredContext &context, TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		int32 flags = 0;
		byte pascal[256];
		GraphicsMode mode;
		memset(pascal, 0, sizeof(pascal));

		ComponentResult result = parameters.readLong(1, flags);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readPascalString(2, pascal);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readGraphicsMode(3, mode);
		if (result != QuickTime::kNoErr)
			return result;

		// The length byte is a signed number
		const int32 length = (int8)pascal[0];
		if (length < 0)
			return kMemFullErr;

		Common::Array<byte> searched;
		searched.assign(pascal + 1, pascal + 1 + length);

		QuickTime::TimeValue foundTime = 0;
		int32 foundOffset = 0;
		result = text.findText(searched, flags, sampleTime, foundTime, foundOffset);
		if (result != QuickTime::kNoErr)
			return result;

		int16 hiliteStart;
		int16 hiliteEnd;
		if (foundTime == -1) {
			foundTime = sampleTime;
			hiliteStart = 0;
			hiliteEnd = 0;
		} else {
			if (foundTime != sampleTime)
				context.movie().setCurrentTime(foundTime);

			hiliteStart = (int16)foundOffset;
			hiliteEnd = (int16)(foundOffset + (int16)(int8)pascal[0]);
		}

		const TextColor color(mode.opColor[0], mode.opColor[1], mode.opColor[2]);
		return text.hiliteTextSample(foundTime, hiliteStart, hiliteEnd, &color);
	}

	// The face of a link: the link, and the number that is the face, which the text keeps as four bytes in the order of the
	// computer that the original runs on
	ComponentResult setHyperTextFace(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		TextPropertyData data;
		int32 fontFace = 0;
		ComponentResult result = parameters.readShort(1, data.linkIndex);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readLong(2, fontFace);
		if (result != QuickTime::kNoErr)
			return result;

		WRITE_LE_UINT32(data.face, (uint32)fontFace);
		return text.setTextProperty(sampleTime, kTextPropertyHyperTextFace, data);
	}

	ComponentResult setHyperTextColor(TextMediaHandler &text, QuickTime::TimeValue sampleTime, WiredParameters &parameters) {
		TextPropertyData data;
		GraphicsMode mode;
		ComponentResult result = parameters.readShort(1, data.linkIndex);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readGraphicsMode(2, mode);
		if (result != QuickTime::kNoErr)
			return result;

		data.color = TextColor(mode.opColor[0], mode.opColor[1], mode.opColor[2]);
		return text.setTextProperty(sampleTime, kTextPropertyHyperTextColor, data);
	}
};

} // End of anonymous namespace

void createWiredTextActions(WiredEngine &engine) {
	TextActions *actions = new TextActions();
	engine.adoptActionHandler(actions);
	engine.registerActions(kFirstRoutedCode, kActionTextSetEditable, actions);
}

} // End of namespace QuickTimeModern
