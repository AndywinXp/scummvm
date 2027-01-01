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

#include "video/quicktime/vr/legacy_panorama.h"

#include "common/endian.h"
#include "common/keyboard.h"
#include "common/util.h"

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

// The host of the original reported the memory of the machine, capped to the 2 GiB of a 32-bit
// process.
const uint32 kLegacyReportedMemory = 0x7FFFFFFFu;

namespace {

// The unit of the angles of the file: 1/65536 of a degree.
const double kFixedUnit = 1.52587890625e-05;

const int32 kDefaultFieldOfView = 4259840;     // 65 degrees
const int32 kDefaultMaximumFieldOfView = 11796480; // 180 degrees

const uint32 kDefaultQuality = 768;
const uint32 kDragQuality = 256;
const uint32 kCoarseQuality = 0x300;
const uint32 kBestQuality = 1023;

// The resources of the cursors of the original.
const int32 kCursorArrow = 480;
const int32 kCursorHotSpot = 481;   // three for each kind of hot spot
const int32 kCursorZoom = 500;
const int32 kCursorDrag = 510;
const int32 kCursorDragOutside = 540;

// The kinds of hot spot that a node sample names.
const uint32 kTypeLink = MKTAG('l', 'i', 'n', 'k');
const uint32 kTypeNavigation = MKTAG('n', 'a', 'v', 'g');
const uint32 kTypeStill = MKTAG('s', 't', 'i', 'l');
const uint32 kTypeMisc = MKTAG('m', 'i', 's', 'c');
const uint32 kTypeAny = MKTAG('a', 'n', 'y', ' ');
const uint32 kTypeNotLink = MKTAG('!', 'l', 'n', 'k');
const uint32 kTypeUndefined = MKTAG('u', 'n', 'd', 'f');

inline double fixedToRadians(int32 value) {
	return legacyFixedToRadians(value);
}

inline int32 radiansToFixed(double radians) {
	return legacyRadiansToFixed(radians);
}

// The cursor of a kind of hot spot, counted from the first of the cursors of the hot spots: every
// kind has three, for the pointer over it, pressed on it and clicked on it.
inline int hotSpotCursorIndex(uint32 type, int state) {
	int kind = type == kTypeLink ? 0 : (type == kTypeNavigation ? 1 : (type == kTypeStill ? 2 : (type == kTypeMisc ? 3 : 4)));

	return kind * 3 + state;
}

inline int32 absolute(int32 value) {
	return value < 0 ? -value : value;
}

// A signed division of the original raises an error when the divisor is zero; an empty view answers
// zero.
inline int32 divideSafely(int32 dividend, int32 divisor) {
	return divisor == 0 || divisor == -1 ? 0 : dividend / divisor;
}

inline byte expandFive(uint32 value) {
	return (byte)((value << 3) | (value >> 2));
}

inline byte expandSix(uint32 value) {
	return (byte)((value << 2) | (value >> 4));
}

inline void storeColor(byte *destination, int bytesPerPixel, uint32 color) {
	switch (bytesPerPixel) {
	case 1:
		destination[0] = (byte)color;
		break;
	case 2:
		WRITE_UINT16(destination, (uint16)color);
		break;
	case 3:
#ifdef SCUMM_LITTLE_ENDIAN
		destination[0] = (byte)color;
		destination[1] = (byte)(color >> 8);
		destination[2] = (byte)(color >> 16);
#else
		destination[0] = (byte)(color >> 16);
		destination[1] = (byte)(color >> 8);
		destination[2] = (byte)color;
#endif
		break;
	default:
		WRITE_UINT32(destination, color);
		break;
	}
}

} // End of anonymous namespace

LegacyPanoramaPlayer::LegacyPanoramaPlayer(const PlayerOptions &options) : LegacyPlayerBase(options, "QTVRW32.QTC"), _output(kOutputBgr24),
		_layout(kLegacyLayout24), _redFirst(false), _rowAlignment(4), _horizontalShift(0), _lastHotSpotSample(-1), _hotSpotTileWidth(0),
		_hotSpotTileHeight(0), _initialized(false), _nodeLoaded(false), _currentNodeSample(0), _currentPan(0), _currentTilt(0),
		_currentFieldOfView(0), _renderQuality(0), _restoreQualityPending(false), _mouseTracking(false), _mouseInsideView(false),
		_pressState(kPressDrag), _mouseDownTime(0), _currentHotSpotId(0), _transitionEnabled(false), _transitionTime(0), _needsDraw(false) {
}

LegacyPanoramaPlayer *LegacyPanoramaPlayer::create(const PlayerOptions &options) {
	if (!options.source || !options.tiles || !options.host || !options.display)
		return nullptr;

	Common::ScopedPtr<LegacyPanoramaPlayer> player(new LegacyPanoramaPlayer(options));
	if (!player->setUp())
		return nullptr;

	return player.release();
}

// The picture is made in the layout of the display: 5-5-5 words for a display of 15 bits and for
// the 256 colours (which it then dithers), 5-6-5 words for 16 bits, three bytes for the true colour
// displays. A display of 1, 2 or 4 bits gets the picture of a true colour one, which the display
// reduces to its colours as it does for any bitmap.
bool LegacyPanoramaPlayer::chooseOutput() {
	const QuickTime::DisplayModel &display = *_options.display;

	switch (display.depth) {
	case 8:
		_output = kOutputPalette;
		_layout = kLegacyLayout555;
		_rowAlignment = 2;
		_tables.build(display.palette);
		return true;
	case 15:
		_output = kOutput555;
		_layout = kLegacyLayout555;
		_rowAlignment = 2;
		return true;
	case 16:
		_output = kOutput565;
		_layout = kLegacyLayout565;
		_rowAlignment = 2;
		return true;
	case 24:
		_output = kOutputRgb24;
		_layout = kLegacyLayout24;
		_redFirst = true;
		_rowAlignment = 2;
		return true;
	case 32:
		_output = kOutputBgr24;
		_layout = kLegacyLayout24;
		_redFirst = false;
		_rowAlignment = 4;
		return true;
	case 1:
	case 2:
	case 4:
		_output = kOutputDevice;
		_layout = kLegacyLayout24;
		_redFirst = false;
		_rowAlignment = 4;
		_converter.reset(new QuickTime::FrameConverter(display, _options.version));
		return true;
	default:
		return false;
	}
}

bool LegacyPanoramaPlayer::setUp() {
	_movie.reset(LegacyPanoramaMovie::open(*_options.source, _options.ini.vrResolution));
	if (!_movie || !chooseOutput())
		return false;

	_horizontalShift = 2 * (int)_movie->resolutionLevel();
	_viewRect = _options.viewRect.isEmpty() ? _movie->trackRect() : _options.viewRect;
	_mouse = Common::Point(0, 0);

	if (loadNodeAndSetView(1, nullptr, nullptr, nullptr) != 0)
		return false;

	setViewRect(_viewRect);
	resetViewQuality();
	_host->enteringNode(nodeId());
	return _renderer && _renderer->frame();
}

// Make the renderer and the cache of the tiles for the first node. The number of rows of tiles that
// stay in memory follows from the memory of the host; a panorama whose rows cannot all be kept
// limits how far the view can look away.
int LegacyPanoramaPlayer::configureRenderer() {
	_initialized = false;

	const LegacyPanoramaGeometry &geometry = _movie->geometry();
	LegacyLayout layout = _layout;
	Common::Rect trackRect = _movie->trackRect();
	int tileWidth = _movie->tileWidth();
	int tileHeight = _movie->tileHeight();

	// A picture that no display of the time could hold, or a grid that the cache cannot keep the
	// state of, is a damaged movie.
	const int kLargestSide = 4096;
	const int64 kLargestImage = 0x20000000;
	if (tileWidth <= 0 || tileHeight <= 0 || tileWidth > kLargestSide || tileHeight > kLargestSide || trackRect.isEmpty() ||
			trackRect.width() > kLargestSide || trackRect.height() > kLargestSide)
		return -108;

	int64 gridColumns = (int64)((geometry.imageWidth / (uint32)tileWidth) >> _horizontalShift);
	int64 gridRows = (int64)((geometry.imageHeight / (uint32)tileHeight) >> _horizontalShift);
	if (gridColumns <= 0 || gridRows <= 0 || gridColumns > kLargestSide || gridRows > kLargestSide ||
			!LegacyTileCache::gridFits((int)gridRows, (int)gridColumns) ||
			(int64)legacyBytesPerPixel(layout) * tileWidth * tileHeight * gridColumns * gridRows > kLargestImage)
		return -108;

	int columns = (int)gridColumns;
	int rows = (int)gridRows;

	_renderer.reset(new LegacyPanoramaRenderer(trackRect.width(), trackRect.height(), layout, _rowAlignment));

	int32 tileBytes = (int32)((uint32)legacyBytesPerPixel(layout) * (uint32)tileWidth * (uint32)tileHeight);
	int32 memory = (int32)kLegacyReportedMemory;
	if (tileBytes <= 0 || (int32)((uint32)tileBytes * (uint32)(rows + 1) * (uint32)columns) / 4 > memory)
		return -108;

	// A quarter of the memory may hold tiles.
	int cacheRows = (int16)(memory / 4 / tileBytes / columns);

	// Lower the number of rows until it is at most half of the rows and divides them, then raise it
	// until it is at least a quarter of them and divides them.
	for (;;) {
		if ((rows + 1) / 2 >= cacheRows) {
			if (cacheRows <= 0)
				break;

			if ((rows / cacheRows) * cacheRows == rows)
				break;
		}

		--cacheRows;
	}

	while (cacheRows <= 0 || (rows + 1) / 4 > cacheRows || (rows / cacheRows) * cacheRows != rows)
		++cacheRows;

	uint32 maxCacheRows = _options.ini.vrMaxCacheRows;
	if (maxCacheRows == 0xFFFFFFFFu)
		cacheRows = rows;
	else if ((int32)maxCacheRows > 0 && cacheRows > (int32)maxCacheRows)
		cacheRows = (int32)maxCacheRows;

	_cache.reset(new LegacyTileCache(*_options.tiles, _movie->imageTrack()->id, layout, _redFirst, tileWidth, tileHeight, cacheRows, columns));
	_cache->setGrid(rows, columns);
	_cache->reset();
	_renderer->setTileCache(_cache.get());
	_renderer->setGeometry(fixedToRadians(geometry.panStart), fixedToRadians(geometry.panEnd), fixedToRadians(geometry.upperTilt),
		fixedToRadians(geometry.lowerTilt), 1.0);

	// The limits of the field of view of the description are taken as they are, not as 16.16
	// numbers.
	if (geometry.minFieldOfView)
		_renderer->setMinimumFieldOfView((double)geometry.minFieldOfView);

	if (geometry.maxFieldOfView)
		_renderer->setMaximumFieldOfView((double)geometry.maxFieldOfView);

	_renderer->setViewRect(Common::Rect(trackRect.width(), trackRect.height()));
	_lastHotSpotSample = -1;

	if (_movie->hotSpotTrack()) {
		_hotSpotTileWidth = _movie->hotSpotTileWidth();
		_hotSpotTileHeight = _movie->hotSpotTileHeight();
		_hotSpotMask.resize(MAX(_hotSpotTileWidth * _hotSpotTileHeight, 0));
	}

	_initialized = true;
	return 0;
}

// Go to a node and put the view where it is asked to be, or where the node starts. The angles are
// 16.16 degrees; a null pointer takes the default of the node, and the pointers that are given
// receive the angle that was kept.
int LegacyPanoramaPlayer::loadNodeAndSetView(int32 nodeSample, int32 *pan, int32 *tilt, int32 *fieldOfView) {
	int32 requested = nodeSample;
	if (_movie->hasInfo() && !nodeSample)
		requested = _movie->defaultNodeId();

	int32 nodeSampleOffset = _movie->nodeId(requested);
	int configureResult = 0;

	if (!_currentNodeSample) {
		configureResult = configureRenderer();
		if (configureResult != 0)
			return configureResult;
	}

	_currentNodeSample = nodeSampleOffset;
	if (!_movie->readNodeSample(nodeSampleOffset, _sample))
		return -2008;

	const LegacyPanoramaGeometry &geometry = _movie->geometry();
	const LegacyNodeHeader &header = _sample.header;

	// The limits of the node sample, or those of the description when the sample has none.
	int32 maxPan = header.maxPan;
	int32 minPan;
	if (maxPan || header.minPan) {
		minPan = header.minPan;
	} else {
		maxPan = geometry.panEnd;
		minPan = geometry.panStart;
	}

	int32 maxTilt = header.maxTilt;
	int32 minTilt;
	if (maxTilt || header.minTilt) {
		minTilt = header.minTilt;
	} else {
		maxTilt = geometry.lowerTilt;
		minTilt = geometry.upperTilt;
	}

	int32 maxFieldOfView = header.maxFieldOfView;
	if (!maxFieldOfView)
		maxFieldOfView = kDefaultMaximumFieldOfView;

	_renderer->setViewLimits(fixedToRadians(minPan), fixedToRadians(maxPan), fixedToRadians(minTilt), fixedToRadians(maxTilt));
	_renderer->setMinimumFieldOfView(fixedToRadians(header.minFieldOfView));
	_renderer->setMaximumFieldOfView(fixedToRadians(maxFieldOfView));

	setPanAngle(pan ? *pan : header.defaultPan);
	_currentPan = radiansToFixed(_renderer->centerAngle());
	if (pan)
		*pan = _currentPan;

	setTiltAngle(tilt ? *tilt : header.defaultTilt);
	_currentTilt = radiansToFixed(_renderer->tilt());
	if (tilt)
		*tilt = _currentTilt;

	int32 field = fieldOfView ? *fieldOfView : header.defaultFieldOfView;
	if (field <= 0) {
		field = kDefaultFieldOfView;
		if (_movie->hasInfo())
			field = _movie->defaultZoom();
	}

	setFieldOfViewAngle(field);
	_currentFieldOfView = radiansToFixed(_renderer->fieldOfView());
	if (fieldOfView)
		*fieldOfView = _currentFieldOfView;

	// The tiles of the node follow those of the nodes before it.
	int tileRows = (int)((geometry.imageHeight / (uint32)_movie->tileHeight()) >> _horizontalShift);
	int tileColumns = (int)((geometry.imageWidth / (uint32)_movie->tileWidth()) >> _horizontalShift);
	_cache->setSampleBase(_movie->tileSampleBase(nodeSampleOffset, tileRows, tileColumns));
	_cache->reset();

	fillNodeData();
	return configureResult;
}

int LegacyPanoramaPlayer::ensureNodeLoaded() {
	int result = 0;
	if (!_nodeLoaded) {
		result = loadNodeAndSetView(_currentNodeSample, &_currentPan, &_currentTilt, &_currentFieldOfView);
		if (!result)
			_nodeLoaded = true;
	}

	return result;
}

void LegacyPanoramaPlayer::fillNodeData() {
	_nodeData = NodeData();
	_nodeData.entry.id = (uint32)_sample.header.nodeId;
	_nodeData.entry.type = kNodePanorama;
	_nodeData.name = _sample.stringAt(_sample.header.nameOffset);

	for (uint i = 0; i < _sample.hotSpots.size(); i++) {
		const LegacyHotSpotRecord &record = _sample.hotSpots[i];
		HotSpot hotSpot;
		hotSpot.id = record.id;
		hotSpot.type = record.type;
		hotSpot.name = _sample.stringAt(record.nameOffset);
		hotSpot.cursorIds[0] = record.cursorId;
		if (record.right >= record.left && record.bottom >= record.top)
			hotSpot.bounds = Common::Rect(record.left, record.top, record.right, record.bottom);

		hotSpot.flags = record.interactionFlags;

		int link = findLink((int16)record.targetNode);
		if (link >= 0) {
			const LegacyLinkRecord &target = _sample.links[link];
			hotSpot.link.nodeId = (uint32)target.targetNode;
			hotSpot.link.validMask = 7;
			hotSpot.link.pan = (float)fixedToRadians(target.pan);
			hotSpot.link.tilt = (float)fixedToRadians(target.tilt);
			hotSpot.link.fieldOfView = (float)fixedToRadians(target.fieldOfView);
		}

		hotSpot.bestPan = (float)fixedToRadians(record.pan);
		hotSpot.bestTilt = (float)fixedToRadians(record.tilt);
		hotSpot.bestFieldOfView = (float)fixedToRadians(record.fieldOfView);
		_nodeData.hotSpots.push_back(hotSpot);
	}
}

void LegacyPanoramaPlayer::setPanAngle(int32 pan) {
	_renderer->setCenterAngle(fixedToRadians(pan));
}

void LegacyPanoramaPlayer::setTiltAngle(int32 tilt) {
	_renderer->setTilt(fixedToRadians(tilt));
}

void LegacyPanoramaPlayer::setFieldOfViewAngle(int32 fieldOfView) {
	_renderer->applyFieldOfView(fixedToRadians(fieldOfView));
}

void LegacyPanoramaPlayer::readViewAngles() {
	_currentPan = radiansToFixed(_renderer->centerAngle());
	_currentTilt = radiansToFixed(_renderer->tilt());
	_currentFieldOfView = radiansToFixed(_renderer->fieldOfView());
}

void LegacyPanoramaPlayer::setViewRect(const Common::Rect &rect) {
	if (rect.width() <= 0 || rect.height() <= 0)
		return;

	_viewRect = rect;
	if (_renderer) {
		_renderer->setDimensions(rect.width(), rect.height());
		_renderer->setViewRect(Common::Rect(rect.width(), rect.height()));
	}
}

// Make the picture of the view again: the node is loaded again when the view was put somewhere
// before the size was known.
void LegacyPanoramaPlayer::updateRenderer() {
	if (!_renderer)
		return;

	if (ensureNodeLoaded() != 0)
		return;

	_renderer->prepareForFrame();
	_renderer->renderFrame();
	readViewAngles();
	_needsDraw = true;
	_host->viewChanged();
}

void LegacyPanoramaPlayer::setRenderQuality(uint32 quality) {
	if (_renderer)
		_renderer->setQuality(quality ? quality : kBestQuality);
}

void LegacyPanoramaPlayer::resetViewQuality() {
	setRenderQuality(kDefaultQuality);
	updateRenderer();
	_restoreQualityPending = false;
}

// Turn the view by a step that is the square of the amount, a number of 16.16, keeping its sign:
// the pan and the tilt are moved by a part of what the view shows.
void LegacyPanoramaPlayer::nudgeView(int32 horizontalAmount, int32 verticalAmount) {
	if (!_renderer || ensureNodeLoaded() != 0)
		return;

	double horizontal = (double)horizontalAmount * kFixedUnit;
	double vertical = (double)verticalAmount * kFixedUnit;
	double horizontalSquare = horizontal * horizontal;
	if (horizontal < 0.0)
		horizontalSquare = -horizontalSquare;

	double verticalSquare = vertical * vertical;
	if (vertical < 0.0)
		verticalSquare = -verticalSquare;

	if (horizontalSquare != 0.0)
		_renderer->setCenterAngle(_renderer->centerAngle() - _renderer->projectedHorizontalSpan() * horizontalSquare * 0.4);

	if (verticalSquare != 0.0)
		_renderer->setTilt(_renderer->fieldOfView() * 0.5 * verticalSquare * 0.4 + _renderer->tilt());

	readViewAngles();
}

void LegacyPanoramaPlayer::dragView(int32 zoomAmount) {
	if (!_renderer || ensureNodeLoaded() != 0)
		return;

	double delta = (double)zoomAmount * 1.5978966267903646e-06;
	if (delta != 0.0) {
		_renderer->applyFieldOfView(_renderer->fieldOfView() + delta);
		setPanAngle(_currentPan);
		setTiltAngle(_currentTilt);
	}
}

void LegacyPanoramaPlayer::applyPanTiltView(uint32 quality, int32 horizontalAmount, int32 verticalAmount) {
	nudgeView(horizontalAmount, verticalAmount);
	setRenderQuality(quality);

	// The picture is made again without the preparation that a full update does.
	_renderer->renderFrame();
	_needsDraw = true;
	_host->viewChanged();
}

void LegacyPanoramaPlayer::applyZoomView(uint32 quality, int32 zoomAmount) {
	dragView(zoomAmount);
	setRenderQuality(quality);
	updateRenderer();
}

// The hot spot of an id, by type: any finds the first with the id and answers its type, a type that
// is not a link finds the first that is not one, any other type finds the hot spot of exactly that
// type.
int LegacyPanoramaPlayer::findHotSpot(int16 hotSpotId, uint32 &type, int start) const {
	uint32 wanted = type;
	for (uint i = (uint)MAX(start, 0); i < _sample.hotSpots.size(); i++) {
		const LegacyHotSpotRecord &record = _sample.hotSpots[i];
		if (record.id != (uint16)hotSpotId)
			continue;

		if (wanted == kTypeAny) {
			type = record.type;
			return (int)i;
		}

		if (wanted == kTypeNotLink) {
			if (record.type != kTypeLink) {
				type = record.type;
				return (int)i;
			}

			continue;
		}

		if (record.type == wanted)
			return (int)i;
	}

	type = kTypeUndefined;
	return -1;
}

int LegacyPanoramaPlayer::findLink(int16 targetId) const {
	if (!targetId)
		return -1;

	for (uint i = 0; i < _sample.links.size(); i++) {
		if ((int16)_sample.links[i].id == targetId)
			return (int)i;
	}

	return -1;
}

// Follow the link of a hot spot: the view goes to the node that the link names, to the view that it
// gives, with the field of view that it has now when the link has none.
int LegacyPanoramaPlayer::followLink(int hotSpotIndex) {
	if (!_initialized || hotSpotIndex < 0 || hotSpotIndex >= (int)_sample.hotSpots.size())
		return -1;

	int link = findLink((int16)_sample.hotSpots[hotSpotIndex].targetNode);
	if (link < 0)
		return -1;

	const LegacyLinkRecord &record = _sample.links[link];
	int32 pan = record.pan;
	int32 tilt = record.tilt;
	int32 fieldOfView = record.fieldOfView;
	if (!fieldOfView)
		fieldOfView = _currentFieldOfView;

	loadNodeAndSetView(record.targetNode, &pan, &tilt, &fieldOfView);
	return 0;
}

// The hot spot picture is stored like the panorama: tiles of the rows around the pan, a row of a
// tile being a column of the view. The id of a point is read from the tile that holds it.
void LegacyPanoramaPlayer::hitTestHotSpot(const Common::Point &point, uint16 &hotSpotId) {
	hotSpotId = 0;

	const LegacyPanoramaGeometry &geometry = _movie->geometry();
	if (!_renderer || _hotSpotMask.empty() || !geometry.hotSpotTileRows || !geometry.hotSpotTileColumns)
		return;

	if (!geometry.imageHeight || !geometry.imageWidth)
		return;

	double x, y;
	_renderer->viewPointToPanorama(Common::Point(point.x - _viewRect.left, point.y - _viewRect.top), x, y);
	x = (double)(geometry.hotSpotImageWidth) / (double)(geometry.imageHeight >> _horizontalShift) * x;
	y = (double)(geometry.hotSpotImageHeight) / (double)(geometry.imageWidth >> _horizontalShift) * y;

	int tileColumns = geometry.hotSpotTileColumns;
	int tileRows = geometry.hotSpotTileRows;
	int32 columnWidth = (int32)(geometry.hotSpotImageWidth / (uint32)tileColumns);
	int32 rowHeight = (int32)(geometry.hotSpotImageHeight / (uint32)tileRows);
	if (!columnWidth || !rowHeight)
		return;

	int shiftedRows = tileRows;
	int shiftedColumns = tileColumns;
	int32 tileColumn = ftol32(x / (double)columnWidth);
	int32 tileRow = ftol32(y / (double)rowHeight);
	int32 tileIndex = tileRow % shiftedRows + (tileColumn % shiftedColumns) * shiftedRows;
	int32 columnInTile = ftol32(x) % columnWidth;
	int32 rowInTile = ftol32(y) % rowHeight;
	int64 firstSample = (int64)(_movie->nodeSampleNumber(_currentNodeSample) - 1) * tileRows * tileColumns;
	if (firstSample + tileIndex + 1 > 0x7FFFFFFF)
		return;

	int32 sample = (int32)(firstSample + tileIndex + 1);

	if (_lastHotSpotSample != sample) {
		Graphics::ManagedSurface picture;
		Graphics::PixelFormat indices = Graphics::PixelFormat::createFormatCLUT8();
		if (sample < 1 || !_options.tiles->decodeTile(_movie->hotSpotTrack()->id, (uint32)(sample - 1), indices, picture) || picture.empty()) {
			_lastHotSpotSample = -1;
			return;
		}

		for (int row = 0; row < _hotSpotTileHeight; row++) {
			for (int column = 0; column < _hotSpotTileWidth; column++) {
				byte value = 0;
				if (row < picture.h && column < picture.w)
					value = *((const byte *)picture.getBasePtr(column, row));

				_hotSpotMask[row * _hotSpotTileWidth + column] = value;
			}
		}

		_lastHotSpotSample = sample;
	}

	int32 index = rowInTile + _hotSpotTileWidth * columnInTile;
	if (index >= 0 && index < (int32)_hotSpotMask.size())
		hotSpotId = _hotSpotMask[index];
}

uint LegacyPanoramaPlayer::nodeCount() const {
	return _movie->hasInfo() ? _movie->referenceCount() : 1;
}

uint32 LegacyPanoramaPlayer::nodeIdAt(uint index) const {
	if (!_movie->hasInfo())
		return index == 0 ? 1 : 0;

	return index < _movie->referenceCount() ? (uint32)_movie->reference(index).id : 0;
}

QuickTime::OSType LegacyPanoramaPlayer::nodeType(uint32 id) const {
	if (id == 0 || (int32)id != _movie->nodeId((int32)id))
		return 0;

	return kNodePanorama;
}

int32 LegacyPanoramaPlayer::goToNode(uint32 id, uint32 validMask, const ViewState *view) {
	if (id == kNodeIdBack)
		return kErrNodeNotFound;

	int32 target = (int32)id;
	if (id == kNodeIdCurrent)
		target = _currentNodeSample;
	else if (id == kNodeIdDefault)
		target = 0;

	int32 targetId = target ? _movie->nodeId(target) : _movie->nodeId(_movie->hasInfo() ? _movie->defaultNodeId() : 1);
	if (target && targetId != target)
		return kErrNodeNotFound;

	if (!_host->leavingNode(nodeId(), (uint32)targetId))
		return kErrUserCanceled;

	int32 pan = view ? radiansToFixed((double)view->pan) : 0;
	int32 tilt = view ? radiansToFixed((double)view->tilt) : 0;
	int32 fieldOfView = view ? radiansToFixed((double)view->fieldOfView) : 0;

	if (loadNodeAndSetView(target, (validMask & 1) ? &pan : nullptr, (validMask & 2) ? &tilt : nullptr, (validMask & 4) ? &fieldOfView : nullptr) != 0)
		return kErrBadNodeData;

	updateRenderer();
	_host->enteringNode(nodeId());
	return kErrNone;
}

int32 LegacyPanoramaPlayer::showDefaultView() {
	if (loadNodeAndSetView(_currentNodeSample, nullptr, nullptr, nullptr) != 0)
		return kErrBadNodeData;

	updateRenderer();
	return kErrNone;
}

int32 LegacyPanoramaPlayer::setPan(float pan) {
	setPanAngle(fixedAngle(pan));
	readViewAngles();
	return kErrNone;
}

int32 LegacyPanoramaPlayer::setTilt(float tilt) {
	setTiltAngle(fixedAngle(tilt));
	readViewAngles();
	return kErrNone;
}

int32 LegacyPanoramaPlayer::setFieldOfView(float fieldOfView) {
	setFieldOfViewAngle(fixedAngle(fieldOfView));
	readViewAngles();
	return kErrNone;
}

int32 LegacyPanoramaPlayer::getLimits(ViewKind kind, float &minimum, float &maximum) const {
	double minPan, maxPan, maxTilt, minTilt;
	_renderer->effectiveLimits(minPan, maxPan, maxTilt, minTilt);

	switch (kind) {
	case kViewPan:
		minimum = hostAngle(radiansToFixed(minPan));
		maximum = hostAngle(radiansToFixed(maxPan));
		return kErrNone;
	case kViewTilt:
		minimum = hostAngle(radiansToFixed(minTilt));
		maximum = hostAngle(radiansToFixed(maxTilt));
		return kErrNone;
	case kViewFieldOfView:
		minimum = hostAngle(radiansToFixed(_renderer->minimumFieldOfView() * 2.0));
		maximum = hostAngle(radiansToFixed(_renderer->maximumFieldOfView() * 2.0));
		return kErrNone;
	default:
		return kErrUnimplemented;
	}
}

// The view is always kept inside the limits that it has now.
int32 LegacyPanoramaPlayer::getConstraints(ViewKind kind, float &minimum, float &maximum) const {
	return getLimits(kind, minimum, maximum);
}

// A nudge is a press of the arrow key of its direction.
int32 LegacyPanoramaPlayer::nudge(int direction) {
	int normalized = ((direction % 360) + 360) % 360;
	int key;
	if (normalized < 45 || normalized >= 315)
		key = Common::KEYCODE_RIGHT;
	else if (normalized < 135)
		key = Common::KEYCODE_UP;
	else if (normalized < 225)
		key = Common::KEYCODE_LEFT;
	else
		key = Common::KEYCODE_DOWN;

	return handleArrowKey(key) ? kErrNone : kErrUnimplemented;
}

bool LegacyPanoramaPlayer::pointToAngles(const Common::Point &point, float &pan, float &tilt) const {
	if (!_renderer)
		return false;

	double x, y;
	_renderer->viewPointToPanorama(Common::Point(point.x - _viewRect.left, point.y - _viewRect.top), x, y);

	// The pan is worked out as the original did, with a mixture of radians and degrees.
	int32 panAngle = ftol32((6.2831852 - x / _renderer->horizontalScale() * 360.0) * 65536.0);
	double upper = _renderer->upperTiltLimit();
	double span = upper - _renderer->lowerTiltLimit();
	int32 tiltAngle = legacyRadiansToFixed(upper - span / _renderer->verticalScale() * y);

	pan = hostAngle(panAngle);
	tilt = hostAngle(tiltAngle);
	return true;
}

uint32 LegacyPanoramaPlayer::hotSpotAt(const Common::Point &point) {
	uint16 id;
	hitTestHotSpot(point, id);
	return id == 255 ? 0 : id;
}

QuickTime::OSType LegacyPanoramaPlayer::hotSpotType(uint32 id) const {
	uint32 type = kTypeAny;
	if (findHotSpot((int16)id, type) < 0)
		return 0;

	return type;
}

// Do what a click on a hot spot does: a link takes the view to the node that it names. The picture
// is made again at the quality that the caller asks for.
bool LegacyPanoramaPlayer::activateHotSpot(int hotSpotIndex, bool resetQuality) {
	uint32 from = nodeId();
	int link = findLink((int16)_sample.hotSpots[hotSpotIndex].targetNode);
	if (link >= 0 && !_host->leavingNode(from, (uint32)_sample.links[link].targetNode))
		return false;

	followLink(hotSpotIndex);
	if (resetQuality)
		resetViewQuality();
	else
		updateRenderer();

	_host->enteringNode(nodeId());
	return true;
}

int32 LegacyPanoramaPlayer::triggerHotSpot(uint32 id) {
	uint32 type = kTypeLink;
	int index = findHotSpot((int16)id, type);
	if (index < 0)
		return kErrBadHotSpot;

	return activateHotSpot(index, false) ? kErrNone : kErrUserCanceled;
}

int32 LegacyPanoramaPlayer::update(ImagingMode mode) {
	uint32 quality = mode == kImagingMotion ? kDragQuality : (_renderQuality ? _renderQuality : kDefaultQuality);
	setRenderQuality(quality);

	if (_transitionEnabled && _transitionTime > 0)
		startTransition();
	else
		updateRenderer();

	return kErrNone;
}

int32 LegacyPanoramaPlayer::enableTransition(bool enable) {
	_transitionEnabled = enable;
	return kErrNone;
}

int32 LegacyPanoramaPlayer::setTransitionProperty(uint32 property, int32 value) {
	if (property != kTransitionSpeed)
		return kErrUnimplemented;

	_transitionTime = value;
	return kErrNone;
}

// A redraw with a time turns the view from where it was to where it is in as many pictures as the
// turn needs; they are drawn one at every idle, so that the host shows each of them.
void LegacyPanoramaPlayer::startTransition() {
	if (!_renderer || ensureNodeLoaded() != 0)
		return;

	// A time that rounds to no whole second has no step to count the pictures by: the view is drawn once.
	const double seconds = (double)((_transitionTime + 0x8000) >> 16);
	if (seconds < 1.0) {
		updateRenderer();
		return;
	}

	const int frames = _renderer->transitionFrameCount(seconds * 0.0025);

	_renderer->beginTransition(frames);
	stepTransition();
}

void LegacyPanoramaPlayer::stepTransition() {
	_renderer->stepTransition();
	readViewAngles();
	_needsDraw = true;
	_host->viewChanged();
}

int32 LegacyPanoramaPlayer::setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) {
	switch (property) {
	case kPropertyQuality:
		_renderQuality = (uint32)value;
		setRenderQuality(value ? (uint32)value : kDefaultQuality);
		return kErrNone;
	case kPropertyCorrection:
		if (value < 0 || value > 2)
			return kErrBadProperty;

		_renderer->setWarpMode(value);
		return kErrNone;
	default:
		return kErrUnimplemented;
	}
}

bool LegacyPanoramaPlayer::draw(Graphics::ManagedSurface &target) {
	if (!_renderer || !_renderer->frame())
		return false;

	const byte *frame = _renderer->frame();
	int rowBytes = _renderer->frameRowBytes();
	int width = _renderer->width();
	int height = _renderer->height();

	// The reduction to the colours of the display is made on the whole picture afterwards
	Graphics::ManagedSurface *canvas = &target;
	if (_output == kOutputDevice) {
		if (_canvas.w != target.w || _canvas.h != target.h)
			_canvas.create(target.w, target.h, QuickTime::DisplayModel::truecolor32().frameFormat());

		canvas = &_canvas;
	}

	const Graphics::PixelFormat &format = canvas->format;
	int bytesPerPixel = format.bytesPerPixel;

	for (int y = 0; y < height; y++) {
		int targetY = _viewRect.top + y;
		if (targetY < 0 || targetY >= canvas->h)
			continue;

		const byte *source = frame + y * rowBytes;
		for (int x = 0; x < width; x++) {
			int targetX = _viewRect.left + x;
			if (targetX < 0 || targetX >= canvas->w)
				continue;

			byte *destination = (byte *)canvas->getBasePtr(targetX, targetY);
			byte red, green, blue;

			switch (_output) {
			case kOutputPalette: {
				uint16 word = READ_LE_UINT16(source + 2 * x);
				byte index = _tables.index(y, x, word);
				if (bytesPerPixel == 1) {
					destination[0] = index;
					continue;
				}

				const byte *color = _options.display->palette + index * 3;
				red = color[0];
				green = color[1];
				blue = color[2];
				break;
			}
			case kOutput555: {
				uint16 word = READ_LE_UINT16(source + 2 * x);
				if (format.bytesPerPixel == 2 && format.rBits() == 5 && format.gBits() == 5 && format.rShift == 10) {
					WRITE_UINT16(destination, word);
					continue;
				}

				red = expandFive((word >> 10) & 31);
				green = expandFive((word >> 5) & 31);
				blue = expandFive(word & 31);
				break;
			}
			case kOutput565: {
				uint16 word = READ_LE_UINT16(source + 2 * x);
				if (format.bytesPerPixel == 2 && format.gBits() == 6 && format.rShift == 11) {
					WRITE_UINT16(destination, word);
					continue;
				}

				red = expandFive((word >> 11) & 31);
				green = expandSix((word >> 5) & 63);
				blue = expandFive(word & 31);
				break;
			}
			case kOutputRgb24:
				red = source[3 * x];
				green = source[3 * x + 1];
				blue = source[3 * x + 2];
				break;
			default:
				blue = source[3 * x];
				green = source[3 * x + 1];
				red = source[3 * x + 2];
				break;
			}

			storeColor(destination, bytesPerPixel, format.RGBToColor(red, green, blue));
		}
	}

	if (_output == kOutputDevice) {
		const int top = MAX(0, (int)_viewRect.top);
		const int bottom = MIN((int)target.h, (int)_viewRect.top + height);
		if (top < bottom)
			_converter->convert(_canvas.rawSurface(), (const byte *)nullptr, *target.surfacePtr(), top, bottom);
	}

	_needsDraw = false;
	return true;
}

LegacyPanoramaPlayer::HotSpotPress LegacyPanoramaPlayer::pressAt(const Common::Point &point) {
	HotSpotPress press;
	uint16 id = 0;
	hitTestHotSpot(point, id);
	press.hotSpotId = (int16)id;

	if (id != 0 && id != 0xFF) {
		uint32 type = kTypeLink;
		int index = findHotSpot((int16)id, type);
		if (index < 0) {
			type = kTypeNotLink;
			index = findHotSpot((int16)id, type);
			if (index < 0) {
				press.type = kTypeUndefined;
				press.hotSpotIndex = 0;
				press.cursorId = 0;
				press.flags = 0;
				return press;
			}
		}

		press.type = type;
		press.hotSpotIndex = (int16)index;
		press.cursorId = (int16)_sample.hotSpots[index].cursorId;
		press.flags = (int16)_sample.hotSpots[index].interactionFlags;
	}

	return press;
}

bool LegacyPanoramaPlayer::handleMouseNavigation(MouseMessage message, const Common::Point &point) {
	bool modifierHeld = controlHeld() || shiftHeld();
	if (modifierHeld)
		return true;

	int32 viewWidth = (int16)(_viewRect.right - _viewRect.left);
	int32 viewHeight = (int16)(_viewRect.bottom - _viewRect.top);
	int16 widthLimit = (int16)(3 * viewWidth / 4);
	int16 heightLimit = (int16)(3 * viewHeight / 4);
	bool trackOnly = false;
	bool clickCompleted = false;
	HotSpotPress press;
	Common::Point current = point;
	uint32 capabilities = 0;

	if (_pressState == kPressOnHotSpot) {
		// The press is waiting to turn into a click: a move of the pointer, or half a second, turns
		// it into a drag.
		if (absolute(_mouseDown.x - point.x) > 2 || absolute(_mouseDown.y - point.y) > 2) {
			_pressState = kPressDrag;
		} else if (message != kMouseUp) {
			if (milliseconds() - _mouseDownTime < 500)
				return true;

			_pressState = kPressDrag;
		} else {
			_pressState = kPressClicked;
		}

		press = _press;
	} else {
		if (message == kMouseUp && _pressState != kPressClicked) {
			_mouseInsideView = false;
			return true;
		}

		if (message == kMouseIdle) {
			trackOnly = true;
		} else {
			_mouseDown = point;
			if (_viewRect.contains(point)) {
				if (message != kMouseDown) {
					_pressState = kPressDrag;
				} else {
					press = pressAt(point);
					_pressState = kPressDrag;

					// A press that is not on a hot spot is the start of a drag.
					if (press.hotSpotIndex != -1) {
						if (press.cursorId == 0) {
							setCursor(kCursorHotSpot + hotSpotCursorIndex(press.type, 1));
						} else {
							setCursor(press.cursorId);
						}

						_pressState = kPressOnHotSpot;
						_mouseDownTime = milliseconds();
					}
				}
			}

			if (_pressState == kPressOnHotSpot) {
				_press = press;
				return true;
			}
		}
	}

	if (!trackOnly && _pressState == kPressClicked) {
		// The click is done: a link takes the view to its node, and the cursor shows what kind of
		// hot spot it was.
		if (press.cursorId == 0)
			setCursor(kCursorHotSpot + hotSpotCursorIndex(press.type, 2));
		else
			setCursor(press.flags);

		if (press.type == kTypeLink)
			activateHotSpot(press.hotSpotIndex, true);

		clickCompleted = true;
	}

	if (!trackOnly && !clickCompleted) {
		current = _pressState == kPressModifier ? point : _mouse;
		if (!_mouseInsideView && (_pressState == kPressDrag || _pressState == kPressModifier))
			_mouseInsideView = true;
	}

	if (!clickCompleted && _mouseTracking) {
		capabilities = _renderer->clampFlags();

		if (_pressState == kPressDrag) {
			int16 dx = (int16)(current.x - _mouseDown.x);
			int16 dy = (int16)(_mouseDown.y - current.y);
			uint32 quality = _renderQuality ? _renderQuality : kDragQuality;
			int32 horizontalAmount, verticalAmount;
			uint32 horizontalBlocked, verticalBlocked;

			if (dx > 4) {
				if (dx < 16)
					dx = 16;
				else if (widthLimit < dx)
					dx = widthLimit;

				horizontalAmount = divideSafely((int32)((uint32)(int32)dx << 17), viewWidth);
				horizontalBlocked = capabilities & kClampPanLow;
			} else if (dx >= -4) {
				horizontalBlocked = 0;
				horizontalAmount = 0;
			} else {
				if (dx > -16)
					dx = -16;
				else if (-(int32)widthLimit > dx)
					dx = (int16)-widthLimit;

				horizontalAmount = divideSafely((int32)((uint32)(int32)dx << 17), viewWidth);
				horizontalBlocked = capabilities & kClampPanHigh;
			}

			if (dy > 4) {
				if (dy < 16)
					dy = 16;
				else if (heightLimit < dy)
					dy = heightLimit;

				verticalAmount = divideSafely((int32)((uint32)(int32)dy << 17), viewHeight);
				verticalBlocked = capabilities & kClampTiltHigh;
			} else if (dy >= -4) {
				verticalBlocked = 0;
				verticalAmount = 0;
			} else {
				if (dy > -16)
					dy = -16;
				else if (-(int32)heightLimit > dy)
					dy = (int16)-heightLimit;

				verticalAmount = divideSafely((int32)((uint32)(int32)dy << 17), viewHeight);
				verticalBlocked = capabilities & kClampTiltLow;
			}

			// The cursor shows the direction of the drag and whether the view has reached its limit
			// there.
			int16 direction = 0;
			if (dx != 0) {
				int32 ratio = absolute(divideSafely((int32)dy * 10, dx));
				if (ratio < 24) {
					direction = 3;
					if (dx <= 0)
						direction = 1;

					if (horizontalBlocked != 0)
						++direction;
				}
			}

			if (dy != 0) {
				int32 ratio = absolute(divideSafely((int32)dx * 10, dy));
				if (ratio < 24) {
					direction = (int16)(direction + direction);
					if (dy < 0)
						direction = (int16)(direction + 5);
					else
						direction = (int16)(direction + 15);

					if (verticalBlocked != 0)
						++direction;
				}
			}

			if (_viewRect.contains(_mouse))
				setCursor(kCursorDrag + direction);
			else if (direction == 0)
				setNoCursor();
			else
				setCursor(kCursorDragOutside + direction);

			if (direction != 0) {
				applyPanTiltView(quality, horizontalAmount, verticalAmount);
				if (_renderQuality == 0)
					setRenderQuality(kCoarseQuality);

				_restoreQualityPending = _renderQuality == 0;
			}
		}

		if (modifierHeld)
			_pressState = kPressModifier;
		else if (_pressState == kPressModifier)
			_pressState = kPressDrag;
	}

	if (_mouseTracking)
		return true;

	if (!modifierHeld)
		_mouseInsideView = false;

	return true;
}

void LegacyPanoramaPlayer::changeHotSpot(uint16 hotSpotId) {
	if (hotSpotId < 0xFF && (uint16)_currentHotSpotId != hotSpotId) {
		uint16 previous = (uint16)_currentHotSpotId;
		_currentHotSpotId = hotSpotId;

		if (previous != 0)
			_host->mouseOverHotSpot(previous, kHotSpotLeave);

		if (hotSpotId != 0) {
			_host->mouseOverHotSpot(hotSpotId, kHotSpotEnter);
			uint32 type = kTypeAny;
			int index = findHotSpot((int16)hotSpotId, type);
			_host->statusText(index >= 0 ? _sample.stringAt(_sample.hotSpots[index].nameOffset) : Common::String());
		} else {
			_host->statusText(Common::String());
		}
	}
}

// What the player does between two events. A button that is held drags the view by one step; with
// no button the pointer over a hot spot picks the cursor; a modifier key held with the pointer over
// the view zooms.
void LegacyPanoramaPlayer::serviceIdle() {
	bool modifiers = controlHeld() || shiftHeld();

	if (_mouseTracking && !modifiers) {
		handleMouseNavigation(kMouseIdle, _mouse);
		return;
	}

	bool pointVisible = _viewRect.contains(_mouse);

	if (!modifiers) {
		if (pointVisible) {
			uint16 hotSpotId = 0;
			hitTestHotSpot(_mouse, hotSpotId);
			changeHotSpot(hotSpotId);

			int32 cursor = kCursorArrow;
			if (hotSpotId != 0 && hotSpotId != 255) {
				uint32 type = kTypeLink;
				int index = findHotSpot((int16)hotSpotId, type);
				int32 cursorId = 0;

				// The number that the pointer cursor is looked up with is the one that the hot spot
				// keeps in its name field.
				if (index >= 0) {
					cursorId = (int16)_sample.hotSpots[index].nameId;
					if (cursorId == 0)
						cursor = kCursorHotSpot;
				} else {
					type = kTypeNotLink;
					index = findHotSpot((int16)hotSpotId, type);
					if (index >= 0)
						cursorId = (int16)_sample.hotSpots[index].nameId;

					if (cursorId == 0) {
						int offset = 12;
						if (index >= 0 && (type == kTypeNavigation || type == kTypeStill))
							offset = 3;
						else if (index >= 0 && type == kTypeMisc)
							offset = 9;

						cursor = kCursorHotSpot + offset;
					}
				}

				if (cursorId != 0)
					cursor = cursorId;
			}

			setCursor(cursor);
		}

		_mouseInsideView = false;
		if (_restoreQualityPending)
			resetViewQuality();

		return;
	}

	if (!pointVisible)
		return;

	uint32 quality = _renderQuality ? _renderQuality : kDragQuality;
	_mouseInsideView = true;
	uint32 capabilities = _renderer->clampFlags();
	int32 amount;

	if (shiftHeld() || !controlHeld()) {
		if (controlHeld() || !shiftHeld()) {
			setCursor(kCursorZoom + 2);
			return;
		}

		if ((capabilities & kClampFieldMin) != 0) {
			setCursor(kCursorZoom + 3);
			amount = 0;
		} else {
			setCursor(kCursorZoom);
			amount = (int32)0xFFFF8000;
		}
	} else {
		if ((capabilities & kClampFieldMax) != 0) {
			setCursor(kCursorZoom + 4);
			amount = 0;
		} else {
			setCursor(kCursorZoom + 1);
			amount = 0x8000;
		}
	}

	applyZoomView(quality, amount);
	if (!_renderQuality)
		setRenderQuality(kCoarseQuality);

	_restoreQualityPending = _renderQuality == 0;
}

// An arrow key turns the view by a step, at the best quality, unless the view is at its limit that
// way.
bool LegacyPanoramaPlayer::handleArrowKey(int keycode) {
	uint32 capabilities = _renderer->clampFlags();
	int32 horizontal = 0;
	int32 vertical = 0;
	bool taken = false;

	switch (keycode) {
	case Common::KEYCODE_LEFT:
		if ((capabilities & kClampPanHigh) == 0)
			horizontal = -32768;

		taken = true;
		break;
	case Common::KEYCODE_UP:
		if ((capabilities & kClampTiltHigh) == 0)
			vertical = 0x8000;

		taken = true;
		break;
	case Common::KEYCODE_RIGHT:
		if ((capabilities & kClampPanLow) == 0)
			horizontal = 0x8000;

		taken = true;
		break;
	case Common::KEYCODE_DOWN:
		if ((capabilities & kClampTiltLow) == 0)
			vertical = -32768;

		taken = true;
		break;
	default:
		break;
	}

	if (horizontal || vertical)
		applyPanTiltView(0, horizontal, vertical);

	return taken;
}

bool LegacyPanoramaPlayer::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;
		return _mouseTracking || _viewRect.contains(event.mouse);

	case Common::EVENT_LBUTTONDOWN:
	case Common::EVENT_LBUTTONUP: {
		MouseMessage message = event.type == Common::EVENT_LBUTTONDOWN ? kMouseDown : kMouseUp;
		bool taken = false;

		if (message == kMouseDown && !_viewRect.contains(event.mouse) && !_mouseTracking)
			return false;

		if (_mouseTracking) {
			_mouseTracking = false;
			taken = true;
			handleMouseNavigation(message, event.mouse);
		}

		if (message != kMouseUp) {
			_mouseTracking = true;
			taken = true;
			handleMouseNavigation(message, event.mouse);
		}

		return taken;
	}

	case Common::EVENT_KEYDOWN:
		if (!_keysEnabled)
			return false;

		return handleArrowKey(event.kbd.keycode);

	default:
		return false;
	}
}

void LegacyPanoramaPlayer::idle() {
	if (_renderer && _renderer->transitionRunning()) {
		stepTransition();
		return;
	}

	serviceIdle();
}

} // End of namespace QuickTimeVr
