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

// The hit test and the packet work in doubles that are stored as floats, as the original did.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/vr/panorama.h"

#include "common/util.h"

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

// How the images of a set lie in the canvas that the warp of the release reads.
PanoramaTiles tilesOf(const TileSetInfo &set, QuickTime::CanvasLayout layout) {
	PanoramaTiles tiles;

	if (layout == QuickTime::kCanvasRotated) {
		tiles.rotated = true;
		tiles.tileWidth = set.tileWidth;
		tiles.tileHeight = set.tileHeight;
		tiles.tileRows = set.tilesAcross;
		tiles.tileColumns = set.tilesDown;
	} else if (set.verticalLayout) {
		// A file that is stored turned: the canvas turns every tile back, so the width of a tile is
		// the height that the file gives.
		tiles.rotated = false;
		tiles.tileWidth = set.tileHeight;
		tiles.tileHeight = set.tileWidth;
		tiles.tileRows = set.tilesDown;
		tiles.tileColumns = set.tilesAcross;
	} else {
		tiles.rotated = false;
		tiles.tileWidth = set.tileWidth;
		tiles.tileHeight = set.tileHeight;
		tiles.tileRows = set.tilesAcross;
		tiles.tileColumns = set.tilesDown;
	}

	tiles.canvasRows = tiles.tileRows;
	tiles.canvasColumns = tiles.tileColumns;
	return tiles;
}

bool hasGeometry(const TileSetInfo &set) {
	return set.tileWidth != 0 && set.tileHeight != 0 && set.tilesAcross != 0 && set.tilesDown != 0;
}

int slotOf(ImagingMode mode) {
	return mode == kImagingMotion ? 1 : 0;
}

const float kSmallestFieldOfView = 0.017453292f;

} // End of anonymous namespace

PanoramaView::PanoramaView(QuickTime::Version version, const NodeData &node)
	: _version(version), _sample(node.panorama), _width(0), _height(0), _ready(false), _dirty(false), _hotDirty(true), _pendingMask(0), _quality(0) {
	// The two imaging modes start with the values that the controller of the original gave them.
	_imaging[0].correction = kCorrectionFull;
	_imaging[0].quality = 768;
	_imaging[0].directDraw = 3;
	_imaging[1].correction = kCorrectionFull;
	_imaging[1].quality = 256;
	_imaging[1].directDraw = 3;
	resetToDefaults();
}

PanoramaView::~PanoramaView() {
}

bool PanoramaView::load(TileDecoder &decoder, const Graphics::PixelFormat &format) {
	PixelKind kind = pixelKindOf(format);
	if (kind == kPixelNone)
		return false;

	const QuickTime::PanoramaWarp panoramaWarp = _version >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
			(_version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
			(_version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone));
	const QuickTime::CanvasLayout canvasLayout = _version >= QuickTime::kVersion4_12 ? QuickTime::kCanvasUpright : QuickTime::kCanvasRotated;

	_warp.reset(createWarpEngine(panoramaWarp, _version));
	if (!_scene.load(_sample.scene, kind, canvasLayout, decoder))
		return false;

	// The images of the hot spots are indexed whatever the display is.
	if (_sample.hotSpots.trackId) {
		if (_hotSpots.load(_sample.hotSpots, kPixelIndexed8, canvasLayout, decoder))
			_hotWarp.reset(createWarpEngine(panoramaWarp, _version));
	}

	// A size that is not known yet is given later, and the view is set up then.
	if (_width > 0 && _height > 0)
		return setUp();

	return true;
}

bool PanoramaView::setUp() {
	const TileSetInfo &scene = _sample.scene;

	if (_width <= 0 || _height <= 0 || !hasGeometry(scene))
		return false;

	_model.reset(new PanoramaModel(_version));
	_hotModel.reset();
	_model->setViewSize(_width, _height);
	const QuickTime::CanvasLayout canvasLayout = _version >= QuickTime::kVersion4_12 ? QuickTime::kCanvasUpright : QuickTime::kCanvasRotated;
	const uint16 minImagingQuality = _version == QuickTime::kVersion3_0 ? 0x200 : 0;

	_model->setTiles(tilesOf(scene, canvasLayout));
	_model->setTiltRange(_sample.minTilt, _sample.maxTilt);
	_model->setPanRange(_sample.minPan, _sample.maxPan);

	// Some releases set the correction before the limits, and work the view out again for the size
	// when the node is entered; the others set it last.
	if (_version >= QuickTime::kVersion4_12)
		_model->setProjectionKind(_imaging[0].correction);

	_ready = true;
	resetToDefaults();

	if (_version < QuickTime::kVersion4_12)
		_model->setProjectionKind(_imaging[0].correction);
	else
		_model->setViewSize(_width, _height);

	_pendingMask = 0;
	_quality = _imaging[0].quality;
	if (minImagingQuality && _quality != 0 && _quality < minImagingQuality)
		_quality = minImagingQuality;

	sync();
	touch();
	return true;
}

void PanoramaView::resetToDefaults() {
	if (!_ready) {
		// The view of the node is made when it is set up: what it starts with is kept until then.
		_state.pan = (_pendingMask & 1) ? _pending.pan : _sample.defaultPan;
		_state.tilt = (_pendingMask & 2) ? _pending.tilt : _sample.defaultTilt;
		_state.fieldOfView = (_pendingMask & 4) ? _pending.fieldOfView : _sample.defaultFieldOfView;
		return;
	}

	// The limits are those of the node, or the ones that the node narrows them to, and the view
	// starts inside them.
	float fieldOfView = (_pendingMask & 4) ? _pending.fieldOfView : _sample.defaultFieldOfView;
	float tilt = (_pendingMask & 2) ? _pending.tilt : _sample.defaultTilt;
	float pan = (_pendingMask & 1) ? _pending.pan : _sample.defaultPan;

	if (_sample.constraintMask & 1)
		_model->setPanLimits(_sample.constraintMin[0], _sample.constraintMax[0]);
	else
		_model->setPanLimits(_sample.minPan, _sample.maxPan);

	if (_sample.constraintMask & 2)
		_model->setTiltLimits(_sample.constraintMin[1], _sample.constraintMax[1]);
	else
		_model->setTiltLimits(_sample.minTilt, _sample.maxTilt);

	if (_sample.constraintMask & 4)
		_model->setFieldOfViewLimits(_sample.constraintMin[2], _sample.constraintMax[2]);
	else
		_model->setFieldOfViewLimits(_sample.minFieldOfView, _sample.maxFieldOfView);

	_model->setFieldOfView(fieldOfView);
	_model->setTilt(tilt);
	_model->setPan(pan);

	_hotModel.reset();
	sync();
	touch();
}

void PanoramaView::enterNode(uint32 validMask, const ViewState &view) {
	_pending = view;
	_pendingMask = validMask & 7;
	resetToDefaults();
	if (_ready)
		_pendingMask = 0;
}

void PanoramaView::sync() {
	if (!_model)
		return;

	_state.pan = _model->pan();
	_state.tilt = _model->tilt();
	_state.fieldOfView = _model->fieldOfView();
}

void PanoramaView::touch() {
	_dirty = true;
	_hotDirty = true;
}

int32 PanoramaView::statusFor(uint32 bits) const {
	return (_model->limitFlags() & bits) != 0 ? kErrConstrained : kErrNone;
}

void PanoramaView::setViewSize(int width, int height) {
	_width = width;
	_height = height;

	if (_ready) {
		_model->setViewSize(width, height);
		if (_hotModel)
			_hotModel->setViewSize(width, height);

		sync();
		touch();
	} else if (!_scene.isEmpty()) {
		setUp();
	}
}

int32 PanoramaView::setPan(float pan) {
	if (!_ready) {
		_pending.pan = pan;
		_pendingMask |= 1;
		_state.pan = pan;
		return kErrNone;
	}

	_model->setPan(pan);
	sync();
	touch();
	return statusFor(kLimitPanHigh | kLimitPanLow);
}

int32 PanoramaView::setTilt(float tilt) {
	if (!_ready) {
		_pending.tilt = tilt;
		_pendingMask |= 2;
		_state.tilt = tilt;
		return kErrNone;
	}

	_model->setTilt(tilt);
	sync();
	touch();
	return statusFor(kLimitTiltHigh | kLimitTiltLow);
}

int32 PanoramaView::setFieldOfView(float fieldOfView) {
	if (!_ready) {
		_pending.fieldOfView = fieldOfView;
		_pendingMask |= 4;
		_state.fieldOfView = fieldOfView;
		return kErrNone;
	}

	_model->setFieldOfView(fieldOfView);
	sync();
	touch();
	return statusFor(kLimitFovMin | kLimitFovMax);
}

int32 PanoramaView::getLimits(ViewKind kind, float &minimum, float &maximum) const {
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
		// The smallest field of view is one degree; the largest is the one of the node.
		minimum = kSmallestFieldOfView;
		maximum = _sample.maxFieldOfView;
		return kErrNone;

	default:
		return kErrUnimplemented;
	}
}

int32 PanoramaView::getConstraints(ViewKind kind, float &minimum, float &maximum) const {
	if (kind != kViewPan && kind != kViewTilt && kind != kViewFieldOfView)
		return kErrUnimplemented;

	if (!_ready) {
		// The node sets its limits when it is entered; until then they are what it will set.
		int index = kind == kViewPan ? 0 : kind == kViewTilt ? 1 : 2;

		if (_sample.constraintMask & (1 << index)) {
			minimum = _sample.constraintMin[index];
			maximum = _sample.constraintMax[index];
		} else if (kind == kViewPan) {
			minimum = _sample.minPan;
			maximum = _sample.maxPan;
		} else if (kind == kViewTilt) {
			minimum = _sample.minTilt;
			maximum = _sample.maxTilt;
		} else {
			minimum = _sample.minFieldOfView;
			maximum = _sample.maxFieldOfView;
		}

		return kErrNone;
	}

	if (kind == kViewPan)
		_model->getPanLimits(minimum, maximum);
	else if (kind == kViewTilt)
		_model->getTiltLimits(minimum, maximum);
	else
		_model->getFieldOfViewLimits(minimum, maximum);

	return kErrNone;
}

int32 PanoramaView::setConstraints(ViewKind kind, float minimum, float maximum) {
	if (kind != kViewPan && kind != kViewTilt && kind != kViewFieldOfView)
		return kErrUnimplemented;

	// A view that is not set up has nothing to narrow: the node sets its own limits when it is
	// entered.
	if (!_ready)
		return kErrNone;

	if (kind == kViewPan)
		_model->setPanLimits(minimum, maximum);
	else if (kind == kViewTilt)
		_model->setTiltLimits(minimum, maximum);
	else
		_model->setFieldOfViewLimits(minimum, maximum);

	sync();
	touch();
	return kErrNone;
}

int32 PanoramaView::wrapAndConstrain(ViewKind kind, float value, float &result) const {
	if (kind != kViewPan && kind != kViewTilt && kind != kViewFieldOfView)
		return kErrUnimplemented;

	// The original sets the value, reads back what the view made of it and puts the old value back.
	// That leaves a trace: a field of view larger than the node allows pushes the tilt to the limit
	// that it brings, and putting the old field of view back does not undo that.
	return const_cast<PanoramaView *>(this)->tryValue(kind, value, result);
}

int32 PanoramaView::tryValue(ViewKind kind, float value, float &result) {
	int32 error;

	if (kind == kViewPan) {
		const float previous = _state.pan;

		error = setPan(value);
		result = _state.pan;
		setPan(previous);
	} else if (kind == kViewTilt) {
		const float previous = _state.tilt;

		error = setTilt(value);
		result = _state.tilt;
		setTilt(previous);
	} else {
		const float previous = _state.fieldOfView;

		error = setFieldOfView(value);
		result = _state.fieldOfView;
		setFieldOfView(previous);
	}

	return error;
}

uint32 PanoramaView::constraintStatus() const {
	if (!_ready)
		return 0;

	return _model->limitFlags() & 0xFFFF;
}

bool PanoramaView::pointToAngles(const Common::Point &point, float &pan, float &tilt) const {
	if (!_ready)
		return false;

	float panPixel;
	float tiltPixel;

	_model->projectViewPoint(point.x, point.y, panPixel, tiltPixel);
	pan = (float)_model->pixelToPan(panPixel);
	tilt = (float)_model->yToTilt(tiltPixel);
	return true;
}

bool PanoramaView::anglesToCoord(float pan, float tilt, float &x, float &y) const {
	if (!_ready)
		return false;

	x = (float)_model->panToPixel(pan);
	y = (float)_model->tiltToY(tilt);
	return true;
}

bool PanoramaView::coordToAngles(float x, float y, float &pan, float &tilt) const {
	if (!_ready)
		return false;

	pan = (float)_model->pixelToPan(x);
	tilt = (float)_model->yToTilt(y);
	return true;
}

bool PanoramaView::anglesToPoint(float pan, float tilt, Common::Point &point) const {
	if (!_ready)
		return false;

	float x;
	float y;

	_model->anglesToPoint((float)_model->panToPixel(pan), (float)_model->tiltToY(tilt), x, y);
	point.x = (int16)floor((double)x + 0.5);
	point.y = (int16)floor((double)y + 0.5);
	return true;
}

ViewState PanoramaView::previousViewState() const {
	ViewState previous = _state;

	if (_ready) {
		previous.pan = _model->previousPan();
		previous.tilt = _model->previousTilt();
		previous.fieldOfView = _model->previousFieldOfView();
	}

	return previous;
}

float PanoramaView::horizontalFieldOfView() const {
	return _ready ? _model->horizontalFieldOfView() : 0.0f;
}

int PanoramaView::correction() const {
	return _ready ? _model->projectionKind() : _imaging[0].correction;
}

uint32 PanoramaView::imagingQuality(ImagingMode mode) const {
	uint32 quality = _imaging[slotOf(mode)].quality;
	uint16 smallest = _version == QuickTime::kVersion3_0 ? 0x200 : 0;

	if (smallest && quality != 0 && quality < smallest)
		quality = smallest;

	return quality;
}

void PanoramaView::setImaging(ImagingMode mode, ImagingProperty property, uint32 value) {
	for (int slot = 0; slot < 2; slot++) {
		bool wanted = mode == kImagingAll || slotOf(mode) == slot;

		if (!wanted)
			continue;

		switch (property) {
		case kPropertyCorrection:
			_imaging[slot].correction = (int)value;
			break;

		case kPropertyQuality:
			_imaging[slot].quality = value;
			break;

		case kPropertyDirectDraw:
			_imaging[slot].directDraw = value;
			break;
		}
	}

	// The settings of the static mode are in force at once; those of the motion mode when it draws.
	if (mode != kImagingMotion && _ready)
		applyImaging(kImagingStatic);
}

void PanoramaView::applyImaging(ImagingMode mode) {
	const ImagingSlot &slot = _imaging[slotOf(mode)];

	_quality = imagingQuality(mode);
	_model->setProjectionKind(slot.correction);
	if (_hotModel)
		_hotModel->setProjectionKind(slot.correction);

	sync();
	touch();
}

// An image whose row of pixels is longer than the canvas of the release can have (0x7FF3 bytes in
// 3.0, 0x3FF3 from 4.1.2 on) is not kept whole: the original kept the tiles around the view in a
// strip as wide as the widest picture needs, with a tile at the place of its number modulo the
// number of tiles of the strip, and counted the pan in turns of the strip. That changes the
// rounding of the pan that the warp works out, which is why the width of the strip is worked out
// here and not only the pixels that it holds.
int32 PanoramaView::stripExtentOf(const PanoramaModel &model, const TileCanvas &canvas, const TileSetInfo &set) const {
	const PanoramaTiles &tiles = model.tiles();
	const int32 limit = (int32)(_version >= QuickTime::kVersion4_12 ? 0x3FF3 : (_version >= QuickTime::kVersion3_0 ? 0x7FF3 : 0));

	// Only the image that is stored turned and drawn upright has such a strip
	if (limit == 0 || tiles.rotated || !set.verticalLayout || tiles.tileWidth <= 0 || tiles.tileRows <= 0 || _width <= 0 || _height <= 0)
		return 0;

	const int32 tileExtent = tiles.tileWidth;
	const int32 tilesAround = tiles.tileRows;

	if ((int64)bytesPerPixel(canvas.kind()) * tileExtent * tilesAround <= limit)
		return 0;

	// How many pixels around the pan the widest picture shows: the ratio of the sides of the
	// picture times the largest field of view, up to half a turn
	const double ratio = (double)_width * (double)_sample.maxFieldOfView / (double)_height;
	float fieldOfView = (float)ratio;

	if (ratio > 3.1415926535898)
		fieldOfView = 3.1415927f;

	const double span = (double)_sample.maxPan - (double)_sample.minPan;
	float panSpan = (float)span;

	if (fabs(span) < 0.0001)
		panSpan = 6.2831855f;

	const int32 pixels = ftol32(((double)set.imageHeight * (double)fieldOfView) / (double)panSpan);

	// Two tiles more than those, and a number of tiles that the image is a whole number of
	int32 strip = (pixels - 1) / tileExtent + 2;

	if (strip > tilesAround)
		strip = tilesAround;

	if (strip < 1)
		strip = 1;

	while ((tilesAround / strip) * strip != tilesAround)
		strip++;

	return strip >= tilesAround ? 0 : strip * tileExtent;
}

void PanoramaView::fillPacket(const PanoramaModel &model, const TileCanvas &canvas, const TileSetInfo &set, uint32 quality, PanoWarpPacket &packet) const {
	const PanoramaTiles &tiles = model.tiles();
	int firstVisible;
	int lastVisible;

	// The pan range of the picture has to be worked out first: the visible width comes with it.
	model.visiblePanRange(firstVisible, lastVisible);

	packet = PanoWarpPacket();
	packet.canvas = canvas.pixels();
	packet.canvasRowBytes = canvas.rowBytes();
	packet.canvasKind = canvas.kind();
	packet.canvasExtentX = tiles.tileWidth * tiles.canvasRows;
	packet.canvasExtentY = tiles.tileHeight * tiles.canvasColumns;
	packet.stripExtentX = stripExtentOf(model, canvas, set);
	packet.tileOffsetX = 0;
	packet.tileOffsetY = 0;

	if (tiles.rotated)
		packet.imageWidth = tiles.tileRows * (int)(int16)(tiles.tileWidth & 0xFFFC);
	else
		packet.imageWidth = tiles.tileRows * tiles.tileWidth;

	packet.imageHeight = tiles.tileHeight * tiles.tileColumns;
	packet.imagingQuality = quality;
	packet.projectionKind = model.projectionKind();
	packet.fullCircle = model.fullCircle();
	packet.panPixelsPerTwoPi = (float)(((double)model.horizontalScale() * 2.0f) * 3.1415926535898);
	packet.projectionHeight = model.projectionHeight();
	packet.zoom = model.zoom();
	packet.halfTiltRange = model.halfTiltRange();
	packet.tiltCenter = model.tiltCenter();
	packet.panRangeMin = model.panRangeMin();
	packet.panRangeMax = model.panRangeMax();
	packet.tanHalfTiltRange = model.tanHalfTiltRange();

	// The 4.1.2 warp does not read the angle that keeps the corners of the picture inside the
	// image.
	if (_version < QuickTime::kVersion4_12)
		packet.maxTiltForFieldOfView = model.maxTiltForFieldOfView();

	packet.verticalScale = model.verticalScale();
	packet.horizontalScale = model.horizontalScale();
	packet.verticalOffset = model.verticalOffset();

	if (!tiles.rotated) {
		packet.panLimitPixels = firstVisible;
		if (packet.panLimitPixels < 0)
			packet.panLimitPixels += tiles.tileWidth * tiles.tileRows;
	} else {
		packet.panLimitPixels = tiles.tileHeight * tiles.tileColumns - lastVisible;
		if (packet.panLimitPixels < 0)
			packet.panLimitPixels += tiles.tileHeight * tiles.tileColumns;
	}

	// The angle that the warp gets is the one that the pixel position of the view stands for, which
	// is not always the float that was set.
	packet.pan = (float)model.pixelToPan(model.panPixel());
	packet.tilt = model.tilt();
	packet.halfFieldOfView = model.halfFieldOfView();
	packet.focalLength = model.focalLength();
	packet.halfHorizontalFieldOfView = model.halfHorizontalFieldOfView();
	packet.tanTop = model.tanTop();
	packet.tanBottom = model.tanBottom();
	packet.visibleHalfWidth = model.visibleHalfWidth();
	packet.panPixel = model.panPixel();
}

bool PanoramaView::buildPacket(PanoWarpPacket &packet) const {
	if (_scene.isEmpty() || !_ready)
		return false;

	fillPacket(*_model, _scene, _sample.scene, _quality, packet);
	return true;
}

bool PanoramaView::draw(Graphics::ManagedSurface &target, const Common::Rect &area, ImagingMode mode) {
	if (!_ready || !_warp || _scene.isEmpty() || area.isEmpty())
		return false;

	if (area.width() != _width || area.height() != _height)
		setViewSize(area.width(), area.height());

	applyImaging(mode);

	PanoWarpPacket packet;

	if (!buildPacket(packet) || !_warp->render(packet, target, area))
		return false;

	_dirty = false;
	return true;
}

uint32 PanoramaView::hotSpotAt(const Common::Point &point) {
	if (!_ready || _hotSpots.isEmpty())
		return 0;

	const TileSetInfo &hot = _sample.hotSpots;
	const TileSetInfo &scene = _sample.scene;

	if (!hot.tilesAcross || !hot.tilesDown || !scene.imageWidth || !scene.imageHeight)
		return 0;

	if (point.x < 0 || point.y < 0 || point.x >= _width || point.y >= _height)
		return 0;

	float panPixel;
	float tiltPixel;

	_model->projectViewPoint(point.x, point.y, panPixel, tiltPixel);

	// The picture of the hot spots can have fewer pixels than the scene: the position is scaled to
	// it.
	double panProduct = ((double)hot.imageHeight / (double)scene.imageHeight) * (double)panPixel;

	panPixel = (float)panProduct;
	if (_version < QuickTime::kVersion5_02)
		panProduct = (double)panPixel;

	tiltPixel = (float)(((double)hot.imageWidth / (double)scene.imageWidth) * (double)tiltPixel);

	// The hot spot picture is a grid of frames, a sample of the track each.
	int32 framesAcross = hot.tilesAcross;
	int32 framesDown = hot.tilesDown;
	int32 frameHeight = (int32)(hot.imageHeight / (uint32)framesDown);
	int32 frameWidth = (int32)(hot.imageWidth / (uint32)framesAcross);

	if (frameHeight == 0 || frameWidth == 0)
		return 0;

	int32 panCell = ftol32(panProduct / (double)frameHeight);
	int32 tiltCell = ftol32((double)tiltPixel / (double)frameWidth);
	int32 panInFrame = ftol32(panProduct) % frameHeight;
	int32 tiltInFrame = ftol32((double)tiltPixel) % frameWidth;
	int32 panIndex = (panCell % framesDown) * frameHeight + panInFrame;
	int32 tiltIndex = (tiltCell % framesAcross) * frameWidth + tiltInFrame;

	if (panIndex < 0 || tiltIndex < 0 || panIndex >= (int32)hot.imageHeight || tiltIndex >= (int32)hot.imageWidth)
		return 0;

	// The canvas of the first generation is the image as it is stored; the later ones turn it so
	// that the pan runs from the right edge.
	int x;
	int y;

	if (_version < QuickTime::kVersion4_12) {
		x = tiltIndex;
		y = panIndex;
	} else {
		x = (int)hot.imageHeight - 1 - panIndex;
		y = tiltIndex;
	}

	if (x < 0 || y < 0 || x >= _hotSpots.width() || y >= _hotSpots.height())
		return 0;

	return _hotSpots.pixels()[y * _hotSpots.rowBytes() + x];
}

bool PanoramaView::makeHotModel() {
	if (_hotModel)
		return true;

	if (!_ready || !hasGeometry(_sample.hotSpots))
		return false;

	// The view of the hot spots follows the one of the scene; it takes its ranges and limits when
	// it is made.
	_hotModel.reset(new PanoramaModel(_version));
	_hotModel->setViewSize(_width, _height);
	_hotModel->setTiles(tilesOf(_sample.hotSpots, _version >= QuickTime::kVersion4_12 ? QuickTime::kCanvasUpright : QuickTime::kCanvasRotated));

	float minimum;
	float maximum;

	_model->getTiltRange(minimum, maximum);
	_hotModel->setTiltRange(minimum, maximum);
	_model->getPanRange(minimum, maximum);
	_hotModel->setPanRange(minimum, maximum);
	_model->getPanLimits(minimum, maximum);
	_hotModel->setPanLimits(minimum, maximum);
	_model->getTiltLimits(minimum, maximum);
	_hotModel->setTiltLimits(minimum, maximum);
	_model->getFieldOfViewLimits(minimum, maximum);
	_hotModel->setFieldOfViewLimits(minimum, maximum);
	_hotDirty = true;
	return true;
}

bool PanoramaView::renderHotPicture() {
	if (_hotSpots.isEmpty() || !_hotWarp || !makeHotModel())
		return false;

	if (!_hotDirty && _hotPicture.w == _width && _hotPicture.h == _height)
		return true;

	// The picture is drawn for the view that the scene has now.
	_hotModel->setFieldOfView(_model->fieldOfView());
	_hotModel->setPan(_model->pan());
	_hotModel->setTilt(_model->tilt());
	_hotModel->setProjectionKind(_model->projectionKind());

	if (_hotPicture.w != _width || _hotPicture.h != _height)
		_hotPicture.create(_width, _height, Graphics::PixelFormat::createFormatCLUT8());

	_hotPicture.clear();

	PanoWarpPacket packet;

	fillPacket(*_hotModel, _hotSpots, _sample.hotSpots, 768, packet);
	if (!_hotWarp->render(packet, _hotPicture, Common::Rect(0, 0, _width, _height)))
		return false;

	_hotDirty = false;
	return true;
}

void PanoramaView::visibleHotSpots(Common::Array<uint32> &ids) {
	ids.clear();
	if (!renderHotPicture())
		return;

	bool seen[256];

	for (int i = 0; i < 256; i++)
		seen[i] = false;

	for (int y = 0; y < _hotPicture.h; y++) {
		const byte *row = (const byte *)_hotPicture.getBasePtr(0, y);

		for (int x = 0; x < _hotPicture.w; x++)
			seen[row[x]] = true;
	}

	for (int i = 1; i < 256; i++) {
		if (seen[i])
			ids.push_back((uint32)i);
	}
}

bool PanoramaView::hotSpotRegion(uint32 id, QuickTime::Region &region) {
	region.clear();
	if (id > 255 || !renderHotPicture())
		return false;

	for (int y = 0; y < _hotPicture.h; y++) {
		const byte *row = (const byte *)_hotPicture.getBasePtr(0, y);
		int x = 0;

		while (x < _hotPicture.w) {
			if (row[x] != id) {
				x++;
				continue;
			}

			int start = x;

			while (x < _hotPicture.w && row[x] == id)
				x++;

			region.unionRect(Common::Rect(start, y, x, y + 1));
		}
	}

	return !region.isEmpty();
}

} // End of namespace QuickTimeVr
