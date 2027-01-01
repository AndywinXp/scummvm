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

#include "video/quicktime/modern/effects.h"

#include "common/endian.h"
#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/curve_gradient.h"
#include "video/quicktime/modern/curve_transfer.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/shape_fill.h"
#include "video/quicktime/modern/shape_span8.h"
#include "video/quicktime/modern/shape_span16.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The format of the vector pictures ('path' video tracks, the curve codec): a stream of chunks, each a size, a tag and data, all big endian and
// padded to four bytes, ended by a size of 0. The chunks set the colour ('argb'), the anti-aliasing ('anti'), the kind of fill ('fill'), the pen
// ('pent', 'mitr', 'join', 'cap '), a gradient ('grad', 'grdt', 'angl', 'radi', 'cent') and a transfer mode ('xfer') for the shapes ('path') that
// follow. A path is a count of contours; a contour is a count of points, bits that say which points are off the curve (one word for each 32
// points, the first point being the top bit) and the points as pairs of 16.16 numbers.
const OSType kTagAngle = MKTAG('a', 'n', 'g', 'l');
const OSType kTagAntialias = MKTAG('a', 'n', 't', 'i');
const OSType kTagColor = MKTAG('a', 'r', 'g', 'b');
const OSType kTagCap = MKTAG('c', 'a', 'p', ' ');
const OSType kTagCenter = MKTAG('c', 'e', 'n', 't');
const OSType kTagDepthHint = MKTAG('m', 'i', 'n', 'd');
const OSType kTagFill = MKTAG('f', 'i', 'l', 'l');
const OSType kTagGradient = MKTAG('g', 'r', 'a', 'd');
const OSType kTagGradientType = MKTAG('g', 'r', 'd', 't');
const OSType kTagJoin = MKTAG('j', 'o', 'i', 'n');
const OSType kTagMiter = MKTAG('m', 'i', 't', 'r');
const OSType kTagPath = MKTAG('p', 'a', 't', 'h');
const OSType kTagPen = MKTAG('p', 'e', 'n', 't');
const OSType kTagRadius = MKTAG('r', 'a', 'd', 'i');
const OSType kTagTransfer = MKTAG('x', 'f', 'e', 'r');

// The size of the record of a transfer mode, with the 8 bytes of the header of its chunk
const uint32 kTransferChunkSize = 0x140;

// The picture that the shapes are drawn into: 32 bit pixels, or 16 bit ones that are drawn in pairs. The shapes may set a gradient and a
// transfer mode for the pixels.
class CurvePainter : public ShapeFiller {
public:
	CurvePainter(Version version, Graphics::Surface &surface, const Common::Rect &clip, bool is565, int32 origin, const IndexedDevice *device) :
			ShapeFiller(version, clip), _surface(surface), _device(device), _transfer(nullptr), _stops(nullptr), _firstStop(0), _gradientKind(0),
			_lastColor(0), _lastIndex(0), _haveIndex(false) {
		setPastRight(true);

		if (surface.format.bytesPerPixel == 2)
			_pairs.reset(new Span16Writer(surface, is565, origin));
		else if (surface.format.bytesPerPixel == 1 && device)
			_bytes.reset(new Span8Writer(surface, *device, origin, version < kVersion4_12));
	}

	// The row of the display that the first row of the picture is in: the dither of the gradients goes by its parity
	void setRowOrigin(int32 row) {
		_gradient.setRowOrigin(row);
		if (_bytes)
			_bytes->setRowOrigin(row);
	}

	// The mode that the pixels are made with; none for the colour of the shape as it is
	void setTransfer(const CurveTransfer *transfer) { _transfer = transfer; }

	// The ramp that the colours of the pixels are taken from; none for the colour of the shape
	void setGradient(const Common::Array<RampStop> *stops, uint first, int32 kind) {
		_stops = stops;
		_firstStop = first;
		_gradientKind = kind;
	}

protected:
	bool paintSpan(const SpanRow &span, uint32 pattern, bool antialias) override {
		// A pixel of 8 bits is an entry of the colour table of the display, and a transfer mode does not reach it
		if (_bytes) {
			_bytes->setGradient(_stops ? &_gradient : nullptr);
			_bytes->draw(span, indexOf(pattern), antialias);
			return true;
		}

		if (!_pairs)
			return false;

		_pairs->setTransfer(_transfer && _transfer->changesColors() ? _transfer : nullptr);
		_pairs->setGradient(_stops ? &_gradient : nullptr);
		_pairs->draw(span, Span16Writer::pairOfColor(pattern), antialias);
		return true;
	}

	uint32 read(int32 x, int32 y) const override {
		if (_bytes)
			return _bytes->read(x, y);

		return wrap(x, y) ? *static_cast<const uint32 *>(_surface.getBasePtr(x, y)) : 0;
	}

	void write(int32 x, int32 y, uint32 value) override {
		if (_bytes) {
			_bytes->write(x, y, value);
			return;
		}

		if (wrap(x, y))
			*static_cast<uint32 *>(_surface.getBasePtr(x, y)) = value;
	}

	void beginSpan(int32 row, int32 column) override {
		if (_stops)
			_gradient.beginSpan(row, column);
	}

	uint32 shade(uint32 color, uint32 destination) override {
		if (_stops)
			color = _gradient.next();

		if (_transfer && _transfer->changesColors())
			color = _transfer->match(destination, color);

		return color;
	}

	void startShape(const GradientPlace &place) override {
		if (_stops)
			_gradient.setup(_version, _gradientKind, *_stops, _firstStop, place.radius, place.centerX, place.centerY, place.bounds);
	}

private:
	Graphics::Surface &_surface;
	Common::ScopedPtr<Span16Writer> _pairs;
	Common::ScopedPtr<Span8Writer> _bytes;
	const IndexedDevice *_device;
	const CurveTransfer *_transfer;
	const Common::Array<RampStop> *_stops;
	uint _firstStop;
	int32 _gradientKind;
	CurveGradient _gradient;
	uint32 _lastColor;
	byte _lastIndex;
	bool _haveIndex;

	// The entry of the colour table that is nearest to a colour
	byte indexOf(uint32 color) {
		if (!_haveIndex || color != _lastColor) {
			_lastIndex = _device->nearest((byte)(color >> 16), (byte)(color >> 8), (byte)color);
			_lastColor = color;
			_haveIndex = true;
		}

		return _lastIndex;
	}

	// The row is followed by the next one in memory
	bool wrap(int32 &x, int32 &y) const {
		if (x >= _surface.w) {
			y += x / _surface.w;
			x %= _surface.w;
		}

		return x >= 0 && y >= 0 && y < _surface.h;
	}
};

// What the chunks of the stream have set for the shapes after them
struct ShapeState {
	uint32 color;
	bool antialias;
	int32 kind;
	int32 angle;
	int32 radius;
	int32 penSize;
	int32 miterLimit;
	int32 join;
	int32 centerX, centerY;
	int32 gradientType;
	Common::Array<RampStop> stops;
	uint firstStop;

	ShapeState() : color(0), antialias(true), kind(kShapeEvenOdd), angle(0), radius(0), penSize(0x10000), miterLimit(0x10000), join(0), centerX(0),
		centerY(0), gradientType(0), firstStop(0) {}
};

bool readNumber(const byte *body, uint32 bodySize, int32 &value) {
	if (bodySize < 4)
		return false;

	value = (int32)READ_BE_UINT32(body);
	return true;
}

// What an instance keeps from one picture to the next: the edge buffer of the shapes stays allocated and is not cleared, so the first shape of a
// picture finds in it the columns that the last shape of the picture before left
struct CurveInstance {
	Common::Array<int32> edgeMemory;
};

class CurveCodec : public ImageCodec {
public:
	explicit CurveCodec(Version version) : _version(version) {}

	ComponentResult open(ComponentInstance *instance) override;
	void close(ComponentInstance *instance) override;
	ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) override;
	ComponentResult preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override;
	ComponentResult bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

	bool hitTest(const byte *data, uint32 size, int32 x, int32 y) const;

private:
	Version _version;

	static bool readDepthHint(const IcmFrame &frame, uint &depth, bool &offscreen);
	void pixelFormats(const IcmFrame &frame, Common::Array<OSType> &formats) const;
	static Matrix surfaceMatrix(const IcmFrame &frame, Common::Point &origin);
	void drawPath(CurvePainter &painter, const ShapeState &state, const Matrix &matrix, const int32 *clip, const Common::Rect &picture,
		const byte *body, uint32 bodySize) const;
	void render(CurvePainter &painter, const byte *data, uint32 size, const Matrix &matrix, const int32 *clip, const Common::Rect &picture,
		bool hitTest) const;
};

ComponentResult CurveCodec::open(ComponentInstance *instance) {
	setStorage(instance, new CurveInstance());
	return kNoErr;
}

void CurveCodec::close(ComponentInstance *instance) {
	delete static_cast<CurveInstance *>(storage(instance));
	setStorage(instance, nullptr);
}

ComponentResult CurveCodec::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	info = CodecInfo();
	info.typeName = "Curve";
	info.vendor = MKTAG('a', 'p', 'p', 'l');
	info.formatFlags = kCodecFormatDrawsOver;
	return kNoErr;
}

// The first chunk of a stream may be a hint, 'mind': the depth of the pixels that the shapes need, and in the top bit whether the picture has
// to be made in a buffer of its own
bool CurveCodec::readDepthHint(const IcmFrame &frame, uint &depth, bool &offscreen) {
	depth = 0;
	offscreen = false;
	if (!frame.data || frame.size < 12 || !READ_BE_UINT32(frame.data) || READ_BE_UINT32(frame.data + 4) != kTagDepthHint)
		return false;

	const uint32 value = READ_BE_UINT32(frame.data + 8);
	depth = value & 0x7FFFFFFFu;
	offscreen = (value & 0x80000000u) != 0;
	return true;
}

// The formats that the shapes can be drawn in, best first
void CurveCodec::pixelFormats(const IcmFrame &frame, Common::Array<OSType> &formats) const {
	const OSType destination = frame.destinationFormat;
	Common::Array<OSType> wanted;
	if (_version >= kVersion4_12) {
		// One format: the one of the destination, made greater by the hint or by the accuracy and the mode of the transfer
		OSType format = destination;
		uint depth;
		bool offscreen;
		if (readDepthHint(frame, depth, offscreen) && pixelFormatDepth(format, _version) < depth) {
			if (depth == 16)
				format = kPixel16LE555;
			else if (depth == 32)
				format = kPixel32BGRA;
			else
				format = depth;
		}

		if (frame.accuracy > 0x200 && format != kPixel16LE555 && format != kPixel32BGRA)
			format = kPixel16LE555;

		const uint16 mode = frame.mode.mode & 0xFFBF;
		if (mode >= kModeStraightAlpha && mode <= kModeStraightAlphaBlend)
			format = kPixel32BGRA;

		wanted.push_back(format);
	} else {
		// The formats of the destination first, then the other direct ones
		switch (destination) {
		case kPixel16BE555:
		case kPixel16LE555:
		case kPixel16LE565:
			buildRgbFormatList(16, destination, wanted);
			buildRgbFormatList(32, 0, wanted);
			break;
		case kPixel32ARGB:
		case kPixel32ABGR:
		case kPixel32BGRA:
		case kPixel32RGBA:
			buildRgbFormatList(32, destination, wanted);
			buildRgbFormatList(16, 0, wanted);
			break;
		case kPixel8Indexed:
			wanted.push_back(kPixel8Indexed);
			buildRgbFormatList(32, 0, wanted);
			buildRgbFormatList(16, 0, wanted);
			break;
		default:
			buildRgbFormatList(32, 0, wanted);
			buildRgbFormatList(16, 0, wanted);
			break;
		}
	}

	// The shapes are drawn into 32 bit pixels of the order BGRA and 16 bit pixels of the host
	// and in the entries of the colour table of a display of 8 bits
	const bool indexed = frame.palette && frame.paletteSize;
	for (uint i = 0; i < wanted.size(); i++) {
		if (wanted[i] == kPixel32BGRA || wanted[i] == kPixel16LE555 || wanted[i] == kPixel16LE565 || (wanted[i] == kPixel8Indexed && indexed))
			formats.push_back(wanted[i]);
	}

	if (formats.empty())
		formats.push_back(kPixel32BGRA);
}

ComponentResult CurveCodec::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	// The picture is drawn into the destination, at any size that its matrix gives
	wants = CodecWants();
	wants.extendWidth = 0;
	wants.extendHeight = 0;
	wants.bandMin = 1;
	wants.bandInc = 1;
	wants.flags = kIcmCanScale | kIcmCanTransform | kIcmCanRemapColor | kIcmCanShift | kIcmWantsDestinationPixels;
	if (_version >= kVersion4_12) {
		wants.flags |= kIcmCanSrcExtract | kIcmCanClipRectangular;

		// A mask that is a rectangle is a clip of the shapes
		if (frame.mask && frame.mask->isRect())
			wants.flags |= kIcmCanMask;
	} else if (frame.mask && frame.mask->isRect() && frame.sourceRect.top == 0 && frame.sourceRect.left == 0) {
		// Up to 3.0 only a rectangular clip is known, and only for a picture drawn from its first pixel
		wants.flags |= kIcmCanClipRectangular;
	}

	uint depth;
	bool offscreen;
	if (readDepthHint(frame, depth, offscreen) && offscreen)
		wants.flags |= kIcmRequiresOffscreen;

	pixelFormats(frame, wants.pixelFormats);
	return kNoErr;
}

// The matrix of the frame takes the path to the pixels of the port; the destination starts where the image lands in it, or at the
// corner of the surface when the image lands partly outside. A buffer of the codec holds the image as it is: the matrix is for the blit
// that follows.
Matrix CurveCodec::surfaceMatrix(const IcmFrame &frame, Common::Point &origin) {
	Matrix matrix = frame.matrix;
	origin = Common::Point();

	// A frame that has no matrix draws the path as it is
	if (frame.toImageBuffer || (!matrix.m[0][0] && !matrix.m[1][1] && !matrix.m[2][2])) {
		matrixIdentity(matrix);
		return matrix;
	}

	Common::Rect placed = frame.sourceRect;
	if (placed.isEmpty())
		placed = Common::Rect(frame.description->video.width, frame.description->video.height);

	transformRect(matrix, placed);
	origin = Common::Point(placed.left - frame.destinationRect.left + frame.destinationOrigin.x,
		placed.top - frame.destinationRect.top + frame.destinationOrigin.y);
	matrix.m[2][0] -= (Fixed)((uint32)origin.x << 16);
	matrix.m[2][1] -= (Fixed)((uint32)origin.y << 16);
	return matrix;
}

void CurveCodec::drawPath(CurvePainter &painter, const ShapeState &state, const Matrix &matrix, const int32 *clip, const Common::Rect &picture,
		const byte *body, uint32 bodySize) const {
	Common::Array<int32> words;
	for (uint32 i = 0; i + 4 <= bodySize; i += 4)
		words.push_back((int32)READ_BE_UINT32(body + i));

	ShapeFill shape;
	shape.path = words.data();
	shape.words = words.size();
	shape.kind = state.kind;
	shape.matrix = &matrix;
	shape.clip = clip;
	shape.picture = picture;
	shape.color = state.color;
	shape.antialias = state.antialias;
	shape.penSize = state.penSize;
	shape.miterLimit = state.miterLimit;
	shape.join = state.join;
	shape.gradientType = state.gradientType;
	shape.gradientValue = state.gradientType ? state.radius : state.angle;
	shape.centerX = state.centerX;
	shape.centerY = state.centerY;

	// A gradient needs the two stops of a ramp at least
	const bool gradient = state.stops.size() >= state.firstStop + 2;
	shape.hasGradient = gradient;
	painter.setGradient(gradient ? &state.stops : nullptr, state.firstStop, state.gradientType);
	painter.fillShape(shape);
}

ComponentResult CurveCodec::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	if (!frame.destination || !frame.data || !frame.description)
		return kParamErr;

	Graphics::Surface &surface = *frame.destination;
	Common::Point pictureOrigin;
	const Matrix matrix = surfaceMatrix(frame, pictureOrigin);

	// The shapes are cut to the destination, or to the rectangle of the mask
	Common::Rect picture(surface.w, surface.h);
	int32 clipBox[4];
	const int32 *clip = nullptr;
	if (frame.mask && frame.mask->isRect() && !frame.toImageBuffer) {
		Common::Rect box = frame.mask->bounds();
		box.translate(-pictureOrigin.x, -pictureOrigin.y);
		const int extend = _version >= kVersion4_12 ? 0 : 1;
		clipBox[0] = (int32)((uint32)box.left << 16);
		clipBox[1] = (int32)((uint32)box.top << 16);
		clipBox[2] = (int32)((uint32)(box.right - extend) << 16);
		clipBox[3] = (int32)((uint32)(box.bottom - extend) << 16);
		clip = clipBox;
		picture = Common::Rect(box.left, box.top, MAX<int>(box.right - extend, box.left), MAX<int>(box.bottom - extend, box.top));
	}

	// The pairs of 16 bit pixels are counted from the left of the surface that the picture is a part of
	const int32 origin = frame.toImageBuffer ? 0 : frame.destinationOrigin.x;
	const int32 rowOrigin = frame.toImageBuffer ? 0 : frame.destinationOrigin.y;
	IndexedDevice device(_version);
	const bool indexed = surface.format.bytesPerPixel == 1 && frame.palette && frame.paletteSize;
	if (indexed)
		device.setPalette(8, frame.palette, frame.paletteSize);

	CurvePainter painter(_version, surface, picture, frame.destinationFormat == kPixel16LE565, origin, indexed ? &device : nullptr);
	painter.setRowOrigin(rowOrigin);

	// The edges of the shapes of a stream are kept in one buffer: each shape finds in its edges the columns that the shape before it left
	CurveInstance *kept = static_cast<CurveInstance *>(storage(instance));
	Common::Array<int32> edgeMemory;
	painter.setEdgeMemory(kept ? &kept->edgeMemory : &edgeMemory);
	render(painter, frame.data, frame.size, matrix, clip, picture, false);
	completion = 3;
	return kNoErr;
}

// Draw the shapes of a stream; the chunks that set the colours, the gradient, the transfer mode and the fading of the border are not read by a
// test of a point
void CurveCodec::render(CurvePainter &painter, const byte *data, uint32 size, const Matrix &matrix, const int32 *clip, const Common::Rect &picture,
		bool hitTest) const {
	CurveTransfer transfer(_version);

	// Up to 3.0 a transfer mode is there from the start, but it changes nothing until a chunk sets it; later releases have none until a chunk of
	// the full size sets it
	bool hasTransfer = _version < kVersion4_12;
	ShapeState state;
	state.antialias = !hitTest;
	Graphics::PixelFormat format;
	pixelFormatOfTag(kPixel32BGRA, format);

	uint32 offset = 0;
	while (offset + 4 <= size) {
		const uint32 chunk = READ_BE_UINT32(data + offset);
		offset += 4;
		if (chunk < 8 || offset + 4 > size)
			break;

		const uint32 tag = READ_BE_UINT32(data + offset);
		offset += 4;
		const byte *body = data + offset;
		const uint32 bodySize = chunk - 8;
		if (offset + bodySize > size)
			break;

		int32 value = 0;
		switch (tag) {
		case kTagAntialias:
			if (!hitTest && readNumber(body, bodySize, value))
				state.antialias = value != 0;

			break;
		case kTagAngle:
			if (!hitTest && readNumber(body, bodySize, value))
				state.angle = value;

			break;
		case kTagColor:
			if (!hitTest && bodySize >= 8) {
				state.color = format.ARGBToColor((byte)(READ_BE_UINT16(body) >> 8), (byte)(READ_BE_UINT16(body + 2) >> 8),
					(byte)(READ_BE_UINT16(body + 4) >> 8), (byte)(READ_BE_UINT16(body + 6) >> 8));
			}

			break;
		case kTagCap:
			// The ends of the pen are always flat
			break;
		case kTagCenter:
			if (!hitTest && bodySize >= 8) {
				state.centerX = (int32)READ_BE_UINT32(body);
				state.centerY = (int32)READ_BE_UINT32(body + 4);
			}

			break;
		case kTagFill:
			if (readNumber(body, bodySize, value))
				state.kind = value;

			break;
		case kTagGradient:
			// A chunk of a size that cannot hold a ramp takes the gradient away
			if (hitTest)
				break;

			if (chunk <= 0xC)
				state.stops.clear();
			else
				state.firstStop = readRampStops(_version, body, bodySize, state.stops);

			break;
		case kTagGradientType:
			if (!hitTest && readNumber(body, bodySize, value))
				state.gradientType = value;

			break;
		case kTagJoin:
			if (readNumber(body, bodySize, value))
				state.join = value;

			break;
		case kTagMiter:
			if (readNumber(body, bodySize, value))
				state.miterLimit = value;

			break;
		case kTagPath:
			painter.setTransfer(hasTransfer ? &transfer : nullptr);
			drawPath(painter, state, matrix, clip, picture, body, bodySize);
			break;
		case kTagPen:
			if (readNumber(body, bodySize, value))
				state.penSize = value;

			break;
		case kTagRadius:
			if (!hitTest && readNumber(body, bodySize, value))
				state.radius = value;

			break;
		case kTagTransfer:
			if (_version < kVersion4_12) {
				// The record is read to its full size whatever the chunk holds
				if (!hitTest)
					transfer.setup(body, size - offset);
			} else if (hitTest || chunk < kTransferChunkSize) {
				hasTransfer = false;
			} else {
				transfer.setup(body, size - offset);
				hasTransfer = true;
			}

			break;
		default:
			break;
		}

		offset += (chunk - 8 + 3) & ~3u;
	}
}

// Whether a point of the picture is on a shape: the shapes are drawn into one pixel that starts as a colour that none of them has,
// with the point at its corner, and the point is on a shape if a shape changes the pixel
bool CurveCodec::hitTest(const byte *data, uint32 size, int32 x, int32 y) const {
	Graphics::PixelFormat format;
	pixelFormatOfTag(kPixel32BGRA, format);
	Graphics::Surface pixel;
	pixel.create(1, 1, format);
	*static_cast<uint32 *>(pixel.getBasePtr(0, 0)) = 0xFFFFFFFFu;

	Matrix matrix;
	matrixIdentity(matrix);
	matrix.m[2][0] = (Fixed)((uint32)(-x) << 16);
	matrix.m[2][1] = (Fixed)((uint32)(-y) << 16);

	CurvePainter painter(_version, pixel, Common::Rect(1, 1), false, 0, nullptr);
	render(painter, data, size, matrix, nullptr, Common::Rect(1, 1), true);
	const bool hit = *static_cast<uint32 *>(pixel.getBasePtr(0, 0)) != 0xFFFFFFFFu;
	pixel.free();
	return hit;
}

} // End of anonymous namespace

ImageCodec *createCurveCodec(Version version) {
	return new CurveCodec(version);
}

void curveHitPixels(Version version, int width, int height, const byte *data, uint32 size, Common::Array<byte> &alpha) {
	alpha.clear();
	if (width <= 0 || height <= 0)
		return;

	CurveCodec codec(version);
	Common::Array<byte> hits;
	hits.resize((uint)(width * height));
	bool all = true;
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const bool hit = codec.hitTest(data, size, x, y);
			hits[(uint)(y * width + x)] = hit ? 255 : 0;
			all = all && hit;
		}
	}

	if (!all)
		alpha = hits;
}

bool curveHitTest(Version version, const byte *data, uint32 size, int32 x, int32 y) {
	CurveCodec codec(version);
	return codec.hitTest(data, size, x, y);
}

} // End of namespace QuickTimeModern
