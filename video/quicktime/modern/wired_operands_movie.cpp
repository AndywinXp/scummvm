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

#include "common/system.h"

#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_operands.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

// The play hint that the controller sets for a movie that is not in front
const uint32 kHintInactiveMovie = 0x0800;

// The load state of a movie whose data is all there
const float kLoadStateComplete = 100000.0f;

const QuickTime::OSType kTagUserDataPlug = MKTAG('p', 'l', 'u', 'g');

enum DateOperand {
	kOperandFirstDate = 7,
	kOperandFirstLocalDate = 13,
	kOperandLastDate = 18
};

enum MovieOperand {
	kOperandMovieVolume = 1024,
	kOperandMovieRate = 1025,
	kOperandMovieIsLooping = 1026,
	kOperandMovieLoopIsPalindrome = 1027,
	kOperandMovieTime = 1028,
	kOperandMovieDuration = 1029,
	kOperandMovieTimeScale = 1030,
	kOperandMovieWidth = 1031,
	kOperandMovieHeight = 1032,
	kOperandMovieLoadState = 1033,
	kOperandMovieTrackCount = 1034,
	kOperandMovieIsActive = 1035,
	kOperandMovieName = 1036,
	kOperandMovieId = 1037
};

// The item of the user data of the movie that starts with a text, up to the case of the letters: what comes
// after the text, or none
bool pluginValue(const ModernMovie &movie, const char *prefix, Common::Array<byte> &value) {
	const uint prefixSize = strlen(prefix);
	const Common::Array<QuickTime::UserDataItem> &items = movie.info().userData;
	for (uint i = 0; i < items.size(); i++) {
		const QuickTime::UserDataItem &item = items[i];
		if (item.type != kTagUserDataPlug || item.data.size() < prefixSize)
			continue;

		bool same = true;
		for (uint j = 0; j < prefixSize && same; j++) {
			byte given = item.data[j];
			byte wanted = (byte)prefix[j];
			if (given >= 'A' && given <= 'Z')
				given = (byte)(given - 'A' + 'a');

			same = given == wanted;
		}

		if (!same)
			continue;

		value.clear();
		for (uint j = prefixSize; j < item.data.size(); j++)
			value.push_back(item.data[j]);

		return true;
	}

	return false;
}

// The number that a string of decimal digits makes, with a sign in front or not; it stops at the first
// character that is not a digit
int32 stringToNumber(const byte *text, uint length) {
	uint32 result = 0;
	bool negative = false;
	uint index = 0;
	if (length && (text[0] == '-' || text[0] == '+')) {
		negative = text[0] == '-';
		index = 1;
	}

	for (; index < length; index++) {
		if (text[index] < '0' || text[index] > '9')
			break;

		result = (uint32)(text[index] - '0') + 10u * result;
	}

	return (int32)(negative ? 0u - result : result);
}

// The provider of the operands that read the date and the time of the host
class DateOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		// The host only tells the local time, so the universal operands give it too
		TimeDate date = TimeDate();
		if (g_system)
			g_system->getTimeAndDate(date);

		value.number = wiredDateOperand(operand, date);
		return QuickTime::kNoErr;
	}
};

// The provider of the operands of the movie
class MovieOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		ModernMovie *movie = wiredTargetMovie(context, actions, valueAtom);
		if (!movie)
			return kInvalidMovie;

		switch (operand) {
		case kOperandMovieVolume:
			value.number = (float)(int32)movie->volume();
			break;
		case kOperandMovieRate:
			value.number = (float)((double)movie->rate() / 65536.0);
			break;
		case kOperandMovieIsLooping:
		case kOperandMovieLoopIsPalindrome: {
			// The controller of the movie is asked, as it holds the loop state
			byte flag = 0;
			context.controller().doAction(operand == kOperandMovieIsLooping ? kActionGetLooping : kActionGetLoopIsPalindrome, &flag);
			value.number = (float)(int32)flag;
			break;
		}
		case kOperandMovieTime:
			value.number = (float)movie->getCurrentTime();
			break;
		case kOperandMovieDuration:
			value.number = (float)movie->duration();
			break;
		case kOperandMovieTimeScale:
			value.number = (float)movie->timeScale();
			break;
		case kOperandMovieWidth:
			value.number = (float)(movie->box().right - movie->box().left);
			break;
		case kOperandMovieHeight:
			value.number = (float)(movie->box().bottom - movie->box().top);
			break;
		case kOperandMovieLoadState:
			value.number = kLoadStateComplete;
			break;
		case kOperandMovieTrackCount:
			value.number = (float)(int32)movie->trackCount();
			break;
		case kOperandMovieIsActive:
			// The movie is active unless the controller told it to be inactive
			value.number = (movie->playHints() & kHintInactiveMovie) ? 0.0f : 1.0f;
			break;
		case kOperandMovieName:
			value.isText = true;
			value.text = wiredMovieName(*movie);
			break;
		case kOperandMovieId:
			value.number = (float)wiredMovieId(*movie);
			break;
		default:
			break;
		}

		return QuickTime::kNoErr;
	}
};

} // End of anonymous namespace

ModernMovie *wiredTargetMovie(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom) {
	if (wiredVersion(context) < QuickTime::kVersion4_12)
		return &context.movie();

	ModernMovie *target = nullptr;
	context.resolveMovie(actions, valueAtom, target);
	return target;
}

float wiredDateOperand(int32 operand, const TimeDate &date) {
	if (operand < kOperandFirstDate || operand > kOperandLastDate)
		return 0.0f;

	// The universal time and the local time have the same six numbers
	const int32 field = operand >= kOperandFirstLocalDate ? operand - kOperandFirstLocalDate : operand - kOperandFirstDate;
	switch (field) {
	case 0:
		return (float)date.tm_mday;
	case 1:
		return (float)(date.tm_mon + 1);
	case 2:
		return (float)(date.tm_year + 1900);
	case 3:
		return (float)date.tm_hour;
	case 4:
		return (float)date.tm_min;
	default:
		return (float)date.tm_sec;
	}
}

int32 wiredMovieId(const ModernMovie &movie) {
	Common::Array<byte> value;
	if (!pluginValue(movie, "movieid=", value))
		return 0;

	// The length of a string of the original is a byte
	return stringToNumber(value.data(), (uint)(byte)value.size());
}

Common::String wiredMovieName(const ModernMovie &movie) {
	Common::Array<byte> value;
	if (!pluginValue(movie, "moviename=", value))
		return Common::String();

	uint32 length = 0;
	while (length < value.size() && value[length])
		length++;

	return length ? Common::String((const char *)value.data(), length) : Common::String();
}

void createWiredDateOperands(WiredEngine &engine) {
	DateOperands *operands = new DateOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandFirstDate, kOperandLastDate, operands);
}

void createWiredMovieOperands(WiredEngine &engine) {
	MovieOperands *operands = new MovieOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandMovieVolume, kOperandMovieId, operands);
}

} // End of namespace QuickTimeModern
