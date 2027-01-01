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

#include "common/util.h"

#include "video/quicktime/vr/cubic.h"
#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

// A pan range of a full turn, with the digits of the original, and how much it may differ for the
// pan to go around.
const double kFullCircle = 6.2831853071796;
const double kFullCircleTolerance = 0.0001;

// The smallest field of view that a node can have.
const float kOneDegree = 0.017453292f;

// The qualities that a view starts with: at rest and in motion.
const uint32 kStaticQuality = 0x300;
const uint32 kMotionQuality = 0x100;

// The qualities where the blend of four pixels starts and where it gives way to the nearest pixel
// again.
const uint32 kBlendQuality = 0x300;
const uint32 kHighQuality = 0x3FF;

// The highest id of a hot spot, which is one byte of the picture of hot spots.
const uint kMaxHotSpotId = 255;

bool goesAround(float panMin, float panMax) {
	return fabs((double)panMax - (double)panMin - kFullCircle) < kFullCircleTolerance;
}

} // End of anonymous namespace

CubicView::CubicView(QuickTime::Version version, const NodeData &node)
		: _version(version), _sample(node.panorama), _hotSpotPictureValid(false), _width(0), _height(0), _sizeKnown(false), _viewTouched(false),
				_limitFlags(0),
		  _staticQuality(kStaticQuality), _motionQuality(kMotionQuality), _dirty(true) {
	resetToDefaults();
}

CubicView::~CubicView() {
}

bool CubicView::load(TileDecoder &decoder, const Graphics::PixelFormat &format) {
	PixelKind kind = pixelKindOf(format);
	CubicKernel kernel;

	if (kind == kPixelNone || kind == kPixelIndexed8 || _version < QuickTime::kVersion5_02 || !_sample.cubic)
		return false;

	// A layout that no kernel draws cannot show the cube.
	if (!cubicChooseKernel(kind, kSamplingNearest, kernel))
		return false;

	// A cube without orientations in its file has six faces in the orientations of a cube.
	uint count = _sample.faces.empty() ? 6 : _sample.faces.size();

	if (!_faces.load(decoder, _sample.scene, count, format, _sample.faces))
		return false;

	_hotSpotFaces = CubicFaceSet();
	if (_sample.hotSpots.trackId != 0)
		_hotSpotFaces.load(decoder, _sample.hotSpots, count, Graphics::PixelFormat::createFormatCLUT8(), _sample.faces);

	_pictureFormat = format;
	_hotSpotPictureValid = false;
	_dirty = true;
	return true;
}

bool CubicView::projectToFace(const Common::Point &point, uint &face, Common::Point &facePoint) const {
	if (!_camera || _faces.isEmpty())
		return false;

	return projectInto(_faces, point, face, facePoint);
}

void CubicView::viewMatrix(CubicMatrix &matrix) const {
	_camera->viewMatrix(matrix);
}

// The first face that shows the point answers.
bool CubicView::projectInto(const CubicFaceSet &faces, const Common::Point &point, uint &face, Common::Point &facePoint) const {
	CubicMatrix view;
	Common::Array<CubicMatrix> projections;

	viewMatrix(view);
	faces.projections(view, projections);
	for (uint i = 0; i < projections.size(); i++) {
		float x;
		float y;

		if (cubicProjectToFace(projections[i], faces.width(i), faces.height(i), (float)point.x, (float)point.y, x, y)) {
			face = i;
			facePoint.x = ftol32(x);
			facePoint.y = ftol32(y);
			return true;
		}
	}

	return false;
}

// The view-level calls of the original that set the range of the node, which the camera takes as
// its limits too.
void CubicView::setTiltRange(float tiltMin, float tiltMax) {
	bool wrap;
	float panMin;
	float panMax;
	float oldTiltMin;
	float oldTiltMax;

	_camera->getViewLimits(wrap, panMin, panMax, oldTiltMin, oldTiltMax);
	_camera->setViewLimits(wrap, panMin, panMax, tiltMin, tiltMax);
}

void CubicView::setPanRange(float panMin, float panMax) {
	bool wrap;
	float oldPanMin;
	float oldPanMax;
	float tiltMin;
	float tiltMax;

	_camera->getViewLimits(wrap, oldPanMin, oldPanMax, tiltMin, tiltMax);
	_camera->setViewLimits(goesAround(panMin, panMax), panMin, panMax, tiltMin, tiltMax);
}

void CubicView::setPanLimits(float panMin, float panMax) {
	_camera->setPanLimits(goesAround(panMin, panMax), panMin, panMax);
}

void CubicView::activate() {
	_camera.reset(new CubicCamera(_width, _height));
	_limitFlags = 0;

	setTiltRange(_sample.minTilt, _sample.maxTilt);
	setPanRange(_sample.minPan, _sample.maxPan);
	setTiltRange(_sample.minTilt, _sample.maxTilt);
	setPanRange(_sample.minPan, _sample.maxPan);

	if (_sample.constraintMask & 1)
		setPanLimits(_sample.constraintMin[0], _sample.constraintMax[0]);
	else
		setPanLimits(_sample.minPan, _sample.maxPan);

	if (_sample.constraintMask & 2)
		_camera->setTiltLimits(_sample.constraintMin[1], _sample.constraintMax[1]);
	else
		_camera->setTiltLimits(_sample.minTilt, _sample.maxTilt);

	if (_sample.constraintMask & 4)
		_camera->setFieldOfViewLimits(_sample.constraintMin[2], _sample.constraintMax[2]);
	else
		_camera->setFieldOfViewLimits(_sample.minFieldOfView, _sample.maxFieldOfView);

	applyDefaults();
}

void CubicView::ensureActive() {
	if (!_camera)
		activate();
}

// The view is set the way the node asks: the field of view first, then the tilt and the pan, each
// cut to the limits.
void CubicView::applyDefaults() {
	setFieldOfView(_sample.defaultFieldOfView);
	setTilt(_sample.defaultTilt);
	setPan(_sample.defaultPan);
	_viewTouched = false;
}

void CubicView::mirror() {
	_state.pan = _camera->pan();
	_state.tilt = _camera->tilt();
	_state.fieldOfView = _camera->fieldOfView();
	_hotSpotPictureValid = false;
	_dirty = true;
}

void CubicView::setViewSize(int width, int height) {
	if (!_sizeKnown) {
		// The size comes before the view in the original: the first size starts the node again at
		// the right size and keeps what has been set since.
		bool keepView = _camera && _viewTouched;
		ViewState saved = _state;

		_sizeKnown = true;
		_width = width;
		_height = height;
		activate();
		if (keepView)
			_camera->setView(saved.pan, saved.tilt, saved.fieldOfView);
	} else {
		_width = width;
		_height = height;
		ensureActive();
		_camera->setSize(width, height);
	}

	mirror();
}

void CubicView::resetToDefaults() {
	if (!_camera) {
		_state.pan = _sample.defaultPan;
		_state.tilt = _sample.defaultTilt;
		_state.fieldOfView = _sample.defaultFieldOfView;
		return;
	}

	applyDefaults();
}

// A setter clears the bits of the limit status for its own axis and for the ones before it (the
// pan, then the tilt, then the field of view), and sets those that the camera had to enforce. The
// call answers for its own axis.
int32 CubicView::setPan(float pan) {
	ensureActive();
	_viewTouched = true;
	_limitFlags &= ~0x3u;

	int flags = _camera->setView(pan, _camera->tilt(), _camera->fieldOfView());

	_limitFlags |= (uint32)flags;
	mirror();
	return (flags & (kConstrainPanHigh | kConstrainPanLow)) ? kErrConstrained : kErrNone;
}

int32 CubicView::setTilt(float tilt) {
	ensureActive();
	_viewTouched = true;
	_limitFlags &= ~0xFu;

	int flags = _camera->setView(_camera->pan(), tilt, _camera->fieldOfView());

	_limitFlags |= (uint32)flags;
	mirror();
	return (flags & (kConstrainTiltHigh | kConstrainTiltLow)) ? kErrConstrained : kErrNone;
}

int32 CubicView::setFieldOfView(float fieldOfView) {
	ensureActive();
	_viewTouched = true;
	_limitFlags &= ~0x3Fu;

	int flags = _camera->setView(_camera->pan(), _camera->tilt(), fieldOfView);

	_limitFlags |= (uint32)flags;
	mirror();
	return (flags & (kConstrainFovMin | kConstrainFovMax)) ? kErrConstrained : kErrNone;
}

int32 CubicView::getLimits(ViewKind kind, float &minimum, float &maximum) const {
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
		minimum = kOneDegree;
		maximum = _sample.maxFieldOfView;
		return kErrNone;

	default:
		return kErrUnimplemented;
	}
}

int32 CubicView::getConstraints(ViewKind kind, float &minimum, float &maximum) const {
	// The camera is made by the first call that needs it.
	const_cast<CubicView *>(this)->ensureActive();

	bool wrap;

	switch (kind) {
	case kViewPan:
		_camera->getPanLimits(wrap, minimum, maximum);
		return kErrNone;

	case kViewTilt:
		_camera->getTiltLimits(minimum, maximum);
		return kErrNone;

	case kViewFieldOfView:
		_camera->getFieldOfViewLimits(minimum, maximum);
		return kErrNone;

	default:
		return kErrUnimplemented;
	}
}

int32 CubicView::setConstraints(ViewKind kind, float minimum, float maximum) {
	ensureActive();

	switch (kind) {
	case kViewPan:
		setPanLimits(minimum, maximum);
		break;

	case kViewTilt:
		_camera->setTiltLimits(minimum, maximum);
		break;

	case kViewFieldOfView:
		_camera->setFieldOfViewLimits(minimum, maximum);
		break;

	default:
		return kErrUnimplemented;
	}

	mirror();
	return kErrNone;
}

int32 CubicView::wrapAndConstrain(ViewKind kind, float value, float &result) const {
	const_cast<CubicView *>(this)->ensureActive();

	CubicCamera copy(*_camera);
	int flags;

	switch (kind) {
	case kViewPan:
		flags = copy.setView(value, copy.tilt(), copy.fieldOfView()) & (kConstrainPanHigh | kConstrainPanLow);
		result = copy.pan();
		break;

	case kViewTilt:
		flags = copy.setView(copy.pan(), value, copy.fieldOfView()) & (kConstrainTiltHigh | kConstrainTiltLow);
		result = copy.tilt();
		break;

	case kViewFieldOfView:
		flags = copy.setView(copy.pan(), copy.tilt(), value) & (kConstrainFovMin | kConstrainFovMax);
		result = copy.fieldOfView();
		break;

	default:
		return kErrUnimplemented;
	}

	return flags ? kErrConstrained : kErrNone;
}

uint32 CubicView::hotSpotAt(const Common::Point &point) {
	uint face;
	Common::Point facePoint;

	if (_hotSpotFaces.isEmpty() || !_camera || !projectInto(_hotSpotFaces, point, face, facePoint))
		return 0;

	return _hotSpotFaces.pixelAt(face, facePoint.x, facePoint.y);
}

void CubicView::makeHotSpotPicture() {
	if (_hotSpotPictureValid)
		return;

	_hotSpotPicture.clear();
	_hotSpotPicture.resize((uint)(MAX(_width, 0) * MAX(_height, 0)));
	_hotSpotPictureValid = true;

	if (_hotSpotFaces.isEmpty() || _hotSpotPicture.empty())
		return;

	CubicMatrix view;
	Common::Array<CubicMatrix> projections;
	Common::Array<CubicTexture> textures;
	CubicTarget target;

	viewMatrix(view);
	_hotSpotFaces.projections(view, projections);
	_hotSpotFaces.textures(textures);
	target.pixels = _hotSpotPicture.data();
	target.rowBytes = _width;
	target.width = _width;
	target.height = _height;
	target.kind = kPixelIndexed8;
	cubicRenderFaces(textures.data(), projections.data(), textures.size(), kSamplingNearest, target);
}

void CubicView::visibleHotSpots(Common::Array<uint32> &ids) {
	bool seen[kMaxHotSpotId + 1] = {false};

	ids.clear();
	if (_hotSpotFaces.isEmpty() || !_camera)
		return;

	makeHotSpotPicture();
	for (uint i = 0; i < _hotSpotPicture.size(); i++)
		seen[_hotSpotPicture[i]] = true;

	for (uint id = 1; id <= kMaxHotSpotId; id++) {
		if (seen[id])
			ids.push_back(id);
	}
}

bool CubicView::hotSpotRegion(uint32 id, QuickTime::Region &region) {
	region.clear();
	if (id == 0 || id > kMaxHotSpotId || _hotSpotFaces.isEmpty() || !_camera)
		return false;

	makeHotSpotPicture();
	for (int y = 0; y < _height; y++) {
		const byte *row = &_hotSpotPicture[(uint)(y * _width)];

		for (int x = 0; x < _width; x++) {
			if (row[x] != id)
				continue;

			int first = x;

			while (x < _width && row[x] == id)
				x++;

			region.unionRect(Common::Rect(first, y, x, y + 1));
		}
	}

	return !region.isEmpty();
}

void CubicView::setImaging(ImagingMode mode, ImagingProperty property, uint32 value) {
	if (property != kPropertyQuality)
		return;

	if (mode == kImagingStatic || mode == kImagingAll)
		_staticQuality = value;

	if (mode == kImagingMotion || mode == kImagingAll)
		_motionQuality = value;

	_dirty = true;
}

bool CubicView::draw(Graphics::ManagedSurface &target, const Common::Rect &area, ImagingMode mode) {
	ensureActive();
	_dirty = false;
	if (_faces.isEmpty())
		return false;

	PixelKind kind = pixelKindOf(target.format);

	if (kind != _faces.kind() || area.isEmpty() || !Common::Rect(0, 0, target.w, target.h).contains(area))
		return false;

	if (area.width() != _width || area.height() != _height)
		setViewSize(area.width(), area.height());

	// The quality says how a pixel is taken: the nearest one, a blend of four, or the nearest one
	// with the rounding of the highest quality.
	uint32 quality = mode == kImagingMotion ? _motionQuality : _staticQuality;
	CubicSampling sampling = kSamplingNearest;

	if (quality >= kBlendQuality)
		sampling = quality < kHighQuality ? kSamplingBilinear : kSamplingNearestHigh;

	CubicMatrix view;
	Common::Array<CubicMatrix> projections;
	Common::Array<CubicTexture> textures;
	CubicTarget output;

	viewMatrix(view);
	_faces.projections(view, projections);
	_faces.textures(textures);
	output.pixels = (byte *)target.getBasePtr(area.left, area.top);
	output.rowBytes = target.pitch;
	output.width = area.width();
	output.height = area.height();
	output.kind = kind;

	// A change of the size made by this call is what the picture shows.
	_dirty = false;
	return cubicRenderFaces(textures.data(), projections.data(), textures.size(), sampling, output);
}

} // End of namespace QuickTimeVr
