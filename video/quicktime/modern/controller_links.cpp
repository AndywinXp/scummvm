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

#include "video/quicktime/modern/controller.h"

#include "common/str.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The links of the movie. A movie or a track may hold the text of a link in its 'href' user data: a press on the
// picture follows it. The 'next' user data of the movie holds the link that is followed when the movie reaches its
// end. A link goes to the host, which opens the address, unless its target is the player (the host opens the movie),
// or its address names a chapter of the movie ('#' and the name), which the controller goes to.

namespace {

const OSType kHrefUserData = MKTAG('h', 'r', 'e', 'f');
const OSType kNextUserData = MKTAG('n', 'e', 'x', 't');

// The text of a link as it is written: the address between angle brackets, and the target after a T in angle brackets.
// A text without a bracket is the address itself.
struct LinkText {
	Common::String address;
	Common::String target;
	bool hasAddress;
	bool hasTarget;

	LinkText() : hasAddress(false), hasTarget(false) {}
};

void parseLinkText(const Common::String &text, LinkText &link) {
	const uint open = text.find('<');
	if (open == Common::String::npos) {
		link.address = text;
		link.hasAddress = true;
		return;
	}

	const uint close = text.find('>', open + 1);
	if (close == Common::String::npos)
		return;

	link.address = text.substr(open + 1, close - open - 1);
	link.hasAddress = true;

	const uint marker = text.find("T<", close + 1);
	if (marker == Common::String::npos)
		return;

	const uint end = text.find('>', marker + 2);
	if (end == Common::String::npos)
		return;

	link.target = text.substr(marker + 2, end - marker - 2);
	link.hasTarget = true;
}

const UserDataItem *findUserData(const Common::Array<UserDataItem> &items, OSType type) {
	for (uint i = 0; i < items.size(); i++) {
		if (items[i].type == type)
			return &items[i];
	}

	return nullptr;
}

// What an item holds, as the text up to its first zero
Common::String textOf(const UserDataItem &item) {
	Common::String text;
	for (uint i = 0; i < item.data.size() && item.data[i]; i++)
		text += (char)item.data[i];

	return text;
}

// The place of a point in the coordinates that a matrix maps to the coordinates of the display
Common::Point throughInverse(const Matrix &matrix, const Common::Point &point) {
	Matrix inverse;
	if (!matrixInverse(matrix, inverse))
		return point;

	Fixed coordinates[2] = {(Fixed)((uint32)point.x << 16), (Fixed)((uint32)point.y << 16)};
	if (transformPoints(inverse, coordinates, 1) != 0)
		return point;

	return Common::Point(fixRound(coordinates[0]), fixRound(coordinates[1]));
}

} // End of anonymous namespace

bool StandardController::findPictureLink(const Common::Point &where, Common::String &text, Common::Point &click) const {
	ModernMovie &movie = *_movie;
	const Common::Rect box = movie.box();
	const Common::Point inMovie = where + Common::Point(box.left, box.top);

	// The link of the movie is the one for the whole picture
	const UserDataItem *item = findUserData(movie.info().userData, kHrefUserData);
	if (item) {
		text = textOf(*item);
		click = throughInverse(movie.matrix(), inMovie);
		return true;
	}

	// Else the first track under the pointer that holds one, in the order that the tracks are put together
	for (uint i = 0; i < movie.activeTrackCount(); i++) {
		const ModernTrack *track = movie.activeTrack(i);
		if (!track->width() || !track->height() || !track->displayRegion().contains(inMovie.x, inMovie.y))
			continue;

		item = findUserData(track->trackInfo().userData, kHrefUserData);
		if (item) {
			text = textOf(*item);
			click = throughInverse(track->displayMatrix(), inMovie);
			return true;
		}
	}

	return false;
}

void StandardController::followPictureLink(const Common::String &text, const Common::Point &click) {
	ControllerLinkExtended link;
	link.text = text;
	link.hasClick = true;
	link.click = click;
	doAction(kActionLinkToURLExtended, &link);
}

bool StandardController::linkPress(const Common::Event &press) {
	const Common::Point where = press.mouse;
	if (!_movie || _version < kVersion4_12 || _tracking != kTrackNone)
		return false;

	ModernMovie &movie = *_movie;
	if (_visible && _layout.bar().contains(where))
		return false;

	if (badgeHit(where) || !movie.containsPoint(where + Common::Point(movie.box().left, movie.box().top)))
		return false;

	Common::String text;
	Common::Point click;
	if (!findPictureLink(where, text, click))
		return false;

	ControllerEvent event;
	event.where = where;
	event.modifiers = modifierBits(press.kbd.flags);
	event.when = ticks();
	if (!doAction(kActionMovieClick, &event))
		followPictureLink(text, click);

	return true;
}

void StandardController::linkToURL(const Common::String &text) {
	LinkText link;
	parseLinkText(text, link);

	WiredHost *host = _movie->runtime().wiredHost();
	if (_version < kVersion4_12) {
		// The address of the text is what the system opens
		if (host && link.hasAddress)
			host->openUrl(link.address);

		return;
	}

	// From 5.02 a name after a '#' is the name of a chapter of its own, and no address
	Common::String chapter;
	bool hasChapter = false;
	if (link.hasAddress && !link.address.empty() && link.address[0] == '#') {
		chapter = link.address.substr(1);
		hasChapter = true;
		if (_version >= kVersion5_02)
			link.hasAddress = false;
	}

	if (!link.hasAddress && !hasChapter)
		return;

	if (link.hasTarget && link.target.equalsIgnoreCase("quicktimeplayer")) {
		if (host && link.hasAddress)
			host->openMovieUrl(link.address);
	} else if (hasChapter) {
		linkToChapter(chapter);
	} else if (host) {
		host->openUrl(link.address);
	}
}

void StandardController::linkToChapter(const Common::String &name) {
	// A movie that has the chapter starts again at it, at the rate that it had
	byte pascal[256];
	pascal[0] = (byte)MIN<uint>(name.size(), 255);
	memcpy(pascal + 1, name.c_str(), pascal[0]);

	ControllerChapterTime request;
	request.chapterName = pascal;
	if (!doAction(kActionGetChapterTime, &request) || request.start.value < 0)
		return;

	ControllerRestart restart;
	restart.startTime = (TimeValue)request.start.value;
	if (request.start.scale && request.start.scale != _movie->timeScale())
		restart.startTime = (TimeValue)convertTimeScale(request.start.value, request.start.scale, _movie->timeScale());

	doAction(kActionRestartAtTime, &restart);
}

void StandardController::linkToURLExtended(const ControllerLinkExtended &link) {
	// The text of the link goes on as it is: the address is not made out of a base address, and
	// the place of the press does not change it
	Common::String text = link.text;
	doAction(kActionLinkToURL, &text);
}

bool StandardController::readNextLink(Common::String &text) const {
	const UserDataItem *item = findUserData(_movie->info().userData, kNextUserData);
	if (!item)
		return false;

	text = textOf(*item);
	return true;
}

void StandardController::updateNextLink() {
	_hasNextLink = _movie && findUserData(_movie->info().userData, kNextUserData);
}

bool StandardController::playbackEnded() const {
	// The movie is at the end of what it plays: there is nothing to play, or the time base ran out
	// of its range, or the movie that stands is at the end of its range in the direction of its rate
	TimeValue start, end;
	getPlayableRange(start, end);
	if (start == end)
		return true;

	if (_movie->rate()) {
		const int status = _movie->timeBase().status();
		return (status & 3) && (status & kTimeBaseAfterStopTime);
	}

	return _playRate >= 0 && _movie->getCurrentTime() >= end;
}

void StandardController::linkToNextMovieAtEnd() {
	ModernMovie &movie = *_movie;

	if (_version < kVersion5_02) {
		// The 'next' link is followed once, when the movie is at its end
		if (_nextLinkFollowed || movie.getCurrentTime() < movie.duration())
			return;

		Common::String next;
		if (!readNextLink(next))
			return;

		_nextLinkFollowed = true;
		doAction(kActionGetNextURL, &next);
		if (next.empty())
			return;

		doAction(kActionLinkToURL, &next);
		return;
	}

	TimeValue start, end;
	if (_playSelection)
		getPlayableRange(start, end);
	else
		end = movie.duration();

	if (movie.getCurrentTime() < end)
		return;

	// The filter is told once that the movie ended
	if (!_endNotified) {
		_endNotified = true;
		doAction(kActionEndOfMovie, (intptr)0);
	}

	Common::String next;
	if (!_hasNextLink || _nextLinkFollowed || !readNextLink(next))
		return;

	_nextLinkFollowed = true;
	doAction(kActionGetNextURL, &next);
	if (next.empty())
		return;

	ControllerLinkExtended link;
	link.text = next;
	doAction(kActionLinkToURLExtended, &link);
}

} // End of namespace QuickTimeModern
