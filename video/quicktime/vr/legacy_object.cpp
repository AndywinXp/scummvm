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

// The angles are worked out in doubles in the order of the original; a product that is added to
// another number must not be fused with it.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/vr/legacy_object.h"

#include "common/keyboard.h"
#include "common/util.h"

namespace QuickTimeVr {

namespace {

// The resources of the cursors of the object player are numbered from here.
const int kCursorBase = 128;

// The angle of the file is a number of degrees in 16.16.
const double kFixedUnit = 0.0000152587890625;

// How many times a pan that wraps is brought round before the view gives up and cuts it.
const int kMaxWrapSteps = 100000;

// A comparison of the original is written as the opposite of the one it is not, so that a number
// that is not a number takes the branch that the original took.
inline bool below(double a, double b) {
	return !(a >= b);
}

inline bool belowOrEqual(double a, double b) {
	return !(a > b);
}

inline bool equalOrUnordered(double a, double b) {
	return !(a < b || a > b);
}

// The remainder of a signed division that the processor of the original faulted on for a divisor of
// 0.
inline int32 remainderOf(int32 dividend, int32 divisor) {
	return divisor == 0 || divisor == -1 ? 0 : dividend % divisor;
}

inline uint32 quotientOf(uint32 dividend, uint32 divisor) {
	return divisor ? dividend / divisor : 0;
}

inline int32 wrapAdd(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

inline int32 wrapSub(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

inline int32 magnitude(int32 value) {
	return value < 0 ? wrapSub(0, value) : value;
}

inline int16 centerOf(int32 a, int32 b) {
	return (int16)(wrapAdd(a, b) / 2);
}

inline int roundedPixels(QuickTime::Fixed value) {
	return (int)(((uint32)value + 0x8000u) >> 16);
}

} // End of anonymous namespace

int16 legacyRadialDirection(int16 h, int16 v, const LegacyZone &zone, int16 &rowDelta, int16 &columnDelta, int16 &distance) {
	if (zone.contains(h, v))
		return 0;

	int16 horizontalOffset = (int16)(h - centerOf(zone.right, zone.left));
	int16 verticalOffset = (int16)(centerOf(zone.top, zone.bottom) - v);
	int16 direction;

	if (horizontalOffset == 0) {
		direction = verticalOffset <= 0 ? 4 : 8;
	} else {
		int32 horizontal = horizontalOffset < 0 ? -(int32)horizontalOffset : horizontalOffset;
		int32 slope = (int32)((uint32)(int32)verticalOffset << 16) / horizontal;

		// The slope is 16.16: the tangents of 30 and 60 degrees are 37837 and 113512 of 65536 times
		// the square root of 3.
		if (horizontalOffset > 0) {
			if (slope <= -113512)
				direction = 4;
			else if (slope < -37837)
				direction = 6;
			else if (slope <= 37837)
				direction = 2;
			else
				direction = slope >= 113512 ? 8 : 10;
		} else {
			if (slope <= -113512)
				direction = 4;
			else if (slope < -37837)
				direction = 5;
			else if (slope <= 37837)
				direction = 1;
			else
				direction = slope >= 113512 ? 8 : 9;
		}
	}

	if ((direction & 8) != 0)
		rowDelta = 1;
	else if ((direction & 4) != 0)
		rowDelta = -1;
	else
		rowDelta = 0;

	if ((direction & 2) != 0)
		columnDelta = -1;
	else
		columnDelta = (direction & 1) != 0;

	distance = (int16)(magnitude(horizontalOffset) + magnitude(verticalOffset));
	return direction;
}

int16 legacyRectangularDirection(int16 h, int16 v, const LegacyZone &zone, int16 &rowDelta, int16 &columnDelta, int16 &distance) {
	int16 direction = 0;
	int16 verticalDistance;
	int16 horizontalDistance;

	if (zone.top > v) {
		direction = 8;
		rowDelta = 1;
		verticalDistance = (int16)wrapSub(zone.top, v);
	} else if (zone.bottom > v) {
		verticalDistance = 0;
		rowDelta = 0;
	} else {
		direction = 4;
		rowDelta = -1;
		verticalDistance = (int16)wrapAdd(wrapSub(v, zone.bottom), 1);
	}

	if (zone.left > h) {
		++direction;
		columnDelta = 1;
		horizontalDistance = (int16)wrapSub(zone.left, h);
	} else if (zone.right > h) {
		columnDelta = 0;
		horizontalDistance = 0;
	} else {
		direction = (int16)(direction + 2);
		columnDelta = -1;
		horizontalDistance = (int16)wrapAdd(wrapSub(h, zone.right), 1);
	}

	distance = (int16)(verticalDistance + horizontalDistance);
	return direction;
}

int16 legacyDominantAxisDirection(int16 h, int16 v, const LegacyZone &zone, int16 &rowDelta, int16 &columnDelta, int16 &distance) {
	int16 direction = 0;
	int16 verticalDistance;
	int16 horizontalDistance;

	if (zone.top > v) {
		direction = 8;
		rowDelta = 1;
		verticalDistance = (int16)wrapSub(zone.top, v);
	} else if (zone.bottom > v) {
		verticalDistance = 0;
		rowDelta = 0;
	} else {
		direction = 4;
		rowDelta = -1;
		verticalDistance = (int16)wrapAdd(wrapSub(v, zone.bottom), 1);
	}

	if (h < zone.left) {
		horizontalDistance = (int16)wrapSub(zone.left, h);
		if (verticalDistance < horizontalDistance) {
			direction = 1;
			columnDelta = 1;
			verticalDistance = 0;
			rowDelta = 0;
		} else {
			horizontalDistance = 0;
			columnDelta = 0;
		}
	} else if (zone.right > h) {
		horizontalDistance = 0;
		columnDelta = 0;
	} else {
		horizontalDistance = (int16)wrapAdd(wrapSub(h, zone.right), 1);
		if (verticalDistance < horizontalDistance) {
			direction = 2;
			columnDelta = -1;
			verticalDistance = 0;
			rowDelta = 0;
		} else {
			horizontalDistance = 0;
			columnDelta = 0;
		}
	}

	distance = (int16)(horizontalDistance + verticalDistance);
	return direction;
}

int16 legacyTiltCursorIndex(double tilt) {
	if (!belowOrEqual(tilt, 78.0))
		return 2;

	if (!belowOrEqual(tilt, 56.0))
		return 4;

	if (!belowOrEqual(tilt, 34.0))
		return 6;

	if (!belowOrEqual(tilt, 11.0))
		return 8;

	if (!belowOrEqual(tilt, -11.0))
		return 10;

	if (!belowOrEqual(tilt, -34.0))
		return 12;

	if (!belowOrEqual(tilt, -56.0))
		return 14;

	if (!belowOrEqual(tilt, -78.0))
		return 16;

	return 18;
}

LegacyObjectView::LegacyObjectView() : columns(0), rows(0), framesPerView(1), frameDuration(0), navigationMode(0), animationFlags(0),
		mouseMotionScale(180.0), minPan(0.0), maxPan(0.0), minTilt(0.0), maxTilt(0.0), defaultPan(0.0), defaultTilt(0.0), panRange(0.0),
		tiltRange(0.0), panAngle(0.0), tiltAngle(0.0), currentViewOffset(0), currentSampleTime(0), currentRow(-1), currentColumn(-1) {
}

void LegacyObjectView::setSettings(const LegacyObjectRecord &record) {
	columns = (int16)record.columns;
	rows = (int16)record.rows;
	framesPerView = (int16)record.framesPerView;
	frameDuration = (int16)record.frameDuration;
	navigationMode = (int16)record.navigationMode;
	animationFlags = (int16)record.animationFlags;
	mouseMotionScale = (double)record.mouseMotionScale * kFixedUnit;
	minPan = (double)record.minPan * kFixedUnit;
	maxPan = (double)record.maxPan * kFixedUnit;
	minTilt = (double)record.minTilt * kFixedUnit;
	maxTilt = (double)record.maxTilt * kFixedUnit;
	defaultPan = (double)record.defaultPan * kFixedUnit;
	defaultTilt = (double)record.defaultTilt * kFixedUnit;
}

void LegacyObjectView::setDefaultSettings(uint32 duration, uint32 timeScale) {
	uint32 viewSeconds = quotientOf(duration, timeScale);

	columns = (int16)(quotientOf(duration, viewSeconds) >> 1);
	rows = 2;
	framesPerView = 1;
	frameDuration = (int16)viewSeconds;
	navigationMode = 0;
	animationFlags = 0;
	mouseMotionScale = 180.0;
	minPan = 0.0;
	maxPan = 360.0;
	minTilt = 0.0;
	maxTilt = 20.0;
	defaultPan = 0.0;
	defaultTilt = 0.0;
}

void LegacyObjectView::start() {
	panRange = maxPan - minPan;
	tiltRange = maxTilt - minTilt;

	if (framesPerView <= 0) {
		framesPerView = 1;
		animationFlags = 0;
	}

	if (0.0 >= mouseMotionScale)
		mouseMotionScale = 180.0;

	panAngle = defaultPan;
	tiltAngle = defaultTilt;
	updateRowAndColumnFromTime();

	if (framesPerView > 1)
		currentViewOffset = framesPerView - 1;
}

void LegacyObjectView::recompute() {
	if (!equalOrUnordered(panRange, 360.0)) {
		if (below(maxPan, panAngle))
			panAngle = maxPan;
		else if (!belowOrEqual(minPan, panAngle))
			panAngle = minPan;
	} else {
		int steps = 0;
		if (!belowOrEqual(minPan, panAngle)) {
			do {
				panAngle = panAngle + panRange;
			} while (below(panAngle, minPan) && ++steps < kMaxWrapSteps);

			if (below(panAngle, minPan))
				panAngle = minPan;
		}

		steps = 0;
		if (below(maxPan, panAngle)) {
			do {
				panAngle = panAngle - panRange;
			} while (!belowOrEqual(panAngle, maxPan) && ++steps < kMaxWrapSteps);

			if (!belowOrEqual(panAngle, maxPan))
				panAngle = maxPan;
		}
	}

	if (!belowOrEqual(tiltAngle, maxTilt))
		tiltAngle = maxTilt;
	else if (below(tiltAngle, minTilt))
		tiltAngle = minTilt;
}

void LegacyObjectView::setRowAndColumn(int16 row, int16 column) {
	int16 columnCount = columns;
	int16 rowCount = rows;
	int16 resolvedColumn = column;
	int16 resolvedRow;

	if (equalOrUnordered(panRange, 360.0)) {
		// A column of a view that turns all the way round wraps; the count of 0 would never bring
		// it back.
		for (int steps = 0; resolvedColumn < 0 && steps < 65536; steps++)
			resolvedColumn = (int16)(resolvedColumn + columnCount);

		resolvedColumn = (int16)remainderOf(resolvedColumn, columnCount);
	} else if (resolvedColumn >= 0) {
		if (columnCount <= resolvedColumn)
			resolvedColumn = (int16)(columnCount - 1);
	} else {
		resolvedColumn = 0;
	}

	resolvedRow = row;
	if (resolvedRow >= 0) {
		if (rowCount <= resolvedRow)
			resolvedRow = (int16)(rowCount - 1);
	} else {
		resolvedRow = 0;
	}

	if (columnCount == 1)
		panAngle = minPan;
	else if (!equalOrUnordered(panRange, 360.0))
		panAngle = panRange / (double)(columnCount - 1) * (double)resolvedColumn + minPan;
	else
		panAngle = panRange / (double)columnCount * (double)resolvedColumn + minPan;

	if (rowCount == 1)
		tiltAngle = minTilt;
	else
		tiltAngle = maxTilt - tiltRange / (double)(rowCount - 1) * (double)resolvedRow;
}

void LegacyObjectView::computeCell(int16 &row, int16 &column, double pan, double tilt) const {
	int16 columnCount = columns;
	int16 rowCount = rows;

	if (panRange != 0.0) {
		bool wraps = equalOrUnordered(panRange, 360.0);
		double position = (pan - minPan) / panRange;

		if (!wraps) {
			column = (int16)ftol32(position * (double)(columnCount - 1) + 0.5);
		} else {
			column = (int16)ftol32(position * (double)columnCount + 0.5);
			column = (int16)remainderOf(column, columnCount);
		}
	} else {
		column = 0;
	}

	if (tiltRange != 0.0)
		row = (int16)ftol32((maxTilt - tilt) / tiltRange * (double)(rowCount - 1) + 0.5);
	else
		row = 0;
}

int32 LegacyObjectView::sampleTime(int16 row, int16 column, int32 viewOffset) const {
	int32 viewIndex = (int32)((uint32)(int32)columns * (uint32)(int32)row + (uint32)(int32)column);
	int32 frame = (int32)((uint32)viewIndex * (uint32)(int32)framesPerView + (uint32)remainderOf(viewOffset, framesPerView));

	return (int32)((uint32)frame * (uint32)(int32)frameDuration);
}

void LegacyObjectView::updateRowAndColumnFromTime() {
	int16 row;
	int16 column;

	currentViewOffset = 0;
	computeCell(row, column, panAngle, tiltAngle);
	currentSampleTime = sampleTime(row, column, currentViewOffset);
	currentColumn = column;
	currentRow = row;
}

LegacyObjectPlayer::LegacyObjectPlayer(const PlayerOptions &options) : LegacyPlayerBase(options, "QTVRW32.QTC"), _duration(0), _shownTime(0), _active(true),
		_mouseCaptured(false), _phase(0), _buttonDown(false), _animationTick(0) {
}

LegacyObjectPlayer *LegacyObjectPlayer::create(const PlayerOptions &options) {
	if (!options.source || !options.host)
		return nullptr;

	Common::ScopedPtr<LegacyObjectPlayer> player(new LegacyObjectPlayer(options));
	const QuickTime::TrackInfo *track = options.source->findTrack(MKTAG('v', 'i', 'd', 'e'));
	if (!track)
		return nullptr;

	player->_box = options.viewRect.isEmpty() ? Common::Rect(roundedPixels(track->width), roundedPixels(track->height)) : options.viewRect;
	player->setUp(options.source->info());
	player->_nodeData.object.imageTrackId = track->id;
	player->_host->enteringNode(kNodeId);
	return player.release();
}

// The settings are the record of the movie, or those of a turntable when it has none. The first
// view is the one of the default angles; the movie is not sent there until the first update.
void LegacyObjectPlayer::setUp(const QuickTime::MovieInfo &info) {
	LegacyObjectRecord record;
	uint length = 0;

	if (readObjectRecord(info, record, length))
		_view.setSettings(record);
	else
		_view.setDefaultSettings(info.duration, info.timeScale);

	_view.start();
	_duration = info.duration;

	_nodeData.entry.id = kNodeId;
	_nodeData.entry.type = kNodeObject;
	_nodeData.object.columns = (uint32)MAX<int>(_view.columns, 0);
	_nodeData.object.rows = (uint32)MAX<int>(_view.rows, 0);
	_nodeData.object.viewStateCount = (uint16)MAX<int>(record.viewStates, 0);
	_nodeData.object.mouseMotionScale = (float)_view.mouseMotionScale;
	_nodeData.object.minPan = (float)_view.minPan;
	_nodeData.object.maxPan = (float)_view.maxPan;
	_nodeData.object.defaultPan = (float)_view.defaultPan;
	_nodeData.object.minTilt = (float)_view.minTilt;
	_nodeData.object.maxTilt = (float)_view.maxTilt;
	_nodeData.object.defaultTilt = (float)_view.defaultTilt;
	_nodeData.object.viewDuration = (uint32)MAX<int>(_view.framesPerView * _view.frameDuration, 0);
}

uint32 LegacyObjectPlayer::animationClock() const {
	return milliseconds() / 17;
}

// The movie goes to a time, as the standard controller does it: not beyond its end.
void LegacyObjectPlayer::forward(int32 movieTime) {
	if ((uint32)movieTime > _duration)
		return;

	_shownTime = movieTime;

	ObjectFrame frame;
	if (objectFrame(frame))
		_host->showObjectFrame(frame);
}

bool LegacyObjectPlayer::objectFrame(ObjectFrame &frame) const {
	int32 viewDuration = (int32)((uint32)(int32)_view.framesPerView * (uint32)(int32)_view.frameDuration);
	int32 viewStart = viewDuration ? _shownTime - _shownTime % viewDuration : _shownTime;

	frame = ObjectFrame();
	frame.movieTime = _shownTime;
	frame.start = viewStart;
	frame.duration = viewDuration;
	frame.clip = _box;
	return true;
}

void LegacyObjectPlayer::servicePlayback() {
	if (_view.framesPerView > 1)
		updatePlayback(false);
}

// The animation runs at the rate that its flags give: a positive number is the ticks that a frame
// lasts, a negative one the pause between two updates, zero a frame at every call.
void LegacyObjectPlayer::updatePlayback(bool force) {
	int32 elapsedFrames = 0;
	int16 row;
	int16 column;
	bool forced;

	_view.computeCell(row, column, _view.panAngle, _view.tiltAngle);
	bool viewChanged = _view.currentColumn != column || _view.currentRow != row;

	if (_view.framesPerView <= 1) {
		forced = force;
	} else {
		uint32 ticks = animationClock();
		uint32 animationTick = _animationTick;

		if (animationTick) {
			int32 animationFlags = _view.animationFlags;

			if (!animationFlags) {
				elapsedFrames = 1;
				_animationTick = ticks;
			} else if (animationFlags > 0) {
				elapsedFrames = (int32)(ticks - animationTick) / animationFlags;
				if (elapsedFrames > 0)
					_animationTick = animationTick + (uint32)elapsedFrames * (uint32)animationFlags;
			} else if ((int32)(ticks - animationTick) > -animationFlags) {
				elapsedFrames = 1;
				_animationTick = ticks;
			}

			if (viewChanged)
				_view.currentViewOffset = 0;
			else
				_view.currentViewOffset = remainderOf(wrapAdd(elapsedFrames, _view.currentViewOffset), _view.framesPerView);

			forced = force;
		} else {
			forced = true;
			_animationTick = ticks;
			_view.currentViewOffset = 0;
		}
	}

	if (viewChanged || elapsedFrames > 0 || forced) {
		int32 sampleTime = _view.sampleTime(row, column, _view.currentViewOffset);

		_view.currentSampleTime = sampleTime;
		_view.currentColumn = column;
		_view.currentRow = row;
		_view.setRowAndColumn(row, column);
		forward(sampleTime);
	}
}

// One step of the keys or of the pointer at the edge: to the next view of the grid in a direction
// that has one.
void LegacyObjectPlayer::stepView(int rowDelta, int columnDelta) {
	int16 row = _view.currentRow;
	int16 column = _view.currentColumn;

	for (;;) {
		column = (int16)(column + columnDelta);
		row = (int16)(row + rowDelta);

		if (row < 0 || _view.rows <= row)
			break;

		if (column >= _view.columns)
			column = (int16)remainderOf(column, _view.columns);

		if (columnDelta && _view.currentColumn == column)
			break;

		// Every view of a movie that is read from a stream that is complete can be shown.
		_view.setRowAndColumn(row, column);
		updatePlayback(false);
		return;
	}
}

// The angle is the direction of the nudge as the original took it; the view moves to the left at 0.
void LegacyObjectPlayer::nudgeView(int angle) {
	if (angle <= 22)
		stepView(0, -1);
	else if (angle <= 67)
		stepView(1, -1);
	else if (angle <= 112)
		stepView(1, 0);
	else if (angle <= 157)
		stepView(1, 1);
	else if (angle <= 202)
		stepView(0, 1);
	else if (angle <= 247)
		stepView(-1, 1);
	else if (angle <= 292)
		stepView(-1, 0);
	else if (angle > 337)
		stepView(0, -1);
	else
		stepView(-1, -1);
}

bool LegacyObjectPlayer::keyNavigation(int keycode) {
	if (!_box.contains(_mouse))
		return false;

	switch (keycode) {
	case Common::KEYCODE_LEFT:
		stepView(0, -1);
		return true;
	case Common::KEYCODE_UP:
		stepView(-1, 0);
		return true;
	case Common::KEYCODE_RIGHT:
		stepView(0, 1);
		return true;
	case Common::KEYCODE_DOWN:
		stepView(1, 0);
		return true;
	default:
		return false;
	}
}

LegacyZone LegacyObjectPlayer::boxZone() const {
	LegacyZone zone;
	zone.left = _box.left;
	zone.top = _box.top;
	zone.right = _box.right;
	zone.bottom = _box.bottom;
	return zone;
}

void LegacyObjectPlayer::setViewCursor(int index) {
	setCursor(kCursorBase + index);
}

// The cursor that tells where the view can go from where the pointer is: a direction of the pointer
// from the middle of the picture and whether the view has a neighbour that way.
void LegacyObjectPlayer::cursorForDirection(const Common::Point &point, int direction) {
	int cursor = -1;
	int cursorIndex;

	if (_view.navigationMode != 1) {
		switch (direction) {
		case 0:
			cursor = 0;
			break;
		case 1:
			cursor = 1;
			break;
		case 2:
			cursor = 2;
			break;
		case 4:
			cursor = 3;
			break;
		case 5:
			cursor = 4;
			break;
		case 6:
			cursor = 5;
			break;
		case 8:
			cursor = 6;
			break;
		case 9:
			cursor = 7;
			break;
		case 10:
			cursor = 8;
			break;
		default:
			break;
		}

		cursorIndex = cursor + 83;
		if (_buttonDown)
			cursorIndex += 9;

		setViewCursor(cursorIndex);
		return;
	}

	// The neighbour of a view is always there when the whole movie can be read: the cursors of the
	// edge of the grid are the ones for a view that has none on that side.
	switch (direction) {
	case 1: {
		int tiltCursor = legacyTiltCursorIndex(_view.tiltAngle);

		if (_view.panRange >= 360.0 || _view.columns - 1 > _view.currentColumn)
			cursor = tiltCursor;
		else
			cursor = tiltCursor + 20;

		break;
	}
	case 2: {
		int tiltCursor = legacyTiltCursorIndex(_view.tiltAngle) + 1;

		if (_view.panRange >= 360.0 || _view.currentColumn > 0)
			cursor = tiltCursor;
		else
			cursor = tiltCursor + 20;

		break;
	}
	case 4:
		cursor = _view.currentRow > 0 ? 1 : 21;
		break;
	case 8:
		cursor = _view.rows - 1 > _view.currentRow ? 0 : 20;
		break;
	default:
		break;
	}

	if (cursor == -1) {
		cursorIndex = 0;
	} else {
		cursorIndex = cursor + 3;
		if (!_box.contains(point))
			cursorIndex += 40;
	}

	setViewCursor(cursorIndex);
}

void LegacyObjectPlayer::cursorInMode(const Common::Point &point, int mode) {
	LegacyZone zone;
	int16 centerX = centerOf(_box.left, _box.right);
	int16 centerY = centerOf(_box.bottom, _box.top);
	int16 unusedStep;
	int16 direction;

	zone.right = centerX + 60;
	zone.left = centerX - 60;
	zone.bottom = centerY + 60;
	zone.top = centerY - 60;

	switch (mode) {
	case 1:
		direction = legacyDominantAxisDirection((int16)point.x, (int16)point.y, zone, unusedStep, unusedStep, unusedStep);
		break;
	case 2:
		direction = legacyRectangularDirection((int16)point.x, (int16)point.y, zone, unusedStep, unusedStep, unusedStep);
		break;
	case 3:
		direction = legacyRadialDirection((int16)point.x, (int16)point.y, zone, unusedStep, unusedStep, unusedStep);
		break;
	default:
		return;
	}

	cursorForDirection(point, direction);
}

// A pointer in the border of the picture shows the cursor of the direction that it would turn the
// object, one in the middle the cursor of the hand.
void LegacyObjectPlayer::hoverCursor() {
	LegacyZone zone = boxZone();
	int16 unusedStep;

	zone.left += 22;
	zone.top += 22;
	zone.right -= 22;
	zone.bottom -= 22;

	if (zone.contains(_mouse.x, _mouse.y)) {
		setViewCursor(1);
	} else {
		int16 direction = legacyDominantAxisDirection((int16)_mouse.x, (int16)_mouse.y, zone, unusedStep, unusedStep, unusedStep);
		cursorForDirection(_mouse, direction);
	}
}

void LegacyObjectPlayer::mouseNavigation(const Common::Point &point) {
	if (_view.navigationMode == 1)
		hoverCursor();
	else if (_view.navigationMode == 2 || _view.navigationMode == 3)
		cursorInMode(point, 3);
}

void LegacyObjectPlayer::dragByMode(const Common::Point &point, double scale) {
	if (_view.navigationMode == 1)
		trackFreeDrag(point, scale);
	else if (_view.navigationMode == 2 || _view.navigationMode == 3)
		dragRadially(point, 3, scale, true);
}

void LegacyObjectPlayer::dragRadially(const Common::Point &point, int mode, double scale, bool invert) {
	LegacyZone zone;
	int16 centerX = centerOf(_box.left, _box.right);
	int16 centerY = centerOf(_box.bottom, _box.top);

	zone.right = centerX + 60;
	zone.left = centerX - 60;
	zone.top = centerY - 60;
	zone.bottom = centerY + 60;
	trackDirectionalDrag(point, zone, mode, scale * 0.25, invert);
}

// The view turns while the pointer stays outside the zone of the middle: a step at once, and then
// at a speed that grows with the distance of the pointer from the zone and with the time that it
// was there.
void LegacyObjectPlayer::trackDirectionalDrag(const Common::Point &point, const LegacyZone &zone, int mode, double scale, bool invert) {
	int16 rowDelta = 0;
	int16 columnDelta = 0;
	int16 firstDistance = 0;
	int16 secondDistance = 0;
	int16 direction;

	switch (mode) {
	case 1:
		direction = legacyDominantAxisDirection((int16)point.x, (int16)point.y, zone, rowDelta, columnDelta, firstDistance);
		break;
	case 2:
		direction = legacyRectangularDirection((int16)point.x, (int16)point.y, zone, rowDelta, columnDelta, firstDistance);
		break;
	case 3:
		direction = legacyRadialDirection((int16)point.x, (int16)point.y, zone, rowDelta, columnDelta, firstDistance);
		break;
	default:
		return;
	}

	cursorForDirection(point, direction);
	if (invert) {
		rowDelta = (int16)-rowDelta;
		columnDelta = (int16)-columnDelta;
	}

	if (!direction) {
		servicePlayback();
		return;
	}

	stepView(rowDelta, columnDelta);
	uint32 startTicks = animationClock();

	if (!_buttonDown || zone.contains(_mouse.x, _mouse.y))
		return;

	int16 secondDirection;
	if (mode == 1)
		secondDirection = legacyDominantAxisDirection((int16)_mouse.x, (int16)_mouse.y, zone, rowDelta, columnDelta, secondDistance);
	else if (mode == 2)
		secondDirection = legacyRectangularDirection((int16)_mouse.x, (int16)_mouse.y, zone, rowDelta, columnDelta, secondDistance);
	else
		secondDirection = legacyRadialDirection((int16)_mouse.x, (int16)_mouse.y, zone, rowDelta, columnDelta, secondDistance);

	if (secondDirection != direction)
		return;

	cursorForDirection(_mouse, secondDirection);
	if (invert) {
		rowDelta = (int16)-rowDelta;
		columnDelta = (int16)-columnDelta;
	}

	// A step on a diagonal is the longer side of a triangle: the distance is brought back to the
	// length of its sides.
	switch (secondDirection) {
	case 5:
	case 6:
	case 9:
	case 10:
		secondDistance = (int16)(10000 * secondDistance / 14142);
		break;
	default:
		break;
	}

	int32 elapsed = (int32)(animationClock() - startTicks);
	if (elapsed < 1) {
		servicePlayback();
		return;
	}

	double speed = (double)secondDistance * (double)elapsed * 0.1666667;
	if (!equalOrUnordered(1.0, scale))
		speed = scale * speed;

	if (!belowOrEqual(speed, 34.0))
		speed = 34.0;

	_view.panAngle = (double)columnDelta * speed + _view.panAngle;
	_view.tiltAngle = _view.tiltAngle - (double)rowDelta * speed;
	_view.recompute();
	updatePlayback(false);
}

// The pointer that is held on the picture turns the object with it: the angle that a movement of
// the pointer turns is the scale of the movie over the shorter side of the picture. In the border
// of the picture the view turns by itself.
void LegacyObjectPlayer::trackFreeDrag(const Common::Point &point, double scale) {
	LegacyZone zone = boxZone();

	// The navigation of the border is always on.
	zone.left += 22;
	zone.top += 22;
	zone.right -= 22;
	zone.bottom -= 22;

	int16 shorterSide = (int16)(zone.bottom - zone.top);
	if (!(shorterSide < (int16)(zone.right - zone.left)))
		shorterSide = (int16)(zone.right - zone.left);

	double angleScale = _view.mouseMotionScale / (double)(int32)shorterSide;

	if (!_buttonDown)
		return;

	if (!zone.contains(point.x, point.y)) {
		trackDirectionalDrag(point, zone, 1, scale, false);
		return;
	}

	setViewCursor(2);
	if (_lastMouse == point) {
		servicePlayback();
		return;
	}

	int32 horizontalMove = _lastMouse.x - (int16)point.x;
	int32 verticalMove = _lastMouse.y - (int16)point.y;

	if (shiftHeld()) {
		int32 horizontalMagnitude = magnitude(horizontalMove);
		int32 verticalMagnitude = magnitude(verticalMove);

		if (horizontalMagnitude < verticalMagnitude)
			horizontalMove = 0;
		else
			verticalMove = 0;
	} else if (horizontalMove != 0) {
		int32 slope = (int32)((uint32)verticalMove << 16) / horizontalMove;
		if (slope < 0)
			slope = -slope;

		if (slope <= 37837)
			verticalMove = 0;
		else if (slope >= 113512)
			horizontalMove = 0;
	}

	if (horizontalMove != 0)
		_view.panAngle = (double)horizontalMove * angleScale + _view.panAngle;

	if (verticalMove != 0)
		_view.tiltAngle = _view.tiltAngle - (double)verticalMove * angleScale;

	_view.recompute();
	updatePlayback(false);
	_lastMouse = Common::Point((int16)point.x, (int16)point.y);
}

void LegacyObjectPlayer::mouseMove(const Common::Point &point) {
	if (_phase == 1)
		dragByMode(point, 1.0);
	else
		mouseNavigation(point);
}

void LegacyObjectPlayer::objectPlayerIdle() {
	servicePlayback();

	if (!_buttonDown && _box.contains(_mouse))
		mouseNavigation(_mouse);
}

float LegacyObjectPlayer::pan() const {
	return hostAngle(ftol32(_view.panAngle * 65536.0));
}

float LegacyObjectPlayer::tilt() const {
	return hostAngle(ftol32(_view.tiltAngle * 65536.0));
}

int32 LegacyObjectPlayer::setPan(float pan) {
	_view.panAngle = (double)fixedAngle(pan) * kFixedUnit;
	_view.recompute();
	return kErrNone;
}

int32 LegacyObjectPlayer::setTilt(float tilt) {
	_view.tiltAngle = (double)fixedAngle(tilt) * kFixedUnit;
	_view.recompute();
	return kErrNone;
}

int32 LegacyObjectPlayer::showDefaultView() {
	_view.panAngle = _view.defaultPan;
	_view.tiltAngle = _view.defaultTilt;
	updatePlayback(true);
	return kErrNone;
}

int32 LegacyObjectPlayer::getLimits(ViewKind kind, float &minimum, float &maximum) const {
	switch (kind) {
	case kViewPan:
		minimum = hostAngle(ftol32(_view.minPan * 65536.0));
		maximum = hostAngle(ftol32(_view.maxPan * 65536.0));
		return kErrNone;
	case kViewTilt:
		minimum = hostAngle(ftol32(_view.minTilt * 65536.0));
		maximum = hostAngle(ftol32(_view.maxTilt * 65536.0));
		return kErrNone;
	default:
		return kErrUnimplemented;
	}
}

int32 LegacyObjectPlayer::goToNode(uint32 id, uint32 validMask, const ViewState *view) {
	if (id != kNodeId && id != kNodeIdCurrent && id != kNodeIdDefault)
		return kErrNodeNotFound;

	if (!_host->leavingNode(kNodeId, kNodeId))
		return kErrUserCanceled;

	// The angles of a view come in radians.
	const double degreesPerRadian = 57.29577951308232;

	_view.panAngle = (validMask & 1) && view ? (double)view->pan * degreesPerRadian : _view.defaultPan;
	_view.tiltAngle = (validMask & 2) && view ? (double)view->tilt * degreesPerRadian : _view.defaultTilt;
	_view.recompute();
	updatePlayback(true);
	_host->enteringNode(kNodeId);
	return kErrNone;
}

int32 LegacyObjectPlayer::nudge(int direction) {
	int normalized = ((direction % 360) + 360) % 360;

	nudgeView(normalized);
	return kErrNone;
}

int32 LegacyObjectPlayer::update(ImagingMode mode) {
	updatePlayback(true);
	return kErrNone;
}

bool LegacyObjectPlayer::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;
		return true;

	case Common::EVENT_LBUTTONDOWN:
		_buttonDown = true;
		if (!_active)
			return false;

		_mouseCaptured = true;
		_lastMouse = event.mouse;
		_phase = 1;
		mouseMove(event.mouse);
		return true;

	case Common::EVENT_LBUTTONUP:
		_buttonDown = false;
		if (!_mouseCaptured)
			return false;

		_mouseCaptured = false;
		_phase = 2;
		mouseMove(event.mouse);
		return true;

	case Common::EVENT_KEYDOWN:
		if (!_keysEnabled || !_active)
			return false;

		return keyNavigation(event.kbd.keycode);

	default:
		return false;
	}
}

// What happens between two events: the drag follows the pointer, and an animation plays on.
void LegacyObjectPlayer::idle() {
	if (_mouseCaptured)
		mouseMove(_mouse);

	objectPlayerIdle();
}

} // End of namespace QuickTimeVr
