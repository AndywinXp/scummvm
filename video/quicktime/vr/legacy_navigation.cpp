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

#include "video/quicktime/vr/legacy_navigation.h"

#include "common/keyboard.h"

namespace QuickTimeVr {

namespace {

inline uint16 readHalf(const Common::Array<byte> &bytes, uint offset) {
	return offset + 2 <= bytes.size() ? READ_BE_UINT16(&bytes[offset]) : 0;
}

inline int roundedPixels(QuickTime::Fixed value) {
	return (int)(((uint32)value + 0x8000u) >> 16);
}

} // End of anonymous namespace

LegacyNavigationPlayer::LegacyNavigationPlayer(const PlayerOptions &options)
		: LegacyPlayerBase(options, options.version == QuickTime::kVersion2_01 ? "NAVG.QTC" : "NAVG32.QTC"), _version(options.version),
		_duration(0), _shownTime(0), _active(true), _tracking(false), _nextRepeat(0), _columns(0), _rowLimit(0), _serpentine(false),
		_frameDuration(0), _currentColumn(0), _currentRow(0), _zoneWidth(0), _zoneHeight(0) {
	memset(_zones, 0, sizeof(_zones));
}

LegacyNavigationPlayer *LegacyNavigationPlayer::create(const PlayerOptions &options) {
	if (!options.source || !options.host)
		return nullptr;

	Common::ScopedPtr<LegacyNavigationPlayer> player(new LegacyNavigationPlayer(options));
	const QuickTime::TrackInfo *track = options.source->findTrack(MKTAG('v', 'i', 'd', 'e'));
	if (!track)
		return nullptr;

	player->_box = options.viewRect.isEmpty() ? Common::Rect(roundedPixels(track->width), roundedPixels(track->height)) : options.viewRect;
	if (!player->setUp())
		return nullptr;

	player->_nodeData.entry.id = kNodeId;
	player->_nodeData.entry.type = kNodeObject;
	player->_nodeData.object.imageTrackId = track->id;
	player->_host->enteringNode(kNodeId);
	return player.release();
}

// The item of the user data of the movie holds the grid: its first word is not used, then come the
// number of columns, the number of rows, 1 for a grid whose odd rows are stored from right to left,
// a word that nothing reads and the duration of a view. The first view is the one at half the
// duration of the movie.
bool LegacyNavigationPlayer::setUp() {
	const QuickTime::MovieInfo &info = _options.source->info();
	const QuickTime::UserDataItem *item = findUserData(info, MKTAG('N', 'A', 'V', 'G'));
	if (!item)
		return false;

	_columns = (int16)readHalf(item->data, 2);
	_rowLimit = (int16)(readHalf(item->data, 4) - 1);
	_serpentine = readHalf(item->data, 6) == 1;
	_frameDuration = (int16)readHalf(item->data, 10);

	// A grid without columns or without a duration for its views has no first view to work out.
	if (_columns <= 0 || _frameDuration <= 0)
		return false;

	_duration = info.duration;
	int32 initialTime = (int32)(_duration / 2);
	_currentColumn = (initialTime / _frameDuration) % _columns;
	_currentRow = (initialTime / _frameDuration) / _columns;

	buildZones();
	showCurrentView();
	return true;
}

// What a 16-bit module keeps in a word.
int32 LegacyNavigationPlayer::word(int32 value) const {
	return _version == QuickTime::kVersion2_01 ? (int32)(int16)value : value;
}

// The coordinates of a message of the mouse are unsigned words of the 32-bit module and signed ones
// of the 16-bit module.
int32 LegacyNavigationPlayer::coordinate(int value) const {
	return _version == QuickTime::kVersion2_01 ? (int32)(int16)(uint16)value : (int32)(uint16)value;
}

// A thousand times the distance over the span; the 16-bit module cuts the product to a word before
// it divides.
int32 LegacyNavigationPlayer::scaledDistance(int32 distance, int32 span) const {
	if (_version == QuickTime::kVersion2_01) {
		int16 product = (int16)((int16)distance * 1000);
		int16 divisor = (int16)span;
		return divisor == 0 ? 0 : (int16)(product / divisor);
	}

	return span == 0 ? 0 : (int32)((uint32)distance * 1000u) / span;
}

// How long a view lasts while the pointer is held: the nearer the pointer is to the edge that the
// zone is at, the longer.
int32 LegacyNavigationPlayer::repeatDelay(int direction) const {
	int32 x = _mouse.x;
	int32 y = _mouse.y;

	switch (direction) {
	case kNorth:
	case kNorthEast:
		return scaledDistance(word(y - _box.top), word(_zoneHeight - _box.top));
	case kEast:
	case kSouthEast:
		return scaledDistance(word(_box.right - x), word(_box.right - _zoneWidth));
	case kSouth:
	case kSouthWest:
		return scaledDistance(word(_box.bottom - y), word(_box.bottom - _zoneHeight));
	case kWest:
	case kNorthWest:
		return scaledDistance(word(x - _box.left), word(_zoneWidth - _box.left));
	default:
		return 1000;
	}
}

// A third of the width and of the height of the picture in each direction, counted from the origin:
// the zone of 1 is the one at the top, then they follow clockwise, and the ninth is the middle.
void LegacyNavigationPlayer::buildZones() {
	int32 third = word(_box.right) / 3;
	int32 innerLeft = word(_box.left + third);
	int32 innerRight = word(_box.right - third);

	_zoneWidth = third;
	_zoneHeight = word(_box.bottom) / 3;

	int32 innerTop = word(_zoneHeight + _box.top);
	int32 innerBottom = word(_box.bottom - _zoneHeight);
	const Zone zones[9] = {
		{innerLeft, _box.top, innerRight, innerTop},
		{innerRight, _box.top, _box.right, innerTop},
		{innerRight, innerTop, _box.right, innerBottom},
		{innerRight, innerBottom, _box.right, _box.bottom},
		{innerLeft, innerBottom, innerRight, _box.bottom},
		{_box.left, innerBottom, innerLeft, _box.bottom},
		{_box.left, innerTop, innerLeft, innerBottom},
		{_box.left, _box.top, innerLeft, innerTop},
		{innerLeft, innerTop, innerRight, innerBottom}
	};

	for (int i = 0; i < 9; i++)
		_zones[i] = zones[i];
}

// The number of the zone that holds a point. The original tests a tenth rectangle that lies in its
// memory behind the nine zones (the width and the height of a zone and the numbers of the grid,
// read as the four sides of a rectangle) before it gives up with 11.
int LegacyNavigationPlayer::hitTestZone(int32 x, int32 y) const {
	int direction;

	for (direction = 1; direction <= 10; ++direction) {
		Zone zone;

		if (direction <= 9) {
			zone = _zones[direction - 1];
		} else {
			zone.left = _zoneWidth;
			zone.top = _zoneHeight;

			if (_version == QuickTime::kVersion2_01) {
				zone.right = _columns;
				zone.bottom = _rowLimit;
			} else {
				zone.right = (int32)((uint32)(uint16)_columns | ((uint32)(uint16)_rowLimit << 16));
				zone.bottom = _currentColumn;
			}
		}

		if (x >= zone.left && x < zone.right && y >= zone.top && y < zone.bottom)
			break;
	}

	return direction;
}

// The view moves one step in a direction. The columns go round and the rows stop at the first and
// at the last but one.
void LegacyNavigationPlayer::moveOneView(int direction) {
	switch (direction) {
	case kNorth:
		--_currentRow;
		break;
	case kNorthEast:
		++_currentColumn;
		--_currentRow;
		break;
	case kEast:
		++_currentColumn;
		break;
	case kSouthEast:
		++_currentColumn;
		++_currentRow;
		break;
	case kSouth:
		++_currentRow;
		break;
	case kSouthWest:
		--_currentColumn;
		++_currentRow;
		break;
	case kWest:
		--_currentColumn;
		break;
	case kNorthWest:
		--_currentColumn;
		--_currentRow;
		break;
	default:
		break;
	}

	if (_currentColumn < 0)
		_currentColumn = _columns - 1;

	if (_columns <= _currentColumn)
		_currentColumn = 0;

	if (_currentRow < 0)
		_currentRow = 0;

	if (_currentRow >= _rowLimit)
		_currentRow = _rowLimit - 1;

	showCurrentView();

	int32 delay = repeatDelay(direction);
	if (_version == QuickTime::kVersion2_01)
		delay = (uint16)delay;

	_nextRepeat = milliseconds() + (uint32)delay;
}

// The movie goes to the time of the view. In a grid that is stored in both directions the odd rows
// run from right to left. The standard controller does not take a time that is past the end of the
// movie.
void LegacyNavigationPlayer::showCurrentView() {
	uint32 frameDuration = (uint32)(int32)_frameDuration;
	uint32 columns = (uint32)(int32)_columns;
	uint32 row = (uint32)_currentRow;
	uint32 column = (uint32)_currentColumn;
	uint32 time;

	if (_serpentine && _currentRow % 2 != 0)
		time = frameDuration * ((row + 1u) * columns - column - 1u);
	else
		time = frameDuration * (columns * row + column);

	if (time > _duration)
		return;

	_shownTime = (int32)time;

	ObjectFrame frame;
	if (objectFrame(frame))
		_host->showObjectFrame(frame);
}

bool LegacyNavigationPlayer::objectFrame(ObjectFrame &frame) const {
	frame = ObjectFrame();
	frame.movieTime = _shownTime;
	frame.start = _shownTime;
	frame.duration = _frameDuration;
	frame.clip = _box;
	return true;
}

// The cursors of the controller are the nine of its module, one for each zone, and are only shown
// while the pointer is held.
void LegacyNavigationPlayer::setDirectionCursor(int zone) {
	if (zone >= 1 && zone <= 9)
		setCursor(zone);
}

int32 LegacyNavigationPlayer::goToNode(uint32 id, uint32 validMask, const ViewState *view) {
	if (id != kNodeId && id != kNodeIdCurrent && id != kNodeIdDefault)
		return kErrNodeNotFound;

	if (!_host->leavingNode(kNodeId, kNodeId))
		return kErrUserCanceled;

	if (id == kNodeIdDefault)
		return showDefaultView();

	showCurrentView();
	_host->enteringNode(kNodeId);
	return kErrNone;
}

int32 LegacyNavigationPlayer::showDefaultView() {
	int32 initialTime = (int32)(_duration / 2);

	_currentColumn = (initialTime / _frameDuration) % _columns;
	_currentRow = (initialTime / _frameDuration) / _columns;
	showCurrentView();
	return kErrNone;
}

// A direction in degrees, counted counter-clockwise from the right, is the step to the zone in that
// direction.
int32 LegacyNavigationPlayer::nudge(int direction) {
	static const int steps[8] = {kEast, kNorthEast, kNorth, kNorthWest, kWest, kSouthWest, kSouth, kSouthEast};
	int normalized = ((direction % 360) + 360) % 360;

	moveOneView(steps[((normalized + 22) / 45) % 8]);
	return kErrNone;
}

int32 LegacyNavigationPlayer::update(ImagingMode mode) {
	showCurrentView();
	return kErrNone;
}

bool LegacyNavigationPlayer::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;
		if (!_tracking)
			return false;

		{
			int zone = hitTestZone(coordinate(event.mouse.x), coordinate(event.mouse.y));
			setDirectionCursor(zone);
			moveOneView(zone);
		}

		return true;

	case Common::EVENT_LBUTTONDOWN: {
		int32 x = coordinate(event.mouse.x);
		int32 y = coordinate(event.mouse.y);

		if (!_active || !_box.contains(x, y))
			return false;

		_mouse = event.mouse;
		int zone = hitTestZone(x, y);
		_savedCursor = cursor();
		setDirectionCursor(zone);
		moveOneView(zone);
		_tracking = true;
		return true;
	}

	case Common::EVENT_LBUTTONUP:
		if (!_tracking)
			return false;

		_tracking = false;
		restoreCursor(_savedCursor);
		return true;

	case Common::EVENT_KEYDOWN:
		if (!_keysEnabled || !_active)
			return false;

		switch (event.kbd.keycode) {
		case Common::KEYCODE_LEFT:
			moveOneView(kWest);
			return true;
		case Common::KEYCODE_UP:
			moveOneView(kNorth);
			return true;
		case Common::KEYCODE_RIGHT:
			moveOneView(kEast);
			return true;
		case Common::KEYCODE_DOWN:
			moveOneView(kSouth);
			return true;
		default:
			return false;
		}

	default:
		return false;
	}
}

void LegacyNavigationPlayer::idle() {
	if (_tracking && milliseconds() > _nextRepeat)
		moveOneView(hitTestZone(coordinate(_mouse.x), coordinate(_mouse.y)));
}

} // End of namespace QuickTimeVr
