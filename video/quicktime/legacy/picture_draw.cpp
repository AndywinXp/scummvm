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

#include "video/quicktime/legacy/picture.h"

#include "common/endian.h"
#include "common/util.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/component/negotiation.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/legacy/picture_decode.h"
#include "video/quicktime/legacy/picture_source.h"
#include "video/quicktime/legacy/video_description.h"

namespace QuickTimeLegacy {

namespace {

const Fixed kScaleOne = 0x10000;
const Fixed kScaleTwo = 0x20000;
const Fixed kMatrixCorner = 0x40000000; // 2.30
const uint32 kMaxFrameBytes = 128u << 20;
const uint32 kMinBandBuffer = 0x20000;
const uint kMaxFrameSide = 32000;

uint32 roundUp(uint32 value, uint32 multiple) {
	return multiple > 1 ? (value + multiple - 1) / multiple * multiple : value;
}

// The MulDiv of Windows: the product is divided and rounded to the nearest, away from zero; a zero
// divisor or a result that does not fit answers -1. 1.1 and 2.01 run on the 16 bit one, whose
// answer is a 16 bit number.
int32 windowsMulDiv(Version version, int32 number, int32 numerator, int32 denominator) {
	int64 result;
	if (denominator == 0) {
		result = -1;
	} else {
		const int64 product = (int64)number * numerator;
		const int64 divisor = denominator;
		const int64 half = (divisor < 0 ? -divisor : divisor) / 2;
		if ((product < 0) != (divisor < 0))
			result = (product - (product < 0 ? -half : half)) / divisor;
		else
			result = (product + (product < 0 ? -half : half)) / divisor;

		if (result > INT32_MAX || result < INT32_MIN)
			result = -1;
	}

	if (version < QuickTime::kVersion2_12)
		return (int16)result;

	return (int32)result;
}

// The 16 bit difference of two coordinates: unsigned in 2.12, signed in the 16 bit releases.
int32 span(Version version, int32 difference) {
	if (version >= QuickTime::kVersion2_12)
		return (uint16)difference;

	return (int16)difference;
}

// The rectangles of the device context are 16 bit numbers.
PictureRect halRect(const PictureRect &rect) {
	return PictureRect((int16)rect.left, (int16)rect.top, (int16)rect.right, (int16)rect.bottom);
}

// A picture that is not at 72 dots per inch is drawn at 72.
void normalizeResolution(Version version, PictureRect &rect, const PictureNode &node) {
	const int32 hRes = node.headerHRes >> 16;
	const int32 vRes = node.headerVRes >> 16;
	rect.left = windowsMulDiv(version, rect.left, 72, hRes);
	rect.right = windowsMulDiv(version, rect.right, 72, hRes);
	rect.top = windowsMulDiv(version, rect.top, 72, vRes);
	rect.bottom = windowsMulDiv(version, rect.bottom, 72, vRes);
}

// Put a rectangle of the picture into the destination rectangle: it is scaled by the ratio of the
// destination to the frame of the picture, and moved to the place that its offset has in the frame.
// The sizes are 16 bit numbers; 1.1 takes the destination as inclusive; the growth is halved by an
// unsigned shift in 1.1 and 2.01 (a rectangle that shrinks gets a huge growth) and by a division in
// 2.12.
void transformRect(Version version, PictureRect &rect, const PictureRect &destination, const PictureRect &source, const PictureRect &offset) {
	const int32 inclusive = version >= QuickTime::kVersion2_01 ? 0 : 1;
	const int32 destinationWidth = span(version, destination.right - destination.left + inclusive);
	const int32 destinationHeight = span(version, destination.bottom - destination.top + inclusive);
	const int32 sourceWidth = span(version, source.right - source.left);
	const int32 sourceHeight = span(version, source.bottom - source.top);
	const int32 rectWidth = span(version, rect.right - rect.left);
	const int32 rectHeight = span(version, rect.bottom - rect.top);
	int32 growHeight = windowsMulDiv(version, destinationHeight, rectHeight, sourceHeight) - rectHeight;
	int32 growWidth = windowsMulDiv(version, destinationWidth, rectWidth, sourceWidth) - rectWidth;

	if (version >= QuickTime::kVersion2_12) {
		growHeight /= 2;
		growWidth /= 2;
	} else {
		growHeight = (int16)((uint16)growHeight >> 1);
		growWidth = (int16)((uint16)growWidth >> 1);
	}

	rect.inflate(growWidth, growHeight);
	rect.offset(-rect.left, -rect.top);
	rect.offset(destination.left, destination.top);

	const int32 offsetY = windowsMulDiv(version, offset.top, destinationHeight, sourceHeight);
	const int32 offsetX = windowsMulDiv(version, offset.left, destinationWidth, sourceWidth);
	rect.offset(offsetX, offsetY);
}

/**
 * The device context that a picture is drawn into: the window, the area that
 * drawing is allowed in, the rectangles that fills leave alone and the origin of
 * the coordinates.
 *
 * A rectangle that is cut out of the clip leaves a smaller clip when it spans the
 * whole width or height of the clip; any other cut is kept, up to 16 of them,
 * and only fills honour it.
 */
class FrameContext {
public:
	FrameContext(Graphics::Surface &window, const QuickTime::DisplayModel &display)
		: _window(window), _display(display), _clip(0, 0, window.w, window.h), _viewportX(0), _viewportY(0), _excludedCount(0), _depth(0) {}

	const PictureRect &clip() const { return _clip; }

	// The state is kept up to eight times.
	int16 saveState() {
		if (_depth >= 8)
			return 0;

		_saved[_depth].clip = _clip;
		_saved[_depth].viewportX = _viewportX;
		_saved[_depth].viewportY = _viewportY;
		_saved[_depth].excludedCount = _excludedCount;
		_depth++;
		return (int16)_depth;
	}

	void restoreState(int16 state) {
		if (state <= 0 || state - 1 >= _depth)
			return;

		const int index = state - 1;
		_clip = _saved[index].clip;
		_viewportX = _saved[index].viewportX;
		_viewportY = _saved[index].viewportY;
		_excludedCount = _saved[index].excludedCount;
		_depth = index;
	}

	void setViewport(int16 x, int16 y) {
		_viewportX = x;
		_viewportY = y;
	}

	void intersectClip(const PictureRect &rect) {
		PictureRect cut((int16)(rect.left + _viewportX), (int16)(rect.top + _viewportY), (int16)(rect.right + _viewportX),
				(int16)(rect.bottom + _viewportY));
		cut.left = MAX(cut.left, _clip.left);
		cut.top = MAX(cut.top, _clip.top);
		cut.right = MIN(cut.right, _clip.right);
		cut.bottom = MIN(cut.bottom, _clip.bottom);

		if (cut.right <= cut.left || cut.bottom <= cut.top) {
			_clip.left = _clip.right = cut.left;
			_clip.top = _clip.bottom = cut.top;
			return;
		}

		_clip = cut;
	}

	void excludeClip(const PictureRect &rect) {
		const PictureRect x((int16)(rect.left + _viewportX), (int16)(rect.top + _viewportY), (int16)(rect.right + _viewportX),
				(int16)(rect.bottom + _viewportY));
		if (x.right <= x.left || x.bottom <= x.top || x.left >= _clip.right || x.right <= _clip.left || x.top >= _clip.bottom || x.bottom <= _clip.top)
			return;

		const bool coversWidth = x.left <= _clip.left && x.right >= _clip.right;
		const bool coversHeight = x.top <= _clip.top && x.bottom >= _clip.bottom;
		if (coversWidth && coversHeight) {
			_clip.right = _clip.left;
			_clip.bottom = _clip.top;
			return;
		}

		if (coversHeight && _excludedCount == 0) {
			if (x.left <= _clip.left)
				_clip.left = x.right;
			else if (x.right >= _clip.right)
				_clip.right = x.left;
			else
				addExclusion(x);

			return;
		}

		if (coversWidth && _excludedCount == 0) {
			if (x.top <= _clip.top)
				_clip.top = x.bottom;
			else if (x.bottom >= _clip.bottom)
				_clip.bottom = x.top;
			else
				addExclusion(x);

			return;
		}

		addExclusion(x);
	}

	// FillRect takes the rectangle as it is; PatBlt moves it by the origin.
	void fillRect(const PictureRect &rect, uint32 rgb, bool useViewport) {
		PictureRect r = rect;
		if (useViewport) {
			r.left = (int16)(r.left + _viewportX);
			r.right = (int16)(r.right + _viewportX);
			r.top = (int16)(r.top + _viewportY);
			r.bottom = (int16)(r.bottom + _viewportY);
		}

		r.left = MAX(r.left, _clip.left);
		r.top = MAX(r.top, _clip.top);
		r.right = MIN(r.right, _clip.right);
		r.bottom = MIN(r.bottom, _clip.bottom);
		if (r.right <= r.left || r.bottom <= r.top)
			return;

		const uint32 color = pixelOf(rgb);
		for (int y = r.top; y < r.bottom; y++) {
			for (int x = r.left; x < r.right; x++) {
				if (!isExcluded(x, y))
					put(x, y, color);
			}
		}
	}

	// Copy an image onto the window at a place; only the clip limits it.
	void blit(const Graphics::Surface &image, int left, int top) {
		for (int y = 0; y < image.h; y++) {
			const int wy = top + y;
			if (wy < _clip.top || wy >= _clip.bottom)
				continue;

			for (int x = 0; x < image.w; x++) {
				const int wx = left + x;
				if (wx < _clip.left || wx >= _clip.right)
					continue;

				put(wx, wy, getPixel(image, x, y));
			}
		}
	}

	int16 viewportX() const { return _viewportX; }
	int16 viewportY() const { return _viewportY; }

private:
	struct State {
		PictureRect clip;
		int16 viewportX;
		int16 viewportY;
		int excludedCount;
	};

	void addExclusion(const PictureRect &rect) {
		if (_excludedCount >= 16)
			return;

		_excluded[_excludedCount++] = rect;
	}

	bool isExcluded(int x, int y) const {
		for (int i = 0; i < _excludedCount; i++) {
			const PictureRect &e = _excluded[i];
			if (x >= e.left && x < e.right && y >= e.top && y < e.bottom)
				return true;
		}

		return false;
	}

	// A color of the window in its own format: the palette entry that is nearest for an indexed
	// one.
	uint32 pixelOf(uint32 rgb) const {
		const byte red = (byte)(rgb >> 16);
		const byte green = (byte)(rgb >> 8);
		const byte blue = (byte)rgb;

		if (!_display.isIndexed())
			return _display.format.RGBToColor(red, green, blue);

		uint32 best = 0;
		uint32 bestDistance = 0xFFFFFFFFu;
		for (uint i = 0; i < _display.paletteSize(); i++) {
			const int dr = _display.palette[i * 3] - red;
			const int dg = _display.palette[i * 3 + 1] - green;
			const int db = _display.palette[i * 3 + 2] - blue;
			const uint32 distance = (uint32)(dr * dr + dg * dg + db * db);
			if (distance < bestDistance) {
				bestDistance = distance;
				best = i;
			}
		}

		return best;
	}

	static uint32 getPixel(const Graphics::Surface &surface, int x, int y) {
		const byte *p = static_cast<const byte *>(surface.getBasePtr(x, y));
		switch (surface.format.bytesPerPixel) {
		case 1:
			return *p;
		case 2:
			return *reinterpret_cast<const uint16 *>(p);
		case 3:
			return READ_UINT24(p);
		default:
			return *reinterpret_cast<const uint32 *>(p);
		}
	}

	void put(int x, int y, uint32 color) {
		byte *p = static_cast<byte *>(_window.getBasePtr(x, y));
		switch (_window.format.bytesPerPixel) {
		case 1:
			*p = (byte)color;
			break;
		case 2:
			*reinterpret_cast<uint16 *>(p) = (uint16)color;
			break;
		case 3:
			WRITE_UINT24(p, color);
			break;
		default:
			*reinterpret_cast<uint32 *>(p) = color;
			break;
		}
	}

	Graphics::Surface &_window;
	const QuickTime::DisplayModel &_display;
	PictureRect _clip;
	int16 _viewportX;
	int16 _viewportY;
	PictureRect _excluded[16];
	int _excludedCount;
	State _saved[8];
	int _depth;
};

/**
 * Draws the nodes of a picture into a window the way the original did: each
 * node goes through the decompressor of its codec and is stretched to its
 * place.
 */
class PictureDrawer {
public:
	PictureDrawer(PictureHost &host, Graphics::Surface &window, const QuickTime::DisplayModel &display)
		: _host(host), _version(host.version()), _display(display), _context(window, display), _converter(display, host.version()),
		_previousBottom(0), _previousRight(0) {}

	FrameContext &context() { return _context; }

	int32 drawNode(const PictureRect &destination, const PictureNode &node, int sequenceIndex);

private:
	int32 drawImage(const PictureNode &node, const PictureRect &target, bool &allocated);
	int32 renderImage(const PictureNode &node, VideoDescription &description, const PictureRect &target, bool &allocated);
	int32 decodeBands(const PictureNode &node, VideoDescription &description, const QuickTime::DecompressRequest &request,
			Graphics::ManagedSurface &frame, Graphics::ManagedSurface &drawn);
	void presentBand(const PictureNode &node, VideoDescription &description, Graphics::ManagedSurface &frame,
			Graphics::ManagedSurface &drawn, int top, int bottom);

	PictureHost &_host;
	Version _version;
	const QuickTime::DisplayModel &_display;
	FrameContext _context;
	QuickTime::FrameConverter _converter;
	int32 _previousBottom;
	int32 _previousRight;
};

// Decode the image in bands and present each as it is decoded, as the video track does: the rows of
// the destination that a band takes are rounded on their own, so the stretch of a band is not that
// of the whole image. Draw the rows of a band of the decoded image into the surface of the target.
// The rows of the target that a band takes are rounded on their own, so the stretch of a band is
// not that of the whole image; an image that is decoded whole is one band.
void PictureDrawer::presentBand(const PictureNode &node, VideoDescription &description, Graphics::ManagedSurface &frame,
		Graphics::ManagedSurface &drawn, int top, int bottom) {
	const int width = node.width;
	const int height = node.height;
	QuickTime::SourceInfo info;
	info.palette = description.palette();
	info.paletteSize = description.paletteSize();
	info.depth = MIN<uint8>(description.dataDepth(), 8);

	const Graphics::Surface image = frame.getSubArea(Common::Rect(width, height));
	if (drawn.w == width && drawn.h == height) {
		Graphics::Surface view = drawn.getSubArea(Common::Rect(drawn.w, drawn.h));
		_converter.convert(image, info, view, top, bottom);
		return;
	}

	const uint32 scale = ((uint32)drawn.h << 16) / height;
	const Common::Rect part(0, (int)((scale * (uint32)top + 0x8000) >> 16), drawn.w, (int)((scale * (uint32)bottom + 0x8000) >> 16));
	_converter.convertScaled(image, Common::Rect(0, top, width, bottom), info, *drawn.surfacePtr(), part);
}

int32 PictureDrawer::decodeBands(const PictureNode &node, VideoDescription &description, const QuickTime::DecompressRequest &request,
		Graphics::ManagedSurface &frame, Graphics::ManagedSurface &drawn) {
	const QuickTime::CodecCapabilities &capabilities = description.choice().capabilities;
	const uint32 width = node.width;
	const uint32 height = node.height;
	const uint32 wanted = capabilities.wantedPixelSize;
	const uint32 increment = MAX<uint32>(capabilities.bandIncrement, 1);

	uint32 bandRows = height;
	if (capabilities.bandMinimum < height && (wanted >> 3) != 0) {
		const bool packed24 = _version >= QuickTime::kVersion2_01 ? wanted == 24 : description.dataDepth() == 24;
		const uint32 rowBytes = roundUp((wanted * width + 7) >> 3, packed24 ? 1 : 4);
		const uint32 extendHeight = MAX<uint32>(capabilities.extendHeight, 1);
		const uint32 frameBytes = rowBytes * roundUp(height, extendHeight) + capabilities.extendWidth + 4;
		uint32 bufferBytes = frameBytes;
		if (frameBytes > kMinBandBuffer)
			bufferBytes = MAX<uint32>(kMinBandBuffer, capabilities.extendWidth + rowBytes * capabilities.bandMinimum + 4);

		bandRows = bufferBytes / (width * (wanted >> 3));
		if (bandRows < height)
			bandRows = MAX<uint32>(bandRows - bandRows % increment, 1);
		else
			bandRows = height;
	}

	QuickTime::DecompressRequest band = request;
	uint32 top = 0;
	while (top < height) {
		const uint32 bottom = MIN<uint32>(top + bandRows, height);
		band.startRow = (int32)top;
		band.stopRow = (int32)bottom;
		band.firstBand = top == 0;
		const QuickTime::ComponentResult result = QuickTime::callDecompressBand(_host.components(), description.choice().instance, band);
		if (result != QuickTime::kNoErr)
			return result;

		presentBand(node, description, frame, drawn, (int)top, (int)bottom);
		top = bottom;
	}

	return QuickTime::kNoErr;
}

// Decode the image of a node and draw it into the target rectangle of the window. The decompressor
// writes its own layout (raw output), or the layout of the display (bitmap output) when the image
// is not scaled or is exactly doubled in 1.1 and 2.01.
int32 PictureDrawer::renderImage(const PictureNode &node, VideoDescription &description, const PictureRect &target, bool &allocated) {
	const int width = node.width;
	const int height = node.height;
	const uint16 targetWidth = (uint16)(target.right - target.left);
	const uint16 targetHeight = (uint16)(target.bottom - target.top);

	if (width == 0 || height == 0)
		return kInternalQuickTimeError;

	int scaling;
	if (targetWidth == width && targetHeight == height)
		scaling = 1;
	else if (2 * width != targetWidth || 2 * height != targetHeight)
		scaling = 3;
	else
		scaling = 2;

	const bool forceRaw = _version >= QuickTime::kVersion2_12;
	const uint8 bitmapType = bitmapTypeOf(_display, _version);
	Fixed scale = kScaleOne;
	if (scaling == 2)
		scale = kScaleTwo;

	QuickTime::Matrix matrix;
	memset(&matrix, 0, sizeof(matrix));
	matrix.m[0][0] = scale;
	matrix.m[1][1] = scale;
	matrix.m[2][2] = kMatrixCorner;

	QuickTime::DecompressRequest query;
	query.width = description.width();
	query.height = description.height();
	query.depth = description.depth();
	query.palette = description.palette();
	query.paletteSize = (uint16)description.paletteSize();
	query.sourceRect = Common::Rect(width, height);
	query.destRect = Common::Rect(targetWidth, targetHeight);
	query.matrix = (_version >= QuickTime::kVersion2_12 || scaling == 2) ? &matrix : nullptr;
	query.bitmapType = bitmapType;
	query.outputType = (forceRaw || scaling == 3) ? QuickTime::kOutputRaw : QuickTime::kOutputBitmap;
	query.converter = &_converter;
	query.dither = _converter.ditherTable();
	query.sequenceId = 1;

	QuickTime::DecompressorChoice &choice = description.choice();
	const QuickTime::ComponentResult found = QuickTime::findBestDecompressor(_host.components(), _version, description.codec(), bitmapType, query, choice);
	if (found == QuickTime::kCantOpenHandler) {
		allocated = false;
		return kInternalQuickTimeError;
	}

	if (found != QuickTime::kNoErr)
		return found;

	enum {
		kRaw,
		kBitmap
	} path;
	uint frameWidth, frameHeight;
	Graphics::PixelFormat format;
	if (choice.outputType == QuickTime::kOutputBitmap && scaling != 3) {
		frameWidth = targetWidth;
		frameHeight = targetHeight;
		format = _display.frameFormat();
		path = kBitmap;
	} else if (choice.outputType == QuickTime::kOutputRaw) {
		frameWidth = width;
		frameHeight = height;
		format = rawFormatOf(choice.capabilities.wantedPixelSize);
		path = kRaw;
	} else {
		return kInternalQuickTimeError;
	}

	frameWidth += choice.capabilities.extendWidth;
	frameHeight += choice.capabilities.extendHeight;
	if (frameWidth > kMaxFrameSide || frameHeight > kMaxFrameSide || frameWidth * frameHeight * format.bytesPerPixel > kMaxFrameBytes)
		return kInsufficientMemory;

	Graphics::ManagedSurface frame;
	frame.create(frameWidth, frameHeight, format);

	QuickTime::DecompressRequest request = query;
	request.bitmapType = bitmapType;
	request.outputType = choice.outputType;
	request.compressed = node.data.empty() ? nullptr : node.data.data();
	request.compressedSize = node.dataSize;
	request.frameNumber = 1;
	request.startRow = 0;
	request.stopRow = height;
	request.firstBand = true;
	request.destination = frame.surfacePtr();

	// The window of the node: what is drawn lands in a surface the size of the target and is copied
	// to the window within the clip.
	Graphics::ManagedSurface drawn;
	drawn.create(targetWidth, targetHeight, _display.frameFormat());

	if (path == kBitmap) {
		const QuickTime::ComponentResult result = QuickTime::callDecompressBand(_host.components(), choice.instance, request);
		if (result != QuickTime::kNoErr)
			return result;

		const Graphics::Surface image = frame.getSubArea(Common::Rect(targetWidth, targetHeight));
		_context.blit(image, target.left, target.top);
		return QuickTime::kNoErr;
	}

	const QuickTime::ComponentResult decoded = decodeBands(node, description, request, frame, drawn);
	if (decoded != QuickTime::kNoErr)
		return decoded;

	_context.blit(*drawn.surfacePtr(), target.left, target.top);
	return QuickTime::kNoErr;
}

// Make the decompressor of the description of a node and draw the image of the node into the target
// rectangle.
int32 PictureDrawer::drawImage(const PictureNode &node, const PictureRect &target, bool &allocated) {
	QuickTime::SampleDescription entry;
	describeNode(node, entry);

	VideoDescription description(_host.components(), entry, nullptr);
	allocated = description.isValid() && node.width != 0 && node.height != 0;
	if (!allocated)
		return kInternalQuickTimeError;

	_context.intersectClip(halRect(target));
	_context.setViewport((int16)target.left, (int16)target.top);
	return renderImage(node, description, target, allocated);
}

// Draw one node: the place of the image in the destination, the solid rectangle behind it when the
// node has one, and the image. The rectangle that the node covers is cut out of the clip, so that
// the next node does not draw over it and the fill at the end of the picture leaves it alone.
int32 PictureDrawer::drawNode(const PictureRect &destination, const PictureNode &node, int sequenceIndex) {
	const bool quickTime2 = _version >= QuickTime::kVersion2_01;
	PictureRect rect = node.sourceRect;
	PictureRect original = node.sourceRect;
	PictureRect background = node.backgroundRect;

	if (node.headerVersionOpcode == 0xFFFE)
		normalizeResolution(_version, rect, node);

	original = rect;
	transformRect(_version, rect, destination, node.pictureFrame, original);

	if (!quickTime2) {
		// 1.1 has no solid rectangles: a node that starts where the one before ended is moved down
		// to its bottom.
		if (sequenceIndex != 0 && _previousRight == rect.right && _previousRight != 0)
			rect.top = _previousBottom;

		_previousBottom = rect.bottom;
		_previousRight = rect.right;

		const PictureRect target = rect;
		const int16 saved = _context.saveState();
		bool allocated = true;
		const int32 result = drawImage(node, target, allocated);
		if (!allocated) {
			_host.setError(result);
			return result;
		}

		_context.restoreState(saved);
		_context.excludeClip(halRect(rect));
		_host.setError(result);
		return result;
	}

	const PictureRect target = rect;
	const int16 saved = _context.saveState();
	if (!node.backgroundRect.isEmpty()) {
		transformRect(_version, background, destination, node.pictureFrame, node.backgroundRect);
		if (sequenceIndex != 0 && _previousRight == background.right && _previousRight != 0)
			background.top = _previousBottom;

		const PictureRect clip = halRect(background);
		_context.intersectClip(clip);
		const uint32 color = node.backgroundColor;
		_context.fillRect(clip, ((color & 0xFF) << 16) | (color & 0xFF00) | ((color >> 16) & 0xFF), false);
	}

	_previousBottom = rect.bottom;
	_previousRight = rect.right;

	int32 result = 0;
	if ((int32)node.sourceSize > 0) {
		bool allocated = true;
		result = drawImage(node, target, allocated);
		if (!allocated) {
			_host.setError(result);
			return result;
		}
	}

	_context.restoreState(saved);
	if (node.backgroundRect.isEmpty())
		_context.excludeClip(halRect(rect));
	else
		_context.excludeClip(halRect(background));

	_host.setError(result);
	return result;
}

} // End of anonymous namespace

int32 Picture::draw(Graphics::Surface &window, const QuickTime::DisplayModel &display, const PictureRect &destination) const {
	PictureDrawer drawer(_host, window, display);
	Common::Array<PictureNode> nodes;
	const Version version = _host.version();
	const int16 saved = drawer.context().saveState();

	if (saved == 0) {
		const int32 error = pictureErrorCode(version, kPictureBadDisplayContext);
		_host.setError(error);
		return error;
	}

	const int32 built = buildNodes(nodes);
	if (built != 0) {
		drawer.context().restoreState(saved);
		return built;
	}

	int32 error = 0;
	for (uint i = 0; i < nodes.size() && error == 0; i++)
		error = drawer.drawNode(destination, nodes[i], (int)i);

	// What no image covers is painted white.
	drawer.context().fillRect(halRect(destination), 0xFFFFFF, true);
	drawer.context().restoreState(saved);
	_host.setError(error);
	return error;
}

} // End of namespace QuickTimeLegacy
