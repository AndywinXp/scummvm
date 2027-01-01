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

// The angles of a cell and the zoom are worked out in doubles that are stored as floats, as the
// original did.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/vr/object.h"

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

// A 32-bit product that wraps, as the one of the original did.
inline int32 times(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// The comparisons of the original code, named for what they answer. A value that is not a number
// takes the same branch here as it did there, so the tests are written the way the original wrote
// them and not as their opposites.
inline bool lessOrUnordered(double a, double b) {
	return !(a >= b);
}

inline bool lessEqualOrUnordered(double a, double b) {
	return !(a > b);
}

inline bool equalOrUnordered(double a, double b) {
	return !(a < b || a > b);
}

inline uint32 bitsOf(float value) {
	uint32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

// The bias that the angle of a cell is given: a hair, so that a cell is found again from its own
// angles.
const float kCellBias = 1.7453292002755916e-06f;
const double kCellBiasExtended = 1.745329207903608e-06;

// The angle that a nudge direction is moved by, so that a direction on the border of two octants
// falls in the later one.
const float kNudgeBias = 0.008726646192371845f;
const double kNudgeBiasExtended = 0.008726646259971667;

// The most times that a pan or a tilt is wrapped by a range: the original did not stop for a value
// that is infinite.
const int kMaxWraps = 1000000;

// Where the middle of a range that is the wrong way round is: a value that is nearer to the minimum
// than to this goes to the minimum.
double middleOf(float minimum, float maximum) {
	return ((double)minimum - (double)maximum) * 0.5f + (double)maximum;
}

} // End of anonymous namespace

ObjectFrame::ObjectFrame() : movieTime(0), start(0), duration(0) {
	QuickTime::matrixIdentity(matrix);
}

ObjectView::ObjectView(QuickTime::Version version, const NodeData &node, QuickTime::TimeValue trackStart)
	: _version(version), _sample(node.object), _trackStart(trackStart), _viewState(1), _defaultViewState(1), _mouseDownViewState(1), _columns(0),
			_rows(0),
	  _panRange(0.0f), _tiltRange(0.0f), _viewDuration(0), _viewStateDuration(0), _panConstraintMin(0.0f), _panConstraintMax(0.0f),
	  _tiltConstraintMin(0.0f), _tiltConstraintMax(0.0f), _fieldOfViewConstraintMin(0.0f), _fieldOfViewConstraintMax(0.0f), _fieldOfViewMin(0.0f),
	  _fieldOfViewMax(0.0f), _wrapPan(false), _wrapTilt(false), _canZoom(false), _translation(false), _reverseHorizontal(false), _reverseVertical(false),
	  _swapHorizontalVertical(false), _frameAnimation(false), _viewAnimation(false), _palindromeViewFrames(false), _startFirstViewFrame(false),
	  _dontLoopViewFrames(false), _playEveryViewFrame(false), _syncViewToFrameRate(false), _palindromeViews(false), _playStreamingViews(false),
	  _frameRate(0), _viewRate(0), _row(0), _column(0), _time(trackStart), _viewBase(trackStart), _viewStart(trackStart), _currentViewTime(0) {
	applyObjectInfo();

	// The view starts at the defaults as the sample gives them; resetToDefaults() works them into
	// the limits.
	setViewAngles(_sample.defaultPan, _sample.defaultTilt);
}

void ObjectView::applyObjectInfo() {
	_columns = (int)(int16)_sample.columns;
	_rows = (int)(int16)_sample.rows;
	_viewDuration = (QuickTime::TimeValue)_sample.viewDuration;
	_viewStateDuration = times(times(_rows, _columns), _viewDuration);
	_panRange = (float)((double)_sample.maxPan - (double)_sample.minPan);
	_tiltRange = (float)((double)_sample.maxTilt - (double)_sample.minTilt);
	_panConstraintMin = _sample.minPan;
	_panConstraintMax = _sample.maxPan;
	_tiltConstraintMin = _sample.minTilt;
	_tiltConstraintMax = _sample.maxTilt;
	_fieldOfViewMin = _sample.minFieldOfView;
	_fieldOfViewMax = _sample.fieldOfView;
	_fieldOfViewConstraintMin = _sample.minFieldOfView;
	_fieldOfViewConstraintMax = _sample.fieldOfView;
	_state.fieldOfView = _sample.defaultFieldOfView;
	_state.centerX = _sample.defaultCenterX;
	_state.centerY = _sample.defaultCenterY;
	_defaultViewState = _sample.defaultViewState;
	_mouseDownViewState = _sample.mouseDownViewState;

	_frameAnimation = (_sample.animationSettings & kAnimateViewFrames) != 0;
	_palindromeViewFrames = (_sample.animationSettings & kPalindromeViewFrames) != 0;
	_startFirstViewFrame = (_sample.animationSettings & kStartFirstViewFrame) != 0;
	_viewAnimation = (_sample.animationSettings & kAnimateViews) != 0;
	_palindromeViews = (_sample.animationSettings & kPalindromeViews) != 0;
	_syncViewToFrameRate = (_sample.animationSettings & kSyncViewToFrameRate) != 0;
	_dontLoopViewFrames = (_sample.animationSettings & kDontLoopViewFrames) != 0;
	_playEveryViewFrame = (_sample.animationSettings & kPlayEveryViewFrame) != 0;
	_playStreamingViews = (_sample.animationSettings & kStreamingViews) != 0;
	_frameRate = ftol32((double)_sample.frameRate * 65536.0);
	_viewRate = ftol32((double)_sample.viewRate * 65536.0);

	_wrapPan = (_sample.controlSettings & kWrapPan) != 0;
	_wrapTilt = (_sample.controlSettings & kWrapTilt) != 0;
	_canZoom = (_sample.controlSettings & kCanZoom) != 0;
	_reverseHorizontal = (_sample.controlSettings & kReverseHorizontal) != 0;
	_reverseVertical = (_sample.controlSettings & kReverseVertical) != 0;
	_swapHorizontalVertical = (_sample.controlSettings & kSwapHorizontalVertical) != 0;
	_translation = (_sample.controlSettings & kTranslation) != 0;
}

void ObjectView::applyDefaultView() {
	setPan(_sample.defaultPan);
	setTilt(_sample.defaultTilt);
	applyViewMatrix();
	setCurrentViewState(_defaultViewState);

	if ((_viewAnimation && _syncViewToFrameRate) || _frameAnimation)
		_frameRate = ftol32((double)_sample.frameRate * 65536.0);

	updateFromTime();
}

void ObjectView::resetToDefaults() {
	applyObjectInfo();
	applyDefaultView();
}

void ObjectView::setViewAngles(float pan, float tilt) {
	int row;
	int column;

	anglesToIndex(pan, tilt, row, column);

	const QuickTime::TimeValue previousStart = _viewStart;
	const bool sameCell = _startFirstViewFrame && _row == row && _column == column;
	const QuickTime::TimeValue started = frameStartTime(row, column);

	_viewBase = started;

	const QuickTime::TimeValue viewStart = times(_viewStateDuration, (int32)_viewState - 1) + started;

	_viewStart = viewStart;

	// The time inside the view is kept from one cell to the next, so that the frames go on playing,
	// unless the view starts again at its first frame.
	QuickTime::TimeValue offset = 0;

	if (!_startFirstViewFrame || sameCell)
		offset = _time - previousStart;

	if (offset == _viewDuration)
		offset--;

	_row = row;
	_column = column;
	_state.pan = pan;
	_state.tilt = tilt;
	moveTimeInRange(viewStart + offset, viewStart, _viewDuration);
}

void ObjectView::setViewAnglesIfChanged(float pan, float tilt) {
	if (!equalOrUnordered(_state.pan, pan))
		setPan(pan);

	if (!equalOrUnordered(_state.tilt, tilt))
		setTilt(tilt);
}

void ObjectView::setCurrentViewAngles(float pan, float tilt) {
	int row;
	int column;

	anglesToIndex(pan, tilt, row, column);
	_viewBase = frameStartTime(row, column);
	_row = row;
	_column = column;
	_state.pan = pan;
	_state.tilt = tilt;
	setViewStateTimes(_viewState);
}

void ObjectView::setViewStateTimes(uint16 viewState) {
	const QuickTime::TimeValue start = _viewBase + ((int32)viewState - 1) * _viewStateDuration;

	_viewStart = start;
	if (start < _trackStart)
		_viewStart = _trackStart;

	_viewState = viewState;
}

void ObjectView::moveTimeInRange(QuickTime::TimeValue time, QuickTime::TimeValue rangeStart, QuickTime::TimeValue rangeDuration) {
	const QuickTime::TimeValue rangeEnd = rangeStart + rangeDuration - 1;

	if (time > rangeEnd)
		time = rangeEnd;

	if (rangeStart > time)
		time = rangeStart;

	if (time < _trackStart)
		time = _trackStart;

	_time = time;
}

void ObjectView::updateFromTime() {
	QuickTime::TimeValue elapsed = _time - _trackStart;

	if (elapsed >= _viewStateDuration) {
		if (_viewStateDuration == 0)
			return;

		elapsed %= _viewStateDuration;
	}

	float pan;
	float tilt;

	timeToAngles(elapsed, 0, pan, tilt);
	setCurrentViewAngles(pan, tilt);
	_currentViewTime = elapsed - _viewStart;
}

QuickTime::TimeValue ObjectView::viewCurrentTime() {
	updateFromTime();
	return _currentViewTime;
}

int32 ObjectView::setViewCurrentTime(QuickTime::TimeValue time) {
	int32 result = kErrNone;

	updateFromTime();

	if (time >= 0) {
		if (_viewDuration <= time) {
			time = _viewDuration - 1;
			result = kErrOutOfRange;
		}
	} else {
		time = 0;
		result = kErrOutOfRange;
	}

	const QuickTime::TimeValue target = time + _viewStart;

	if (_viewStart < _trackStart)
		_viewStart = _trackStart;

	moveTimeInRange(target, _viewStart, _viewDuration);
	updateFromTime();
	return result;
}

void ObjectView::setCurrentViewState(uint16 viewState) {
	const uint16 count = _sample.viewStateCount;

	if (count == 1)
		return;

	uint16 target = viewState;

	if (viewState > count)
		target = count;

	if (target == 0)
		target = 1;

	QuickTime::TimeValue offset = 0;

	if (!_startFirstViewFrame)
		offset = _time - _viewStart;

	setViewStateTimes(target);
	moveTimeInRange(_viewStart + offset, _viewStart, _viewDuration);
}

int32 ObjectView::setStoredViewState(int viewState, bool mouseDown) {
	int32 result = kErrNone;
	int value = viewState;

	if (value > (int)_sample.viewStateCount) {
		result = kErrViewState;
		value = _sample.viewStateCount;
	}

	if (value < 1) {
		result = kErrViewState;
		value = 1;
	}

	bool switchView = false;
	uint16 &stored = mouseDown ? _mouseDownViewState : _defaultViewState;

	if (stored != value) {
		if (_viewState == stored)
			switchView = true;

		stored = (uint16)value;
	}

	if (switchView) {
		setCurrentViewState((uint16)value);
		updateFromTime();
	}

	return result;
}

int32 ObjectView::setDefaultViewState(int viewState) {
	if (_defaultViewState == (uint16)viewState)
		return kErrNone;

	return setStoredViewState(viewState, false);
}

int32 ObjectView::setMouseDownViewState(int viewState) {
	if (_mouseDownViewState == (uint16)viewState)
		return kErrNone;

	return setStoredViewState(viewState, true);
}

bool ObjectView::isEmptyRange(float range) const {
	if (_version >= QuickTime::kVersion5_02)
		return equalOrUnordered(range, 0.0);

	return (bitsOf(range) & 0x7FFFFFFFu) == 0;
}

void ObjectView::anglesToIndex(float pan, float tilt, int &row, int &column) const {
	int16 value;

	// A range of nothing gives the first cell.
	if (isEmptyRange(_panRange)) {
		value = 0;
	} else {
		value = (int16)ftol32(((double)pan - (double)_sample.minPan) / (double)_panRange * (double)_columns);
		if (value == _columns)
			value = (int16)(_columns - 1);
	}

	column = value;

	if (isEmptyRange(_tiltRange)) {
		row = 0;
		return;
	}

	value = (int16)ftol32(((double)_sample.maxTilt - (double)tilt) / (double)_tiltRange * (double)_rows);
	if (value == _rows)
		value = (int16)(_rows - 1);

	row = value;
}

void ObjectView::indexToAngles(int row, int column, float &pan, float &tilt) const {
	const bool extended = _version >= QuickTime::kVersion5_02;

	if (_columns == 1) {
		pan = _sample.minPan;
	} else if (extended) {
		pan = (float)((double)(int16)column * (double)_panRange / (double)_columns + (double)_sample.minPan + kCellBiasExtended);
	} else {
		pan = (float)((double)(int16)column / (double)_columns * (double)_panRange + (double)_sample.minPan + (double)kCellBias);
	}

	if (_rows == 1) {
		tilt = _sample.minTilt;
	} else if (extended) {
		tilt = (float)((double)_sample.maxTilt - (double)_tiltRange / (double)_rows * (double)(int16)row - kCellBiasExtended);
	} else {
		tilt = (float)((double)_sample.maxTilt - (double)_tiltRange / (double)_rows * (double)(int16)row - (double)kCellBias);
	}
}

QuickTime::TimeValue ObjectView::frameStartTime(int row, int column) const {
	// The views follow each other in the image track, a row after the other.
	int16 cellRow = (int16)row;
	int16 cellColumn = (int16)column;

	if (_version >= QuickTime::kVersion5_02) {
		if (cellRow >= _rows)
			cellRow = (int16)(_rows - 1);

		if (cellColumn >= _columns)
			cellColumn = (int16)(_columns - 1);

		if (cellRow < 0)
			cellRow = 0;

		if (cellColumn < 0)
			cellColumn = 0;

		int32 duration = _viewDuration;

		if (duration < 0)
			duration = 0;

		return _trackStart + (int32)((uint32)duration * (uint32)(_columns * (int32)cellRow + (int32)cellColumn));
	}

	const int32 index = _columns * (int32)cellRow + (int32)cellColumn;

	return _trackStart + times(index, _viewDuration);
}

void ObjectView::timeToAngles(QuickTime::TimeValue time, QuickTime::TimeValue offset, float &pan, float &tilt) const {
	int32 sum = time + offset;

	if (_version >= QuickTime::kVersion5_02 && sum < 0)
		sum = 0;

	// A view that lasts no time or a grid without columns has no cells to find; the original
	// divided by them.
	if (_viewDuration == 0 || _columns == 0) {
		pan = _sample.minPan;
		tilt = _sample.minTilt;
		return;
	}

	const int32 viewIndex = sum / _viewDuration;
	int row = (int16)(viewIndex / _columns);
	int column = (int16)(viewIndex % _columns);

	if (_columns <= column)
		column--;

	if (_rows <= row)
		row--;

	indexToAngles(row, column, pan, tilt);
}

uint32 ObjectView::constrainAngles(float *pan, float *tilt) const {
	if (_version >= QuickTime::kVersion5_02)
		return constrainReordered(pan, tilt);

	return constrainPlain(pan, tilt);
}

uint32 ObjectView::constrainPlain(float *pan, float *tilt) const {
	uint32 flags = 0;

	if (pan) {
		if (!_wrapPan) {
			if (_panConstraintMin >= _panConstraintMax) {
				if (lessOrUnordered(_panConstraintMax, *pan)) {
					if (!lessEqualOrUnordered(_panConstraintMin, *pan)) {
						const double toMin = (double)_panConstraintMin - (double)*pan;
						const double toMax = (double)*pan - (double)_panConstraintMax;

						if (!lessOrUnordered(toMax, toMin)) {
							*pan = _panConstraintMax;
							flags = 1;
						} else {
							*pan = _panConstraintMin;
							flags = 2;
						}
					}
				}
			} else if (lessOrUnordered(_panConstraintMin, *pan)) {
				if (lessEqualOrUnordered(_panConstraintMax, *pan)) {
					*pan = _panConstraintMax;
					flags = 2;
				}
			} else {
				*pan = _panConstraintMin;
				flags = 1;
			}
		} else {
			if (!lessEqualOrUnordered(_sample.minPan, *pan)) {
				double value;
				int guard = 0;

				do {
					value = (double)_panRange + (double)*pan;
					*pan = (float)value;
				} while (lessOrUnordered(value, _sample.minPan) && ++guard < kMaxWraps);
			}

			if (lessOrUnordered(_sample.maxPan, *pan)) {
				double value;
				int guard = 0;

				do {
					value = (double)*pan - (double)_panRange;
					*pan = (float)value;
				} while (!lessEqualOrUnordered(value, _sample.maxPan) && ++guard < kMaxWraps);
			}

			if (lessOrUnordered(_panConstraintMin, _panConstraintMax)) {
				if (lessEqualOrUnordered(_panConstraintMax, *pan))
					*pan = _panConstraintMin;

				if (!lessEqualOrUnordered(_panConstraintMin, *pan))
					*pan = _panConstraintMax;
			} else if (lessOrUnordered(_panConstraintMax, *pan)) {
				if (!lessEqualOrUnordered(_panConstraintMin, *pan)) {
					if (lessEqualOrUnordered(middleOf(_panConstraintMin, _panConstraintMax), *pan))
						*pan = _panConstraintMax;
					else
						*pan = _panConstraintMin;
				}
			}
		}

		if (!lessEqualOrUnordered(_sample.minPan, *pan))
			*pan = _sample.minPan;

		if (lessOrUnordered(_sample.maxPan, *pan))
			*pan = _sample.maxPan;
	}

	if (!tilt)
		return flags;

	if (_wrapTilt && (int32)bitsOf(_tiltRange) > 0) {
		if (!lessEqualOrUnordered(_sample.minTilt, *tilt)) {
			double value;
			int guard = 0;

			do {
				value = (double)_tiltRange + (double)*tilt;
				*tilt = (float)value;
			} while (lessOrUnordered(value, _sample.minTilt) && ++guard < kMaxWraps);
		}

		if (lessOrUnordered(_sample.maxTilt, *tilt)) {
			double value;
			int guard = 0;

			do {
				value = (double)*tilt - (double)_tiltRange;
				*tilt = (float)value;
			} while (!lessEqualOrUnordered(value, _sample.maxTilt) && ++guard < kMaxWraps);
		}

		if (lessOrUnordered(_tiltConstraintMin, _tiltConstraintMax)) {
			if (lessEqualOrUnordered(_tiltConstraintMax, *tilt))
				*tilt = _tiltConstraintMin;

			if (!lessEqualOrUnordered(_tiltConstraintMin, *tilt))
				*tilt = _tiltConstraintMax;
		} else if (lessOrUnordered(_tiltConstraintMax, *tilt)) {
			if (!lessEqualOrUnordered(_tiltConstraintMin, *tilt)) {
				if (lessEqualOrUnordered(middleOf(_tiltConstraintMin, _tiltConstraintMax), *tilt))
					*tilt = _tiltConstraintMax;
				else
					*tilt = _tiltConstraintMin;
			}
		}
	} else if ((bitsOf(_tiltRange) & 0x7FFFFFFFu) == 0) {
		*tilt = _tiltConstraintMin;
	} else if (lessOrUnordered(_tiltConstraintMin, _tiltConstraintMax)) {
		if (!lessEqualOrUnordered(_tiltConstraintMin, *tilt)) {
			*tilt = _tiltConstraintMin;
			flags |= 8;
		} else if (lessOrUnordered(_tiltConstraintMax, *tilt)) {
			*tilt = _tiltConstraintMax;
			flags |= 4;
		}
	} else if (lessOrUnordered(_tiltConstraintMax, *tilt)) {
		if (!lessEqualOrUnordered(_tiltConstraintMin, *tilt)) {
			const double toMin = (double)_tiltConstraintMin - (double)*tilt;
			const double toMax = (double)*tilt - (double)_tiltConstraintMax;

			if (lessOrUnordered(toMax, toMin)) {
				*tilt = _tiltConstraintMin;
				flags |= 4;
			} else {
				*tilt = _tiltConstraintMax;
				flags |= 8;
			}
		}
	}

	if (!lessEqualOrUnordered(_sample.minTilt, *tilt))
		*tilt = _sample.minTilt;

	if (lessOrUnordered(_sample.maxTilt, *tilt))
		*tilt = _sample.maxTilt;

	return flags;
}

uint32 ObjectView::constrainReordered(float *pan, float *tilt) const {
	uint32 flags = 0;

	if (pan) {
		if (!_wrapPan) {
			if (_panConstraintMin >= _panConstraintMax) {
				if (*pan > _panConstraintMax) {
					if (lessOrUnordered(*pan, _panConstraintMin)) {
						const double toMin = (double)_panConstraintMin - (double)*pan;
						const double toMax = (double)*pan - (double)_panConstraintMax;

						if (!lessOrUnordered(toMax, toMin)) {
							*pan = _panConstraintMax;
							flags = 1;
						} else {
							*pan = _panConstraintMin;
							flags = 2;
						}
					}
				}
			} else if (*pan > _panConstraintMin) {
				if (*pan >= _panConstraintMax) {
					*pan = _panConstraintMax;
					flags = 2;
				}
			} else {
				*pan = _panConstraintMin;
				flags = 1;
			}
		} else {
			if (lessOrUnordered(*pan, _sample.minPan)) {
				double value;
				int guard = 0;

				do {
					value = (double)_panRange + (double)*pan;
					*pan = (float)value;
				} while (lessOrUnordered(value, _sample.minPan) && ++guard < kMaxWraps);
			}

			if (*pan > _sample.maxPan) {
				double value;
				int guard = 0;

				do {
					value = (double)*pan - (double)_panRange;
					*pan = (float)value;
				} while (value > _sample.maxPan && ++guard < kMaxWraps);
			}

			if (lessOrUnordered(_panConstraintMin, _panConstraintMax)) {
				if (*pan >= _panConstraintMax)
					*pan = _panConstraintMin;

				if (lessOrUnordered(*pan, _panConstraintMin))
					*pan = _panConstraintMax;
			} else if (*pan > _panConstraintMax) {
				if (lessOrUnordered(*pan, _panConstraintMin)) {
					if (lessEqualOrUnordered(middleOf(_panConstraintMin, _panConstraintMax), *pan))
						*pan = _panConstraintMax;
					else
						*pan = _panConstraintMin;
				}
			}
		}

		if (lessOrUnordered(*pan, _sample.minPan))
			*pan = _sample.minPan;

		if (*pan > _sample.maxPan)
			*pan = _sample.maxPan;
	}

	if (!tilt)
		return flags;

	if (_wrapTilt && (double)_tiltRange > 0.0) {
		if (lessOrUnordered(*tilt, _sample.minTilt)) {
			double value;
			int guard = 0;

			do {
				value = (double)_tiltRange + (double)*tilt;
				*tilt = (float)value;
			} while (lessOrUnordered(value, _sample.minTilt) && ++guard < kMaxWraps);
		}

		if (*tilt > _sample.maxTilt) {
			double value;
			int guard = 0;

			do {
				value = (double)*tilt - (double)_tiltRange;
				*tilt = (float)value;
			} while (value > _sample.maxTilt && ++guard < kMaxWraps);
		}

		if (lessOrUnordered(_tiltConstraintMin, _tiltConstraintMax)) {
			if (*tilt >= _tiltConstraintMax)
				*tilt = _tiltConstraintMin;

			if (lessOrUnordered(*tilt, _tiltConstraintMin))
				*tilt = _tiltConstraintMax;
		} else if (*tilt > _tiltConstraintMax) {
			if (lessOrUnordered(*tilt, _tiltConstraintMin)) {
				if (lessEqualOrUnordered(middleOf(_tiltConstraintMin, _tiltConstraintMax), *tilt))
					*tilt = _tiltConstraintMax;
				else
					*tilt = _tiltConstraintMin;
			}
		}
	} else if (equalOrUnordered(_tiltRange, 0.0)) {
		*tilt = _tiltConstraintMin;
	} else if (lessOrUnordered(_tiltConstraintMin, _tiltConstraintMax)) {
		if (lessOrUnordered(*tilt, _tiltConstraintMin)) {
			*tilt = _tiltConstraintMin;
			flags |= 8;
		} else if (*tilt > _tiltConstraintMax) {
			*tilt = _tiltConstraintMax;
			flags |= 4;
		}
	} else if (*tilt > _tiltConstraintMax) {
		if (lessOrUnordered(*tilt, _tiltConstraintMin)) {
			const double toMin = (double)_tiltConstraintMin - (double)*tilt;
			const double toMax = (double)*tilt - (double)_tiltConstraintMax;

			if (lessOrUnordered(toMax, toMin)) {
				*tilt = _tiltConstraintMin;
				flags |= 4;
			} else {
				*tilt = _tiltConstraintMax;
				flags |= 8;
			}
		}
	}

	if (lessOrUnordered(*tilt, _sample.minTilt))
		*tilt = _sample.minTilt;

	if (*tilt > _sample.maxTilt)
		*tilt = _sample.maxTilt;

	return flags;
}

bool ObjectView::fieldOfViewBelowMinimum(float fieldOfView) const {
	if (_version >= QuickTime::kVersion5_02)
		return lessOrUnordered(fieldOfView, _fieldOfViewConstraintMin);

	return _fieldOfViewConstraintMin > fieldOfView;
}

bool ObjectView::fieldOfViewAboveMaximum(float fieldOfView) const {
	if (_version >= QuickTime::kVersion5_02)
		return fieldOfView > _fieldOfViewConstraintMax;

	return lessOrUnordered(_fieldOfViewConstraintMax, fieldOfView);
}

int32 ObjectView::setPan(float pan) {
	const uint32 flags = constrainAngles(&pan, nullptr);

	setViewAngles(pan, _state.tilt);
	return flags != 0 ? kErrConstrained : kErrNone;
}

int32 ObjectView::setTilt(float tilt) {
	const uint32 flags = constrainAngles(nullptr, &tilt);

	setViewAngles(_state.pan, tilt);
	return flags != 0 ? kErrConstrained : kErrNone;
}

int32 ObjectView::setFieldOfView(float fieldOfView) {
	int32 result = kErrNone;

	if (!_canZoom)
		return kErrConstrained;

	if (fieldOfViewBelowMinimum(fieldOfView)) {
		fieldOfView = _fieldOfViewConstraintMin;
		result = kErrConstrained;
	} else if (fieldOfViewAboveMaximum(fieldOfView)) {
		fieldOfView = _fieldOfViewConstraintMax;
		result = kErrConstrained;
	}

	_state.fieldOfView = fieldOfView;
	applyViewMatrix();
	return result;
}

int32 ObjectView::setViewCenter(float x, float y) {
	int32 result = kErrNone;

	if (!_translation)
		return kErrConstrained;

	if (clampViewCenter(&x, &y) != 0)
		result = kErrConstrained;

	_state.centerX = x;
	_state.centerY = y;
	applyViewMatrix();
	return result;
}

int32 ObjectView::getLimits(ViewKind kind, float &minimum, float &maximum) const {
	switch (kind) {
	case kViewPan:
		minimum = _sample.minPan;
		maximum = _sample.maxPan;
		return kErrNone;

	case kViewTilt:
		minimum = _sample.minTilt;
		maximum = _sample.maxTilt;
		return kErrNone;

	case kViewFieldOfView:
		minimum = _fieldOfViewMin;
		maximum = _fieldOfViewMax;
		return kErrNone;

	default:
		return kErrUnimplemented;
	}
}

int32 ObjectView::getConstraints(ViewKind kind, float &minimum, float &maximum) const {
	switch (kind) {
	case kViewPan:
		minimum = _panConstraintMin;
		maximum = _panConstraintMax;
		return kErrNone;

	case kViewTilt:
		minimum = _tiltConstraintMin;
		maximum = _tiltConstraintMax;
		return kErrNone;

	case kViewFieldOfView:
		minimum = _fieldOfViewConstraintMin;
		maximum = _fieldOfViewConstraintMax;
		return kErrNone;

	default:
		return kErrUnimplemented;
	}
}

int32 ObjectView::setAngleConstraints(ViewKind kind, float minimum, float maximum) {
	const bool reordered = _version >= QuickTime::kVersion5_02;
	float lowest;
	float highest;
	float currentAngle;

	updateFromTime();

	if (kind == kViewPan) {
		currentAngle = _state.pan;
		lowest = _sample.minPan;
		highest = _sample.maxPan;
	} else {
		currentAngle = _state.tilt;
		lowest = _sample.minTilt;
		highest = _sample.maxTilt;
	}

	// The range is cut to the limits of the object; the tests are in the order that the original
	// took them in.
	if (lessOrUnordered(minimum, maximum)) {
		if (reordered ? lowest > minimum : lessOrUnordered(minimum, lowest))
			minimum = lowest;

		if (reordered ? lowest > maximum : lessOrUnordered(maximum, lowest))
			maximum = lowest;

		if (maximum > highest)
			maximum = highest;

		if (minimum > highest)
			minimum = highest;

		if (reordered ? lessOrUnordered(maximum, minimum) : minimum > maximum)
			minimum = maximum;
	} else {
		if (minimum > highest)
			minimum = highest;

		if (reordered ? lowest > maximum : lessOrUnordered(maximum, lowest))
			maximum = lowest;

		if (reordered ? lowest > minimum : lessOrUnordered(minimum, lowest))
			minimum = lowest;

		if (maximum > highest)
			maximum = highest;
	}

	float pan;
	float tilt;

	if (kind == kViewPan) {
		_panConstraintMin = minimum;
		_panConstraintMax = maximum;
		pan = currentAngle;
		tilt = _state.tilt;
	} else {
		_tiltConstraintMax = maximum;
		_tiltConstraintMin = minimum;
		pan = _state.pan;
		tilt = currentAngle;
	}

	constrainAngles(&pan, &tilt);
	setViewAngles(pan, tilt);
	return kErrNone;
}

int32 ObjectView::setFieldOfViewConstraints(float minimum, float maximum) {
	const bool reordered = _version >= QuickTime::kVersion5_02;
	int32 result = kErrNone;

	// A range that is the wrong way round is not taken.
	if (reordered ? !lessEqualOrUnordered(minimum, maximum) : lessOrUnordered(maximum, minimum))
		return kErrParam;

	if (reordered ? lessOrUnordered(minimum, _sample.minFieldOfView) : _sample.minFieldOfView > minimum) {
		result = kErrOutOfRange;
		minimum = _sample.minFieldOfView;
	}

	if (reordered ? lessOrUnordered(maximum, _sample.minFieldOfView) : _sample.minFieldOfView > maximum) {
		result = kErrOutOfRange;
		maximum = _sample.minFieldOfView;
	}

	if (reordered ? minimum > _sample.fieldOfView : lessOrUnordered(_sample.fieldOfView, minimum)) {
		result = kErrOutOfRange;
		minimum = _sample.fieldOfView;
	}

	if (reordered ? maximum > _sample.fieldOfView : lessOrUnordered(_sample.fieldOfView, maximum)) {
		result = kErrOutOfRange;
		maximum = _sample.fieldOfView;
	}

	if (lessOrUnordered(_state.fieldOfView, minimum)) {
		result = kErrConstrained;
		_state.fieldOfView = minimum;
	}

	if (reordered ? lessOrUnordered(maximum, _state.fieldOfView) : _state.fieldOfView > maximum) {
		result = kErrConstrained;
		_state.fieldOfView = maximum;
	}

	_fieldOfViewConstraintMin = minimum;
	_fieldOfViewConstraintMax = maximum;
	applyViewMatrix();
	return result;
}

int32 ObjectView::setConstraints(ViewKind kind, float minimum, float maximum) {
	switch (kind) {
	case kViewPan:
	case kViewTilt:
		return setAngleConstraints(kind, minimum, maximum);

	case kViewFieldOfView:
		return setFieldOfViewConstraints(minimum, maximum);

	default:
		return kErrUnimplemented;
	}
}

int32 ObjectView::wrapAndConstrain(ViewKind kind, float value, float &result) const {
	result = value;

	switch (kind) {
	case kViewPan:
		return constrainAngles(&result, nullptr) != 0 ? kErrConstrained : kErrNone;

	case kViewTilt:
		return constrainAngles(nullptr, &result) != 0 ? kErrConstrained : kErrNone;

	case kViewFieldOfView: {
		int32 status = kErrNone;

		if (fieldOfViewBelowMinimum(result)) {
			status = kErrConstrained;
			result = _fieldOfViewConstraintMin;
		}

		if (fieldOfViewAboveMaximum(result)) {
			status = kErrConstrained;
			result = _fieldOfViewConstraintMax;
		}

		return status;
	}

	case kViewCenterH:
		clampViewCenter(&result, nullptr);
		return kErrNone;

	case kViewCenterV:
		clampViewCenter(nullptr, &result);
		return kErrNone;

	default:
		return kErrUnimplemented;
	}
}

uint32 ObjectView::constraintStatus() const {
	const bool reordered = _version >= QuickTime::kVersion5_02;
	float pan;
	float tilt;
	uint32 flags;

	// What stops the view from going to the cells around the one that it shows.
	indexToAngles(_row - 1, _column, pan, tilt);
	flags = constrainAngles(&pan, &tilt);
	indexToAngles(_row + 1, _column, pan, tilt);
	flags |= constrainAngles(&pan, &tilt);
	indexToAngles(_row, _column - 1, pan, tilt);
	flags |= constrainAngles(&pan, &tilt);
	indexToAngles(_row, _column + 1, pan, tilt);
	flags |= constrainAngles(&pan, &tilt);

	if (!_canZoom) {
		flags |= 0x30;
	} else {
		if (_fieldOfViewConstraintMin >= _state.fieldOfView)
			flags |= 0x10;

		if (lessEqualOrUnordered(_fieldOfViewConstraintMax, _state.fieldOfView))
			flags |= 0x20;
	}

	if ((reordered ? _fieldOfViewMax > _state.fieldOfView : lessOrUnordered(_state.fieldOfView, _fieldOfViewMax)) && _translation)
		return flags | clampViewCenter(nullptr, nullptr);

	return flags | 0x3C0;
}

double ObjectView::zoomRatio(float fieldOfView, float referenceFieldOfView) const {
	double referenceFixed;
	double fieldFixed;

	if (_version >= QuickTime::kVersion5_02) {
		referenceFixed = (double)ftol32((double)referenceFieldOfView * 57.295779513082195 * 65536.0);
		fieldFixed = (double)ftol32((double)fieldOfView * 57.295779513082195 * 65536.0);
	} else {
		referenceFixed = (double)ftol32((double)referenceFieldOfView * 0.31830988618378997 * 180.0 * 65536.0);
		fieldFixed = (double)ftol32((double)fieldOfView * 0.31830988618378997 * 180.0 * 65536.0);
	}

	const double referenceDegrees = referenceFixed * (double)1.52587890625e-05f;
	const double fieldDegrees = fieldFixed * (double)1.52587890625e-05f;

	return referenceDegrees / fieldDegrees;
}

void ObjectView::setTrackBox(const Common::Rect &trackBox) {
	_trackBox = trackBox;
}

void ObjectView::setViewSize(int width, int height) {
	setTrackBox(Common::Rect(width, height));
	applyViewMatrix();
}

void ObjectView::zoomMatrix(const Common::Rect &box, QuickTime::Matrix &matrix, Common::Rect &clip) const {
	QuickTime::matrixIdentity(matrix);
	clip = box;

	if (box.isEmpty())
		return;

	const QuickTime::Fixed horizontalCenter = times(box.left + box.right, 65536) / 2;
	const QuickTime::Fixed verticalCenter = times(box.top + box.bottom, 65536) / 2;
	const QuickTime::Fixed zoom = ftol32(zoomRatio(_state.fieldOfView, _sample.fieldOfView) * 65536.0);
	QuickTime::Matrix source;

	// An object that has no field of view shows its track as it is: the original left the matrix of
	// such a zoom undefined.
	if (zoom == 0)
		return;

	// The track lies where its box is: the matrix of the file is the move to the corner of the box.
	QuickTime::matrixIdentity(source);
	if (box.left != 0 || box.top != 0)
		QuickTime::matrixTranslate(source, box.left * 65536, box.top * 65536);

	const QuickTime::Fixed translateH = horizontalCenter - ftol32((double)_state.centerX * 65536.0);
	const QuickTime::Fixed translateV = verticalCenter - ftol32((double)_state.centerY * 65536.0);

	QuickTime::matrixTranslate(source, translateH, translateV);
	QuickTime::matrixScale(source, zoom, zoom, horizontalCenter, verticalCenter);

	// The part of the track that fills the box, and the matrix that maps exactly that rectangle on
	// the box.
	QuickTime::Matrix inverse;
	Common::Rect clipRect = box;

	if (QuickTime::matrixInverse(source, inverse))
		QuickTime::transformRect(inverse, clipRect);

	QuickTime::matrixFromRects(matrix, clipRect, box);
	clip = clipRect;
}

uint32 ObjectView::clampViewCenter(float *centerX, float *centerY) const {
	uint32 flags = 0;

	if (_trackBox.isEmpty())
		return 0;

	const int trackWidth = _trackBox.width();
	const int trackHeight = _trackBox.height();

	if (trackWidth == 0 || trackHeight == 0)
		return 0;

	const QuickTime::Fixed horizontalCenter = times(_trackBox.left + _trackBox.right, 65536) / 2;
	const QuickTime::Fixed verticalCenter = times(_trackBox.top + _trackBox.bottom, 65536) / 2;
	const float valueH = centerX ? *centerX : _state.centerX;
	const float valueV = centerY ? *centerY : _state.centerY;
	const QuickTime::Fixed zoom = ftol32(zoomRatio(_state.fieldOfView, _sample.fieldOfView) * 65536.0);
	QuickTime::Matrix matrix;

	QuickTime::matrixIdentity(matrix);
	if (_trackBox.left != 0 || _trackBox.top != 0)
		QuickTime::matrixTranslate(matrix, _trackBox.left * 65536, _trackBox.top * 65536);

	const QuickTime::Fixed translateV = verticalCenter - ftol32((double)valueV * 65536.0);
	const QuickTime::Fixed translateH = horizontalCenter - ftol32((double)valueH * 65536.0);

	QuickTime::matrixTranslate(matrix, translateH, translateV);
	QuickTime::matrixScale(matrix, zoom, zoom, horizontalCenter, verticalCenter);

	Common::Rect bounds(0, 0, trackWidth, trackHeight);

	QuickTime::transformRect(matrix, bounds);

	int16 deltaH = 0;
	int16 deltaV = 0;

	// Where the zoomed image leaves a gap at an edge of the box.
	if (bounds.left - _trackBox.left > 0) {
		flags = 0x40;
		deltaH = (int16)(bounds.left - _trackBox.left);
	} else if (bounds.right - _trackBox.right < 0) {
		flags = 0x80;
		deltaH = (int16)(bounds.right - _trackBox.right);
	}

	if (bounds.top - _trackBox.top > 0) {
		flags |= 0x100;
		deltaV = (int16)(bounds.top - _trackBox.top);
	} else if (bounds.bottom - _trackBox.bottom < 0) {
		flags |= 0x200;
		deltaV = (int16)(bounds.bottom - _trackBox.bottom);
	}

	if (deltaH != 0 && centerX) {
		const double ratio = zoomRatio(_state.fieldOfView, _sample.fieldOfView);

		*centerX = (float)((double)deltaH / ratio + (double)*centerX);
	}

	if (deltaV != 0 && centerY) {
		const double ratio = zoomRatio(_state.fieldOfView, _sample.fieldOfView);

		*centerY = (float)((double)deltaV / ratio + (double)*centerY);
	}

	return flags;
}

void ObjectView::applyViewMatrix() {
	// A zoomed view keeps its centre where the image fills the box.
	clampViewCenter(&_state.centerX, &_state.centerY);
}

void ObjectView::frame(const Common::Rect &trackBox, ObjectFrame &out) const {
	out = ObjectFrame();
	out.start = _viewStart;
	out.duration = _viewDuration;
	out.movieTime = _time;
	zoomMatrix(trackBox.isEmpty() ? _trackBox : trackBox, out.matrix, out.clip);
}

int32 ObjectView::nudgeStep(int deltaV, int deltaH, int mode) {
	if (mode == kNudgeRotate) {
		int16 rowDelta = (int16)deltaV;
		int16 columnDelta;
		float pan = 0.0f;
		float tilt = 0.0f;

		if (_swapHorizontalVertical) {
			columnDelta = (int16)deltaV;
			rowDelta = (int16)deltaH;
		} else {
			columnDelta = (int16)deltaH;
		}

		if (_viewAnimation && _syncViewToFrameRate)
			updateFromTime();

		indexToAngles((int16)(_row + rowDelta), (int16)(_column + columnDelta), pan, tilt);

		// The later releases keep the angle of the axis that does not move.
		if (_version >= QuickTime::kVersion4_12) {
			if (columnDelta == 0)
				pan = _state.pan;

			if (rowDelta == 0)
				tilt = _state.tilt;
		}

		if (constrainAngles(columnDelta == 0 ? nullptr : &pan, rowDelta == 0 ? nullptr : &tilt) != 0)
			return kErrConstrained;

		setViewAnglesIfChanged(pan, tilt);
		return kErrNone;
	}

	if (mode == kNudgeTranslate) {
		float centerH;
		float centerV;

		if (_version >= QuickTime::kVersion5_02) {
			centerH = (float)((double)(int16)deltaH + (double)_state.centerX);
			centerV = (float)((double)(int16)deltaV + (double)_state.centerY);
		} else {
			centerH = (float)((double)((int32)((uint32)(int32)(int16)deltaH << 16)) * (double)1.52587890625e-05f + (double)_state.centerX);
			centerV = (float)((double)((int32)((uint32)(int32)(int16)deltaV << 16)) * (double)1.52587890625e-05f + (double)_state.centerY);
		}

		if (clampViewCenter(&centerH, &centerV) != 0)
			return kErrConstrained;

		setViewCenter(centerH, centerV);
		return kErrNone;
	}

	if (mode == kNudgeByInteraction)
		return kErrNone;

	return kErrParam;
}

int32 ObjectView::nudge(float direction, float distance, int mode, bool translateOnMouseDown, bool optionKeyDown) {
	if (_version >= QuickTime::kVersion5_02)
		return nudgeReordered(direction, distance, mode, translateOnMouseDown, optionKeyDown);

	const double twoPi = (double)6.2831855f;
	const double sum = (double)direction + (double)kNudgeBias;
	int stepMode = mode;
	bool skipReverse = false;
	float angle;

	if (!lessEqualOrUnordered(sum, twoPi)) {
		angle = (float)sum;
		if ((int32)bitsOf(angle) > 0x40C90FDB) {
			double value = (double)angle;
			int guard = 0;

			do {
				value = value - twoPi;
			} while (value > twoPi && ++guard < kMaxWraps);

			angle = (float)value;
		}
	} else {
		angle = (float)sum;
		if (bitsOf(angle) > 0x80000000u) {
			double value = (double)angle;
			int guard = 0;

			do {
				value = value + twoPi;
			} while (lessOrUnordered(value, 0.0) && ++guard < kMaxWraps);

			angle = (float)value;
		}
	}

	if (stepMode != kNudgeTranslate) {
		if (stepMode == kNudgeByInteraction) {
			if (translateOnMouseDown || optionKeyDown) {
				stepMode = kNudgeTranslate;
				skipReverse = true;
			} else {
				stepMode = kNudgeRotate;
			}
		}

		if (!skipReverse) {
			if (_reverseHorizontal) {
				const double base = (int32)bitsOf(angle) > 0x40490FDB ? (double)9.42477798461914f : (double)3.1415927410125732f;

				angle = (float)(base - (double)angle);
			}

			if (_reverseVertical) {
				if ((int32)bitsOf(angle) > 0)
					angle = (float)(twoPi - (double)angle);
			}
		}
	}

	const int amount = (int16)ftol32((double)distance);
	const int32 bits = (int32)bitsOf(angle);
	int stepV;
	int stepH;

	if (bits <= 0x3EC90FDB) {
		stepV = 0;
		stepH = (int16)-amount;
	} else if (bits <= 0x3F96CBE4) {
		stepV = amount;
		stepH = (int16)-amount;
	} else if (bits <= 0x3FFB53D1) {
		stepV = amount;
		stepH = 0;
	} else if (bits <= 0x402FEDDF) {
		stepV = amount;
		stepH = amount;
	} else if (bits <= 0x406231D6) {
		stepV = 0;
		stepH = amount;
	} else if (bits <= 0x408A3AE6) {
		stepV = (int16)-amount;
		stepH = amount;
	} else if (bits <= 0x40A35CE2) {
		stepV = (int16)-amount;
		stepH = 0;
	} else if (bits <= 0x40BC7EDD) {
		stepV = (int16)-amount;
		stepH = (int16)-amount;
	} else {
		stepV = 0;
		stepH = (int16)-amount;
	}

	return nudgeStep(stepV, stepH, stepMode);
}

int32 ObjectView::nudgeReordered(float direction, float distance, int mode, bool translateOnMouseDown, bool optionKeyDown) {
	double value = (double)direction + kNudgeBiasExtended;
	float stored = (float)value;
	int stepMode = mode;
	bool reverse = false;

	if (!lessEqualOrUnordered(value, 6.2831853071796)) {
		int guard = 0;

		do {
			value = value - 6.2831853071796;
		} while (!lessEqualOrUnordered(value, 6.2831853071796) && ++guard < kMaxWraps);

		stored = (float)value;
	} else if (lessOrUnordered(value, 0.0)) {
		int guard = 0;

		do {
			value = value + 6.2831853071796;
		} while (lessOrUnordered(value, 0.0) && ++guard < kMaxWraps);

		stored = (float)value;
	}

	if (stepMode == kNudgeByInteraction) {
		if (translateOnMouseDown) {
			stepMode = kNudgeTranslate;
		} else {
			value = (double)stored;
			if (optionKeyDown) {
				stepMode = kNudgeTranslate;
			} else {
				stepMode = kNudgeRotate;
				reverse = true;
			}
		}
	} else if (stepMode != kNudgeTranslate) {
		reverse = true;
	}

	if (reverse) {
		if (_reverseHorizontal) {
			if (!lessEqualOrUnordered(value, 3.1415926535898))
				value = 9.4247779607694 - value;
			else
				value = 3.1415926535898 - value;
		}

		if (_reverseVertical) {
			if (!lessEqualOrUnordered(value, 0.0))
				value = 6.2831853071796 - value;
		}
	}

	const int amount = (int16)ftol32((double)distance);

	if (lessEqualOrUnordered(value, 0.392699081698725))
		return nudgeStep(0, (int16)-amount, stepMode);

	if (lessEqualOrUnordered(value, 1.178097245096175))
		return nudgeStep(amount, (int16)-amount, stepMode);

	if (lessEqualOrUnordered(value, 1.9634954084936251))
		return nudgeStep(amount, 0, stepMode);

	if (lessEqualOrUnordered(value, 2.748893571891075))
		return nudgeStep(amount, amount, stepMode);

	if (lessEqualOrUnordered(value, 3.5342917352885252))
		return nudgeStep(0, amount, stepMode);

	if (lessEqualOrUnordered(value, 4.319689898685975))
		return nudgeStep((int16)-amount, amount, stepMode);

	if (lessEqualOrUnordered(value, 5.105088062083425))
		return nudgeStep((int16)-amount, 0, stepMode);

	if (!lessEqualOrUnordered(value, 5.890486225480875))
		return nudgeStep(0, (int16)-amount, stepMode);

	return nudgeStep((int16)-amount, (int16)-amount, stepMode);
}

int32 ObjectView::getControlSetting(int setting, bool &value) const {
	switch (setting) {
	case kControlWrapPan:
		value = _wrapPan;
		return kErrNone;

	case kControlWrapTilt:
		value = _wrapTilt;
		return kErrNone;

	case kControlCanZoom:
		value = _canZoom;
		return kErrNone;

	case kControlReverseHorizontal:
		value = _reverseHorizontal;
		return kErrNone;

	case kControlReverseVertical:
		value = _reverseVertical;
		return kErrNone;

	case kControlSwapHorizontalVertical:
		value = _swapHorizontalVertical;
		return kErrNone;

	case kControlTranslation:
		value = _translation;
		return kErrNone;

	default:
		value = false;
		return kErrSetting;
	}
}

int32 ObjectView::setControlSetting(int setting, bool value) {
	int32 result = kErrNone;

	switch (setting) {
	case 0:
		break;

	case kControlWrapPan:
		_wrapPan = value;
		break;

	case kControlWrapTilt:
		_wrapTilt = value;
		break;

	case kControlCanZoom:
		_canZoom = value;
		break;

	case kControlReverseHorizontal:
		_reverseHorizontal = value;
		break;

	case kControlReverseVertical:
		_reverseVertical = value;
		break;

	case kControlSwapHorizontalVertical:
		_swapHorizontalVertical = value;
		break;

	case kControlTranslation:
		_translation = value;
		break;

	default:
		result = kErrSetting;
		break;
	}

	updateFromTime();
	return result;
}

int32 ObjectView::getAnimationSetting(int setting, bool &value) const {
	switch (setting) {
	case kAnimationPalindromeViewFrames:
		value = _palindromeViewFrames;
		return kErrNone;

	case kAnimationStartFirstViewFrame:
		value = _startFirstViewFrame;
		return kErrNone;

	case kAnimationDontLoopViewFrames:
		value = _dontLoopViewFrames;
		return kErrNone;

	case kAnimationPlayEveryViewFrame:
		value = _playEveryViewFrame;
		return kErrNone;

	case kAnimationSyncViewToFrameRate:
		value = _syncViewToFrameRate;
		return kErrNone;

	case kAnimationPalindromeViews:
		value = _palindromeViews;
		return kErrNone;

	case kAnimationPlayStreamingViews:
		value = _playStreamingViews;
		return kErrNone;

	default:
		value = false;
		return kErrSetting;
	}
}

int32 ObjectView::setAnimationSetting(int setting, bool value) {
	switch (setting) {
	case kAnimationPalindromeViewFrames:
		_palindromeViewFrames = value;
		break;

	case kAnimationStartFirstViewFrame:
		_startFirstViewFrame = value;
		break;

	case kAnimationDontLoopViewFrames:
		_dontLoopViewFrames = value;
		break;

	case kAnimationPlayEveryViewFrame:
		_playEveryViewFrame = value;
		break;

	case kAnimationSyncViewToFrameRate:
		_syncViewToFrameRate = value;
		break;

	case kAnimationPalindromeViews:
		_palindromeViews = value;
		break;

	case kAnimationPlayStreamingViews:
		_playStreamingViews = value;
		break;

	default:
		return kErrSetting;
	}

	updateFromTime();
	return kErrNone;
}

void ObjectView::enableFrameAnimation(bool enable) {
	if (_frameAnimation == enable)
		return;

	_frameAnimation = enable;
	updateFromTime();
	setViewAngles(_state.pan, _state.tilt);
}

void ObjectView::enableViewAnimation(bool enable) {
	if (_viewAnimation == enable)
		return;

	_viewAnimation = enable;
	updateFromTime();
	setViewAngles(_state.pan, _state.tilt);
}

float ObjectView::frameRate() const {
	return (float)((double)_frameRate * (double)1.52587890625e-05f);
}

float ObjectView::viewRate() const {
	return (float)((double)_viewRate * (double)1.52587890625e-05f);
}

int32 ObjectView::setRate(float rate, bool frames) {
	int32 result = kErrNone;
	int32 fixed = ftol32((double)rate * 65536.0);

	if (fixed < -6553600) {
		result = kErrOutOfRange;
		fixed = -6553600;
	}

	if (fixed > 6553600) {
		result = kErrOutOfRange;
		fixed = 6553600;
	}

	if (frames)
		_frameRate = fixed;
	else
		_viewRate = fixed;

	return result;
}

int32 ObjectView::setFrameRate(float rate) {
	return setRate(rate, true);
}

int32 ObjectView::setViewRate(float rate) {
	return setRate(rate, false);
}

} // End of namespace QuickTimeVr
