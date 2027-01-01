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

// The tables are worked out in doubles in the order of the original; a product that is added to
// another number must not be fused with it.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/vr/legacy_renderer.h"

#include "common/util.h"

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

// The number that the original used for pi; it has seven digits.
const double kPi = 3.1415926;
const double kTwoPi = 3.1415926 * 2.0;

// How many periods a value is brought round before it is cut instead. The angles of a view are
// never far from the range; a damaged movie may give a number that is.
const int kMostWraps = 100000;

// Bring a value into the range from 0 up to the period by adding it or taking it away; a number
// that is not a number is left.
inline void wrapIntoPeriod(double &value, double period) {
	for (int i = 0; value < 0.0 && i < kMostWraps; i++)
		value += period;

	for (int i = 0; period <= value && i < kMostWraps; i++)
		value -= period;

	if (value < 0.0 || period <= value)
		value = 0.0;
}

// The remainder of a number of bytes round a ring, which is never negative; 0 for a ring that has
// no size.
inline int64 wrapIntoRing(int64 value, int64 ringBytes) {
	if (ringBytes <= 0)
		return 0;

	value %= ringBytes;
	return value < 0 ? value + ringBytes : value;
}

// A comparison of the original is written as the opposite of the one it is not, so that a number
// that is not a number takes the branch that the original took.
inline bool below(double a, double b) {
	return !(a >= b);
}

inline bool belowOrEqual(double a, double b) {
	return !(a > b);
}

inline bool orderedNotEqual(double a, double b) {
	return a < b || a > b;
}

// The first value is kept only when the second is greater.
inline double smaller(double first, double second) {
	return second > first ? first : second;
}

inline double larger(double first, double second) {
	return first >= second ? first : second;
}

inline double arcTangent(double value) {
	return atan2(value, 1.0);
}

bool isFullCircle(double span) {
	return !(fabs(kPi * -2.0 + span) >= 0.0001);
}

// The offsets of the positions are numbers of 32 bits that wrap, as in the original.
inline int32 wrapOffset(uint32 stride, uint32 rows) {
	return (int32)(stride * rows);
}

} // End of anonymous namespace

LegacyPanoramaRenderer::LegacyPanoramaRenderer(int width, int height, LegacyLayout layout, int rowAlignment) : _layout(layout),
		_rowAlignment(rowAlignment), _bytesPerPixel(legacyBytesPerPixel(layout)), _width(width), _height(height), _cache(nullptr),
		_viewRect(0, 0, width, height), _quality(768), _warpMode(2), _wraps(true), _clampFlags(0), _horizontalScale(0.0), _verticalScale(0.0),
		_aspect(1.0), _maxVerticalHalfAngle(kPi * 0.25), _verticalCenter(0.0), _sourcePanStart(0.0), _sourcePanEnd(kPi * 2.0),
		_panoramaPixelHeight(0.0), _fieldOfView(0.0), _tilt(0.0), _center(0.0), _maxTilt(0.0), _minTilt(0.0), _minPan(0.0), _maxPan(0.0),
		_minFieldOfView(kPi * 0.005555555555555556), _maxFieldOfView(0.0), _previousFieldOfView(0.0), _previousTilt(0.0), _requestedTilt(0.0),
		_previousCenter(0.0), _transitionLeft(0), _transitionFieldOfView(0.0), _transitionFieldOfViewStep(0.0), _transitionTilt(0.0),
		_transitionTiltStep(0.0), _transitionCenter(0.0), _transitionCenterStep(0.0), _projectedHorizontalSpan(0.0), _projectedTop(0.0), _projectedBottom(0.0), _edgeAngle(0.0), _warpScale(0.0),
		_verticalStep(0), _halfWidth(0), _sourceVerticalExtent(0), _verticalCenterOffset(0), _centerOffset(0), _projectionDirty(true),
		_warpMapDirty(true), _primaryDirty(true), _secondaryDirty(true), _presented(nullptr) {
	setMaximumFieldOfView(kPi * 0.5);
	setViewLimits(0.0, _sourcePanEnd, kPi * 0.5, kPi * -0.5);
	_columnMap.resize(width);
	_rowMap.resize(width);
	_warpMap.resize(height);
}

double LegacyPanoramaRenderer::upperTiltLimit() const {
	if (_verticalCenter != 0.0)
		return _maxVerticalHalfAngle - fabs(_verticalCenter) + _verticalCenter;

	return _maxVerticalHalfAngle;
}

double LegacyPanoramaRenderer::lowerTiltLimit() const {
	if (_verticalCenter != 0.0)
		return fabs(_verticalCenter) - _maxVerticalHalfAngle + _verticalCenter;

	return -_maxVerticalHalfAngle;
}

void LegacyPanoramaRenderer::setViewLimits(double minPan, double maxPan, double minTilt, double maxTilt) {
	_maxTilt = larger(minTilt, maxTilt);
	_minTilt = smaller(minTilt, maxTilt);

	if (belowOrEqual(maxPan, minPan)) {
		for (int i = 0; i < kMostWraps; i++) {
			maxPan += kTwoPi;
			if (!belowOrEqual(maxPan, minPan))
				break;
		}

		if (belowOrEqual(maxPan, minPan))
			maxPan = minPan + kTwoPi;
	}

	_minPan = minPan;
	_maxPan = maxPan;
	_clampFlags = 0;
	_wraps = isFullCircle(maxPan - minPan);
}

void LegacyPanoramaRenderer::effectiveLimits(double &minPan, double &maxPan, double &maxTilt, double &minTilt) {
	maxTilt = smaller(upperTiltLimit() - 0.0001, _maxTilt);
	minTilt = larger(lowerTiltLimit() + 0.0001, _minTilt);
	minPan = larger(_sourcePanStart, _minPan);
	maxPan = smaller(_sourcePanEnd, _maxPan);
}

void LegacyPanoramaRenderer::setMaximumFieldOfView(double radians) {
	_maxFieldOfView = larger(_minFieldOfView, radians);
}

void LegacyPanoramaRenderer::setMinimumFieldOfView(double radians) {
	_minFieldOfView = larger(radians, kPi * 0.005555555555555556);
	_minFieldOfView = smaller(_minFieldOfView, _maxFieldOfView);
}

void LegacyPanoramaRenderer::setTileCache(LegacyTileCache *cache) {
	_cache = cache;

	double previousScale = _horizontalScale;
	double sourceSpan = _sourcePanEnd - _sourcePanStart;
	_horizontalScale = (double)(cache->tileHeight() * cache->panoramaRows()) / sourceSpan * kPi * 2.0;

	double panoramaWidth = (double)(cache->tileWidth() * cache->panoramaColumns());
	_panoramaPixelHeight = tan(_maxVerticalHalfAngle);
	double upperTangent = tan(upperTiltLimit());
	_verticalScale = _panoramaPixelHeight / (upperTangent - tan(lowerTiltLimit())) * panoramaWidth * 2.0;

	if (previousScale != 0.0)
		_center = _horizontalScale / previousScale * _center;

	recomputeProjection();
	clampView();
	normalizeCenter();
}

void LegacyPanoramaRenderer::setDimensions(int width, int height) {
	_width = width;
	_height = height;
	_primaryDirty = true;
	_secondaryDirty = true;
	_columnMap.resize(width);
	_rowMap.resize(width);
	_warpMap.resize(height);
	_warpMapDirty = true;
	_projectionDirty = true;

	if (_cache) {
		recomputeProjection();
		clampView();
		normalizeCenter();
	}
}

void LegacyPanoramaRenderer::setGeometry(double panStart, double panEnd, double upperTilt, double lowerTilt, double aspect) {
	if (!_cache || !below(lowerTilt, upperTilt) || !(panEnd > panStart))
		return;

	_maxVerticalHalfAngle = fabs(upperTilt);
	if (fabs(lowerTilt) > _maxVerticalHalfAngle)
		_maxVerticalHalfAngle = fabs(lowerTilt);

	_sourcePanStart = panStart;
	_sourcePanEnd = panEnd;
	_verticalCenter = (lowerTilt + upperTilt) * 0.5;
	_aspect = aspect;
	_horizontalScale = (double)(_cache->tileHeight() * _cache->panoramaRows()) / (panEnd - panStart) * kPi * 2.0;

	double panoramaWidth = (double)(_cache->tileWidth() * _cache->panoramaColumns());
	_panoramaPixelHeight = tan(_maxVerticalHalfAngle);
	double upperLimit = upperTiltLimit();
	double lowerLimit = lowerTiltLimit();
	_verticalScale = _panoramaPixelHeight / (tan(upperLimit) - tan(lowerLimit)) * panoramaWidth * 2.0;

	if (_sourcePanStart > _minPan)
		_minPan = _sourcePanStart;

	if (below(_sourcePanEnd, _maxPan))
		_maxPan = _sourcePanEnd;

	if (_maxTilt > upperLimit)
		_maxTilt = upperLimit;

	if (below(_minTilt, lowerLimit))
		_minTilt = lowerLimit;

	_clampFlags = 0;
	_wraps = isFullCircle(_maxPan - _minPan);
	recomputeProjection();
	clampView();
	normalizeCenter();
}

// The height of the part of the stored image that the view can look at, as an angle around the pan.
double LegacyPanoramaRenderer::visibleVerticalSpan() const {
	if (_wraps && _cache->tileHeight() * _cache->panoramaRows() <= _cache->tileHeight() * _cache->cacheRows())
		return kPi * 2.0;

	double sourceSpan = (_sourcePanEnd - _sourcePanStart) * 0.5;
	double cachedSpan = (double)_cache->cachedHeight() / _horizontalScale * kPi;
	if (below(cachedSpan, sourceSpan))
		sourceSpan = cachedSpan;

	return sourceSpan;
}

double LegacyPanoramaRenderer::maximumFieldOfView() {
	double minPan, maxPan, maxTilt, minTilt;

	double maximum = smaller(_maxFieldOfView, _maxVerticalHalfAngle - fabs(_verticalCenter) - 0.0001);
	effectiveLimits(minPan, maxPan, maxTilt, minTilt);
	maximum = smaller(maximum, (maxTilt - minTilt) * 0.5);

	double remainingWidth = _verticalScale - (double)(2 * _cache->cachedWidth());
	if (remainingWidth > 0.0) {
		double cacheMaximum = (_maxVerticalHalfAngle - arcTangent(_panoramaPixelHeight / _verticalScale * remainingWidth)) * 0.5;
		if (below(cacheMaximum, maximum))
			maximum = cacheMaximum;
	}

	return maximum;
}

void LegacyPanoramaRenderer::recomputeProjection() {
	_clampFlags &= 0xFFFFFFCFu;
	if (_warpMode == 0)
		_maxVerticalHalfAngle = _verticalScale / _horizontalScale * kPi;

	double minimum = _minFieldOfView;
	double maximum = maximumFieldOfView();
	if (below(_fieldOfView, minimum)) {
		_clampFlags |= kClampFieldMin;
		_fieldOfView = minimum;
	} else if (_fieldOfView > maximum) {
		_clampFlags |= kClampFieldMax;
		_fieldOfView = maximum;
	}

	if (_warpMode != 0)
		_projectedHorizontalSpan = arcTangent(tan(_fieldOfView) / (double)_height * (double)_width * _aspect);
	else
		_projectedHorizontalSpan = (double)_width / (double)_height * _fieldOfView * _aspect;

	double visibleSpan = visibleVerticalSpan();
	double maximumSpan = visibleSpan - 0.05;
	if (below(_maxPan - _minPan, maximumSpan))
		maximumSpan = _maxPan - _minPan;

	if (_projectedHorizontalSpan > maximumSpan) {
		_clampFlags |= kClampFieldMax;
		_projectedHorizontalSpan = maximumSpan;
		if (_warpMode != 0)
			_fieldOfView = arcTangent(tan(maximumSpan) / ((double)_width * _aspect) * (double)_height);
		else
			_fieldOfView = (double)_height / ((double)_width * _aspect) * maximumSpan;
	}

	_edgeAngle = acos(tan(_projectedHorizontalSpan) * (cos(_fieldOfView) / tan(visibleSpan)));
	if (orderedNotEqual(_previousFieldOfView, _fieldOfView))
		_projectionDirty = true;

	if (orderedNotEqual(_previousFieldOfView, _fieldOfView) || orderedNotEqual(_tilt, _previousTilt))
		_warpMapDirty = true;
}

void LegacyPanoramaRenderer::applyFieldOfView(double radians) {
	_previousFieldOfView = _fieldOfView;
	_fieldOfView = radians * 0.5;
	_previousTilt = _tilt;
	recomputeProjection();
	clampView();
	normalizeCenter();
}

void LegacyPanoramaRenderer::clampView() {
	double minPan, maxPan, maxTilt, minTilt;
	effectiveLimits(minPan, maxPan, maxTilt, minTilt);

	double tilt = _tilt;
	uint32 flags = _clampFlags & 0xFFFFFFF3u;
	_clampFlags = flags;

	if (_fieldOfView + tilt > maxTilt) {
		tilt = maxTilt - _fieldOfView;
		_clampFlags = flags | kClampTiltHigh;
	} else if (below(tilt - _fieldOfView, minTilt)) {
		tilt = _fieldOfView + minTilt;
		_clampFlags = flags | kClampTiltLow;
	}

	// Where the visible part of the panorama does not reach all the way round, the corners of the
	// view must stay inside it.
	if (tilt != 0.0 && kPi - 0.001 > visibleVerticalSpan()) {
		if (below(0.0, tilt) && below(_edgeAngle - _fieldOfView, tilt)) {
			tilt = _edgeAngle - _fieldOfView;
			_clampFlags |= kClampTiltHigh;
		} else if (tilt < 0.0 && _fieldOfView - _edgeAngle > tilt) {
			tilt = _fieldOfView - _edgeAngle;
			_clampFlags |= kClampTiltLow;
		}
	}

	_tilt = tilt;
	_projectedTop = tan(_fieldOfView + tilt);
	_projectedBottom = tan(_tilt - _fieldOfView);

	if (orderedNotEqual(_previousTilt, _tilt) && _warpMode == 2) {
		_warpMapDirty = true;
		_projectionDirty = true;
	}
}

void LegacyPanoramaRenderer::normalizeCenter() {
	double circumference = (double)(_cache->tileHeight() * _cache->panoramaRows());

	if (_wraps) {
		wrapIntoPeriod(_center, circumference);
		return;
	}

	if (_projectionDirty)
		buildColumnMaps();

	double minimumCenter = sourceXOfAngle(_minPan) + (double)_centerOffset;
	double maximumCenter = sourceXOfAngle(_maxPan) - (double)_centerOffset;
	uint32 flags = _clampFlags & 0xFFFFFFFCu;
	_clampFlags = flags;

	if (_center > minimumCenter) {
		if (_center >= maximumCenter) {
			_clampFlags = flags | kClampPanHigh;
			_center = maximumCenter - 1.0;
		}
	} else {
		_clampFlags = flags | kClampPanLow;
		_center = minimumCenter + 1.0;
	}
}

double LegacyPanoramaRenderer::sourceXOfAngle(double angle) const {
	return (angle - _sourcePanStart) / (kPi * 2.0) * _horizontalScale;
}

double LegacyPanoramaRenderer::angleOfSourceX(double sourceX) const {
	return kPi / _horizontalScale * sourceX * 2.0 + _sourcePanStart;
}

double LegacyPanoramaRenderer::centerAngle() const {
	return angleOfSourceX(_center);
}

void LegacyPanoramaRenderer::setCenterAngle(double angle) {
	_previousCenter = _center;
	_center = sourceXOfAngle(angle);
	normalizeCenter();
}

void LegacyPanoramaRenderer::setTilt(double angle) {
	if (orderedNotEqual(_tilt, angle)) {
		_previousTilt = _requestedTilt;
		_requestedTilt = angle;
		_tilt = angle;
		clampView();

		if (orderedNotEqual(_requestedTilt, _tilt))
			_requestedTilt = _tilt;
	}
}

void LegacyPanoramaRenderer::setWarpMode(int mode) {
	if (_warpMode != mode) {
		_warpMode = mode;
		recomputeProjection();
		clampView();
		normalizeCenter();
		_projectionDirty = true;
		_warpMapDirty = true;
	}
}

void LegacyPanoramaRenderer::prepareForFrame() {
	if (_fieldOfView == 0.0)
		applyFieldOfView(kPi * 0.25);

	if (_horizontalScale == 0.0) {
		double lowerTilt = lowerTiltLimit();
		double upperTilt = upperTiltLimit();
		setGeometry(_sourcePanStart, _sourcePanEnd, upperTilt, lowerTilt, 1.0);
	}

	_warpMapDirty = true;
	_projectionDirty = true;
}

// The way from one position round the stored image to another, the shorter way round when the
// panorama goes all the way round.
static double shortestWrappedDelta(double first, double second, double circumference) {
	const double direct = second - first;
	double wrapped;

	if (second >= first)
		wrapped = direct - circumference;
	else
		wrapped = circumference - first + second;

	return fabs(wrapped) > fabs(direct) ? direct : wrapped;
}

int LegacyPanoramaRenderer::transitionFrameCount(double step) const {
	const double tiltFrames = fabs((_tilt - _previousTilt) / (kPi * step));
	double frames = fabs((_fieldOfView - _previousFieldOfView) / (kPi * step));
	const double panFrames = fabs(shortestWrappedDelta(_previousCenter, _center, _horizontalScale)) / (_horizontalScale * step);

	if (tiltFrames > frames)
		frames = tiltFrames;

	if (below(frames, panFrames))
		frames = panFrames;

	const int32 count = ftol32(frames + 0.5);
	return count == 0 ? 1 : count;
}

void LegacyPanoramaRenderer::beginTransition(int frameCount) {
	if (frameCount < 1)
		return;

	const double count = (double)frameCount;

	_transitionFieldOfViewStep = (_fieldOfView - _previousFieldOfView) / count;
	_transitionTiltStep = (_tilt - _previousTilt) / count;
	_transitionCenterStep = shortestWrappedDelta(_previousCenter, _center, _horizontalScale) / count;
	_transitionLeft = frameCount;
	_transitionTilt = _previousTilt + _transitionTiltStep;
	_transitionCenter = _previousCenter + _transitionCenterStep;
	_transitionFieldOfView = (_previousFieldOfView + _transitionFieldOfViewStep) * 2.0;

	prepareForFrame();
	applyFieldOfView(_transitionFieldOfView);
}

bool LegacyPanoramaRenderer::stepTransition() {
	if (_transitionLeft <= 0)
		return false;

	setTilt(_transitionTilt);
	_previousCenter = _center;
	_center = _transitionCenter;
	normalizeCenter();
	renderFrame();

	_transitionLeft--;
	_transitionFieldOfView = _transitionFieldOfView + _transitionFieldOfViewStep * 2.0;
	_transitionCenter = _transitionCenter + _transitionCenterStep;

	if (_transitionLeft > 0) {
		_transitionTilt = _transitionTilt + _transitionTiltStep;
		applyFieldOfView(_transitionFieldOfView);
	}

	return _transitionLeft > 0;
}

// The maps of the columns: for every column of the picture the position around the pan, in 1/1024
// of a pixel from the centre of the view, and the factor that scales the walk down the column.
void LegacyPanoramaRenderer::buildColumnMaps() {
	double span;

	if (_tilt != 0.0 && _warpMode == 2) {
		double edgeTilt = _tilt <= 0.0 ? _tilt - _fieldOfView : _tilt + _fieldOfView;
		edgeTilt = fabs(edgeTilt);
		double projectedTangent = tan(_projectedHorizontalSpan);
		double scaledTangent = cos(_fieldOfView) * projectedTangent;
		span = arcTangent(scaledTangent / cos(edgeTilt));
	} else {
		span = _projectedHorizontalSpan;
	}

	int32 width = _width;

	if (_warpMode) {
		int32 halfCount = MIN<int32>((width + 3) / 2, width);
		double sourceScale = _horizontalScale / (kPi * 2.0) * 1024.0;
		double cosine = cos(span);
		double sine = -sin(span);
		double sineStep = sine / (double)(1 - width) * 2.0;

		for (int32 i = 0; i < halfCount; i++) {
			double angle = atan2(sine, cosine);
			_columnMap[i] = (uint32)ftol32((span + angle) * sourceScale + 0.5);
			_rowMap[i] = ftol32(cos(angle) * 1024.0 + 0.5);
			sine = sineStep + sine;
		}

		// The other half is the first one seen in a mirror at its last column.
		uint32 center = 2u * _columnMap[halfCount - 1];
		for (int32 k = 1; k <= width - halfCount; k++) {
			_columnMap[halfCount - 1 + k] = center - _columnMap[halfCount - k];
			_rowMap[halfCount - 1 + k] = _rowMap[halfCount - k];
		}
	} else {
		uint32 offset = 0;
		uint32 step = (uint32)ftol32(_horizontalScale / (((double)width - 1.0) * kPi) * span * 1024.0);

		for (int32 i = 0; i < width; i++) {
			_columnMap[i] = offset;
			_rowMap[i] = 1024;
			offset += step;
		}
	}

	_projectionDirty = false;
	_centerOffset = (int32)(_columnMap[width - 1] >> 11);
}

void LegacyPanoramaRenderer::visibleBounds(int32 bounds[4]) {
	if (_projectionDirty)
		buildColumnMaps();

	int32 panoramaHeight = _cache->tileHeight() * _cache->panoramaRows();
	double horizontalExtent = (double)(_centerOffset + 1);
	int64 right = (int32)ftol32(horizontalExtent + _center + 1.0);
	bounds[3] = (int32)right;

	if (_wraps && panoramaHeight <= (int32)right)
		bounds[3] = (int32)(right - panoramaHeight);

	int64 left = ftol32(_center - horizontalExtent - 1.0);
	bounds[1] = (int32)left;
	if (_wraps && (int32)left < 0)
		bounds[1] = (int32)(panoramaHeight + left);

	double scale = _verticalScale;
	double spanBelow;
	if (_warpMode) {
		double height = _panoramaPixelHeight;
		double bottomRatio = height - _projectedBottom;
		bounds[0] = ftol32((height - _projectedTop) / height * scale * 0.5 - 1.0);
		spanBelow = bottomRatio / height;
	} else {
		double lowerAngle = _tilt - _fieldOfView;
		bounds[0] = ftol32((_maxVerticalHalfAngle - (_fieldOfView + _tilt)) / _maxVerticalHalfAngle * scale * 0.5 - 1.0);
		spanBelow = (_maxVerticalHalfAngle - lowerAngle) / _maxVerticalHalfAngle;
	}

	bounds[2] = ftol32(spanBelow * scale * 0.5 + 1.0);
	if (_verticalCenter < 0.0) {
		int32 shift = ftol32(scale - (double)(_cache->tileWidth() * _cache->panoramaColumns()));
		bounds[0] -= shift;
		bounds[2] -= shift;
	}
}

// The map of the rows for the second pass: where each row of the picture takes its line from, in
// 1/1024 of a row.
void LegacyPanoramaRenderer::buildRowMap() {
	if (_warpMode != 2 || _tilt == 0.0)
		return;

	double top = _projectedTop;
	double bottom = _projectedBottom;
	double upperScale, lowerScale, tiltScale, scaledTop, scaledBottom, valueScale;

	if (below(0.0, _tilt)) {
		tiltScale = sin(_fieldOfView) * sqrt(top * top + 1.0) * 2.0;
		upperScale = 1.0;
		valueScale = sin(fabs(_tilt)) * tiltScale;
		lowerScale = valueScale + 1.0;
		scaledTop = top;
		scaledBottom = lowerScale * bottom;
	} else {
		tiltScale = sin(_fieldOfView) * sqrt(bottom * bottom + 1.0) * 2.0;
		lowerScale = 1.0;
		valueScale = sin(fabs(_tilt)) * tiltScale;
		upperScale = valueScale + 1.0;
		scaledTop = upperScale * top;
		scaledBottom = bottom;
	}

	double numeratorStep = (scaledTop - scaledBottom) / (top - bottom);
	double scaleStep = (upperScale - lowerScale) / (double)(_height - 1);
	double numerator = (double)(_height - 1) / (top - bottom) * scaledTop;
	double reference = (double)(_height - 1) * (top / (top - bottom));

	double scale = upperScale;
	double current = numerator;
	for (int y = 0; y < _height; y++) {
		_warpMap[y] = (uint32)ftol32((reference - current / scale) * 1024.0 + 0.5);
		current -= numeratorStep;
		scale -= scaleStep;
	}

	_warpMapDirty = false;
	_warpScale = (double)_width / ((valueScale + 1.0) * (double)(2 * _height)) * valueScale;
}

void LegacyPanoramaRenderer::ensureFrame(Frame &frame, bool &dirty) {
	if (!dirty)
		return;

	frame.rowBytes = ~(_rowAlignment - 1) & (_rowAlignment + _width * _bytesPerPixel - 1);
	frame.bytes.resize(frame.rowBytes * (_height + 1) + 16);
	for (uint i = 0; i < frame.bytes.size(); i++)
		frame.bytes[i] = 0;

	dirty = false;
}

// Work out the place of one column of the picture in the stored image: the line to read, the
// position along it where the walk starts, the step of the walk, and, when the picture is made at
// high quality and the column lies half way between two lines, make the column at once from the two
// lines.
int LegacyPanoramaRenderer::resolveSource(uint32 sourceSpan, int64 wrappedBase, int64 wrapBytes, int column, uint32 &position, int32 &step,
		int64 &source, byte *destination) {
	bool average = _quality > 0x200;
	int bytesPerPixel = _bytesPerPixel;
	int rowBytes = _cache->rowBytes();
	uint32 factor = (uint32)_rowMap[column];

	position = (uint32)_halfWidth - (uint32)_verticalCenterOffset * factor - (uint32)_sourceVerticalExtent;
	if (position >= sourceSpan)
		position -= sourceSpan;

	step = (int32)((factor * (uint32)_verticalStep) >> 10);

	int64 line = wrappedBase - (int64)wrapOffset((uint32)rowBytes, _columnMap[column] >> 10);
	if (line < 0)
		line = wrapIntoRing(line, wrapBytes);

	source = line + (int32)((position >> 10) * (uint32)bytesPerPixel);

	if (average && (_columnMap[column] & 0x200) != 0 && bytesPerPixel > 1) {
		int64 previous = source - rowBytes;
		if (previous < 0)
			previous = wrapIntoRing(previous, wrapBytes);

		int64 size = _cache->bufferBytes();
		uint32 fraction = position & 0x3FF;

		if (legacyBlitFits(bytesPerPixel, source, size, _height, fraction, step) && legacyBlitFits(bytesPerPixel, previous, size, _height, fraction, step))
			legacyBlits(_layout).edge(_height, _cache->buffer() + source, _cache->buffer() + previous, fraction, step, destination, _primary.rowBytes);

		return 1;
	}

	return 0;
}

void LegacyPanoramaRenderer::renderColumns() {
	if (_projectionDirty)
		buildColumnMaps();

	int32 bounds[4];
	visibleBounds(bounds);
	_cache->loadVisibleTiles(bounds);

	const LegacyBlits &blits = legacyBlits(_layout);
	int tileWidth = _cache->tileWidth();
	int tileHeight = _cache->tileHeight();
	int rowBytes = _cache->rowBytes();
	int64 wrapBytes = (int64)rowBytes * tileHeight * _cache->cacheRows();

	int64 wrappedBase = wrapOffset((uint32)rowBytes, _columnMap[_width - 1] >> 10);

	// The vertical position of the part of the image that is in memory: all of it, as the whole
	// width is kept.
	if (belowOrEqual(0.0, _verticalCenter)) {
		_sourceVerticalExtent = 0;
	} else {
		double panoramaWidth = (double)(tileWidth * _cache->panoramaColumns());
		_sourceVerticalExtent = ftol32((0.0 - panoramaWidth + _verticalScale) * 1024.0);
	}

	double center = _center - (double)_centerOffset;
	if (center < 0.0) {
		double circumference = (double)(tileHeight * _cache->panoramaRows());
		for (int i = 0; center < 0.0 && i < kMostWraps; i++)
			center = center + circumference;

		if (center < 0.0)
			center = 0.0;
	}

	wrappedBase += (int64)rowBytes * (ftol32(center) % (tileHeight * _cache->cacheRows()));
	wrappedBase = wrapIntoRing(wrappedBase, wrapBytes);

	double halfScale = _verticalScale * 0.5;
	double origin;
	if (_warpMode) {
		double height = _panoramaPixelHeight;
		double range = (_projectedTop - _projectedBottom) / height;
		origin = _projectedTop / height;
		_verticalStep = ftol32(range / (double)_height * halfScale * 1024.0 + 0.5);
	} else {
		double range = _fieldOfView / _maxVerticalHalfAngle;
		_verticalStep = ftol32(range * 2.0 / (double)_height * halfScale * 1024.0 + 0.5);
		origin = (_tilt + _fieldOfView) / _maxVerticalHalfAngle;
	}

	_verticalCenterOffset = ftol32(origin * halfScale + 0.5);
	_halfWidth = ftol32(halfScale * 1024.0 + 0.5);

	uint32 sourceSpan = (uint32)(tileWidth * _cache->cacheColumns()) << 10;
	const byte *buffer = _cache->buffer();
	int64 bufferSize = _cache->bufferBytes();
	byte *output = &_primary.bytes[0];
	int outputRowBytes = _primary.rowBytes;

	uint32 position;
	int32 step;
	int64 source;

	if (_quality < 0x200) {
		// Two columns at a time, both from the position and the step of the first one.
		int pairs = (int16)(_width >> 1);
		for (int pair = 0; pair < pairs; pair++) {
			uint32 firstPosition;
			int32 firstStep;
			int64 firstSource, secondSource;
			resolveSource(sourceSpan, wrappedBase, wrapBytes, 2 * pair, firstPosition, firstStep, firstSource, nullptr);
			resolveSource(sourceSpan, wrappedBase, wrapBytes, 2 * pair + 1, position, step, secondSource, nullptr);
			if (legacyBlitFits(_bytesPerPixel, firstSource, bufferSize, _height, firstPosition & 0x3FF, firstStep) &&
					legacyBlitFits(_bytesPerPixel, secondSource, bufferSize, _height, firstPosition & 0x3FF, firstStep))
				blits.twin(_height, buffer + firstSource, buffer + secondSource, firstPosition & 0x3FF, firstStep, output, outputRowBytes);

			output += 2 * _bytesPerPixel;
		}

		if (_width & 1) {
			resolveSource(sourceSpan, wrappedBase, wrapBytes, _width - 1, position, step, source, nullptr);
			if (legacyBlitFits(_bytesPerPixel, source, bufferSize, _height, position & 0x3FF, step))
				blits.narrow(_height, buffer + source, position & 0x3FF, step, output, outputRowBytes);
		}
	} else {
		for (int column = 0; column < _width; column++) {
			if (!resolveSource(sourceSpan, wrappedBase, wrapBytes, column, position, step, source, output) &&
					legacyBlitFits(_bytesPerPixel, source, bufferSize, _height, position & 0x3FF, step))
				blits.wide(_height, buffer + source, position & 0x3FF, step, output, outputRowBytes);

			output += _bytesPerPixel;
		}
	}
}

// The second pass: every row of the picture is a line of the first, taken a little in from both
// ends at the top or at the bottom and stretched back to the full width.
void LegacyPanoramaRenderer::warpRows() {
	if (_warpMapDirty)
		buildRowMap();

	const LegacyBlits &blits = legacyBlits(_layout);
	const byte *source = &_primary.bytes[0];
	byte *destination = &_secondary.bytes[0];
	uint32 heightFixed = (uint32)((int32)_height << 10);
	uint32 widthFixed = (uint32)((int32)_width << 10);
	bool positiveTilt = below(0.0, _tilt);
	uint32 warpScale = (uint32)ftol32(_warpScale * 1024.0);
	bool average = _quality > 0x200;
	int sourceRowBytes = _primary.rowBytes;
	int64 sourceSize = (int64)_primary.bytes.size();

	if (_width < 2)
		return;

	for (int y = 0; y < _height; y++) {
		uint32 warpValue = _warpMap[y];
		uint32 inset;

		if (positiveTilt) {
			if (heightFixed <= warpValue)
				return;

			inset = warpScale * warpValue;
		} else {
			inset = (heightFixed - warpValue) * warpScale;
		}

		inset >>= 10;
		int64 offset = (int32)((warpValue >> 10) * (uint32)sourceRowBytes + (inset >> 10) * (uint32)_bytesPerPixel);
		uint32 step = (widthFixed - 2u * inset) / (uint32)(_width - 1);

		// A row that the map takes from outside the picture has nothing to show.
		bool fits = legacyBlitFits(_bytesPerPixel, offset, sourceSize, _width, inset & 0x3FF, (int32)step);

		if (average && (warpValue & 0x200) != 0 && _bytesPerPixel > 1 && y < _height - 1) {
			if (fits && legacyBlitFits(_bytesPerPixel, offset + sourceRowBytes, sourceSize, _width, inset & 0x3FF, (int32)step))
				blits.edge(_width, source + offset, source + offset + sourceRowBytes, inset & 0x3FF, (int32)step, destination, _bytesPerPixel);
		} else if (fits) {
			if (_quality < 0x200)
				blits.narrow(_width, source + offset, inset & 0x3FF, (int32)step, destination, _bytesPerPixel);
			else
				blits.wide(_width, source + offset, inset & 0x3FF, (int32)step, destination, _bytesPerPixel);
		}

		destination += _secondary.rowBytes;
	}
}

void LegacyPanoramaRenderer::renderFrame() {
	ensureFrame(_primary, _primaryDirty);
	renderColumns();

	if (_tilt == 0.0 || _warpMode != 2) {
		_presented = &_primary;
		return;
	}

	ensureFrame(_secondary, _secondaryDirty);
	warpRows();
	_presented = &_secondary;
}

void LegacyPanoramaRenderer::viewPointToPanorama(const Common::Point &point, double &x, double &y) {
	int32 viewWidth = _viewRect.right - _viewRect.left;
	int32 viewHeight = _viewRect.bottom - _viewRect.top;
	int16 horizontal = (int16)(point.x - _viewRect.left);
	int16 vertical = (int16)(point.y - _viewRect.top);

	if ((viewWidth != _width || viewHeight != _height) && viewWidth != 0 && viewHeight != 0) {
		horizontal = (int16)((uint32)((int32)horizontal * ((_width << 16) / viewWidth)) >> 16);
		vertical = (int16)((uint32)((int32)vertical * ((_height << 16) / viewHeight)) >> 16);
	}

	if (horizontal >= 0) {
		if (horizontal >= _width)
			horizontal = (int16)(_width - 1);
	} else {
		horizontal = 0;
	}

	if (vertical >= 0) {
		if (vertical >= _height)
			vertical = (int16)(_height - 1);
	} else {
		vertical = 0;
	}

	int32 column;
	int32 row;

	if ((_tilt > 0.001 || below(_tilt, -0.001)) && _warpMode == 2) {
		uint32 heightFixed = (uint32)(_height << 10);
		uint32 widthFixed = (uint32)(_width << 10);
		uint32 warpScale = (uint32)ftol32(_warpScale * 1024.0);
		uint32 warpValue = _warpMap[vertical];
		uint32 inset;

		if (below(0.0, _tilt))
			inset = (warpValue * warpScale) >> 10;
		else
			inset = ((heightFixed - warpValue) * warpScale) >> 10;

		uint32 fixedColumn = (uint32)horizontal * ((widthFixed - 2u * inset) / (uint32)MAX(_width - 1, 1)) + inset;
		row = (int32)(warpValue >> 10);
		column = (int32)(fixedColumn >> 10);

		if ((warpValue & 0x200) != 0)
			row++;

		if ((fixedColumn & 0x200) != 0)
			column++;

		if (_height <= row)
			row = _height - 1;

		if (_width <= column)
			column = _width - 1;
	} else {
		column = horizontal;
		row = vertical;
	}

	if (_projectionDirty)
		buildColumnMaps();

	uint32 columnValue = _columnMap[column];
	int32 rowValue = _rowMap[column];
	double sourceColumn = (double)(columnValue >> 10);
	if ((columnValue & 0x200) != 0)
		sourceColumn = sourceColumn + 1.0;

	sourceColumn = sourceColumn - (double)_centerOffset - _center + _horizontalScale;
	for (int i = 0; sourceColumn >= _horizontalScale && i < kMostWraps; i++)
		sourceColumn = sourceColumn - _horizontalScale;

	if (sourceColumn < 0.0) {
		for (int i = 0; i < kMostWraps; i++) {
			sourceColumn = sourceColumn + _horizontalScale;
			if (!(below(sourceColumn, 0.0) && sourceColumn == sourceColumn))
				break;
		}
	}

	if (sourceColumn >= _horizontalScale || sourceColumn < 0.0)
		sourceColumn = 0.0;

	int32 origin = (int32)((uint32)_halfWidth - (uint32)rowValue * (uint32)_verticalCenterOffset - (uint32)_sourceVerticalExtent);
	if (origin < 0)
		origin = 0;

	int32 sourceRow = (int32)((uint32)(origin & 0x3FF) + (uint32)row * (((uint32)rowValue * (uint32)_verticalStep) >> 10) + (uint32)origin);
	double rowResult = (double)(sourceRow >> 10);
	if ((sourceRow & 0x200) != 0)
		rowResult = rowResult + 1.0;

	x = (double)(_cache->tileHeight() * _cache->panoramaRows()) - sourceColumn;
	y = rowResult;
}

} // End of namespace QuickTimeVr
