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

#include "video/quicktime/modern/sprite_world.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/indexed_tables.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// A run of count bits from the lowest one
uint32 bitRun(int count) {
	if (count <= 0)
		return 0;

	return count >= 32 ? 0xFFFFFFFFu : (1u << count) - 1;
}

int clampCell(int cell) {
	return CLIP<int>(cell, 0, 31);
}

// The bits of the cells first to last, the first cell being the highest bit
uint32 cellBits(int first, int last) {
	if (last < first)
		return 0;

	return bitRun(last - first + 1) << (31 - last);
}

// The colour of a picture of indexes that is the nearest to a colour of 16 bits for each of the
// three primaries
uint32 nearestIndex(const byte *palette, uint colors, const uint16 *color) {
	uint32 best = 0;
	uint32 bestDistance = 0xFFFFFFFFu;
	for (uint i = 0; i < colors; i++) {
		const int red = (color[0] >> 8) - palette[i * 3];
		const int green = (color[1] >> 8) - palette[i * 3 + 1];
		const int blue = (color[2] >> 8) - palette[i * 3 + 2];
		const uint32 distance = (uint32)(red * red + green * green + blue * blue);
		if (distance < bestDistance) {
			bestDistance = distance;
			best = i;
		}
	}

	return best;
}

} // End of anonymous namespace

SpriteDirtyMap::SpriteDirtyMap() : _width(0), _height(0), _cellSize(16), _shift(4), _rowCount(0) {
	clear();
}

void SpriteDirtyMap::setup(int width, int height) {
	_width = width;
	_height = height;

	// The cells are as small as they can be with 32 of them along the longer side
	_shift = 4;
	_cellSize = 16;
	const int extent = MAX(width, height);
	while (32 * _cellSize < extent) {
		_cellSize *= 2;
		_shift++;
	}

	_rowCount = (height + _cellSize - 1) / _cellSize;
	clear();
	_picture = maskForRect(Common::Rect(0, 0, width, height));
}

void SpriteDirtyMap::clear() {
	for (uint i = 0; i < ARRAYSIZE(_rows); i++)
		_rows[i] = 0;
}

SpriteDirtyMap::Mask SpriteDirtyMap::maskForRect(const Common::Rect &rect) const {
	Mask mask;
	const int left = clampCell(rect.left >> _shift);
	const int top = clampCell(rect.top >> _shift);
	const int right = clampCell((MIN<int>(rect.right, _width) - 1) >> _shift);
	const int bottom = clampCell((MIN<int>(rect.bottom, _height) - 1) >> _shift);

	mask.columns = cellBits(left, right);
	mask.rows = cellBits(top, bottom);
	return mask;
}

SpriteDirtyMap::Mask SpriteDirtyMap::maskForImage(int width, int height, const Matrix &matrix) const {
	int left, top, right, bottom;

	if (matrixType(matrix) >= kMatrixScale) {
		Common::Rect rect(0, 0, width, height);
		transformRect(matrix, rect);
		left = rect.left >> _shift;
		top = rect.top >> _shift;
		right = (rect.right - 1) >> _shift;
		bottom = (rect.bottom - 1) >> _shift;
	} else {
		// A sprite that is moved only: the cell of its corner, and the cell that its far edges
		// reach, the edge that goes off the picture counting as the edge of the picture. The far
		// edge is taken a sixteenth of a pixel on.
		const int x = matrix.m[2][0];
		const int y = matrix.m[2][1];
		left = (x >> 16) >> _shift;
		top = (y >> 16) >> _shift;

		int edgeX = width + ((x + 4096) >> 16);
		int edgeY = height + ((y + 4096) >> 16);
		edgeX = MIN(edgeX, _width);
		edgeY = MIN(edgeY, _height);
		right = edgeX >> _shift;
		bottom = edgeY >> _shift;
	}

	Mask mask;
	mask.columns = cellBits(clampCell(left), clampCell(right));
	mask.rows = cellBits(clampCell(top), clampCell(bottom));
	return mask;
}

void SpriteDirtyMap::merge(const Mask &mask) {
	const uint32 columns = mask.columns & _picture.columns;
	uint32 rows = mask.rows & _picture.rows;

	for (int row = 0; row < _rowCount; row++) {
		if (rows & 0x80000000u)
			_rows[row] |= columns;

		rows <<= 1;
	}
}

bool SpriteDirtyMap::intersects(const Mask &mask) const {
	const uint32 columns = mask.columns & _picture.columns;
	uint32 rows = _picture.rows & mask.rows;

	for (int row = 0; row < _rowCount; row++) {
		if ((rows & 0x80000000u) && (columns & _rows[row]))
			return true;

		rows <<= 1;
	}

	return false;
}

void SpriteDirtyMap::rectangles(Common::Array<Common::Rect> &rects) const {
	for (int row = 0; row < _rowCount; row++) {
		const uint32 bits = _rows[row];
		int column = 0;

		while (column < 32) {
			if (!(bits & (0x80000000u >> column))) {
				column++;
				continue;
			}

			int end = column;
			while (end + 1 < 32 && (bits & (0x80000000u >> (end + 1))))
				end++;

			Common::Rect cells(column * _cellSize, row * _cellSize, MIN((end + 1) * _cellSize, _width), MIN((row + 1) * _cellSize, _height));
			if (!cells.isEmpty())
				rects.push_back(cells);

			column = end + 1;
		}
	}
}

Sprite::Sprite() : _visible(false), _background(false), _imageChanged(true), _transformed(false), _layer(0) {
	matrixIdentity(_matrix);
	_mode.mode = kModeDitherCopy;
}

SpriteWorld::SpriteWorld(Compositor &compositor, ImageCodecManager &icm, int width, int height, const uint16 *background, bool hasBackgroundSprites,
		bool widePicture, bool highColorPicture, bool atDisplayDepth, bool displayColors)
		: _compositor(compositor), _icm(icm), _width(width), _height(height), _picture(nullptr), _backgroundPicture(nullptr), _orderValid(false),
		  _dirty(false), _invisible(false), _hitNeedsCodec(false), _hitTrueColor(true),
		  _plain32(widePicture && compositor.display().depth != 32), _indexed(compositor.display().isIndexed() && !widePicture && !highColorPicture),
		  _systemColors(_indexed && compositor.display().depth < 8 && !atDisplayDepth && !displayColors), _copiesNothing(_indexed && atDisplayDepth),
		  _pictureCopied(false), _worldColors(0), _worldDepth(0) {
	// A display of fewer than 8 bits has the pictures of its sprites in indexes of 8 bits into the palette of 256 colours of the system
	if (_systemColors)
		memcpy(_systemPalette, defaultIndexedPalette(8), sizeof(_systemPalette));

	_worldColors = _systemColors ? 256 : compositor.display().paletteSize();
	_worldDepth = _systemColors || (_indexed && displayColors) ? 8 : compositor.display().depth;

	_background[0] = background[0];
	_background[1] = background[1];
	_background[2] = background[2];

	const Common::Rect bounds(MAX(width, 0), MAX(height, 0));
	// a display of 24 bits has the pictures of its sprites in pixels of 32 bits
	const bool pixels32 = widePicture || compositor.display().depth == 24;
	const Graphics::PixelFormat format = pixels32 ? DisplayModel::truecolor32().frameFormat() :
		highColorPicture ? DisplayModel::forDepth(15).frameFormat() : compositor.display().frameFormat();
	_picture = compositor.newLayer(bounds, format);
	_picture->setDisplayOrder(!widePicture);
	if (_indexed)
		_picture->setPalette(_systemColors ? _systemPalette : compositor.palette(), _worldColors, 0);

	if (hasBackgroundSprites) {
		_backgroundPicture = compositor.newLayer(bounds, format);
		if (_indexed)
			_backgroundPicture->setPalette(_systemColors ? _systemPalette : compositor.palette(), _worldColors, 0);

		paintBackground(_backgroundPicture, bounds);
	}

	_map.setup(width, height);
	invalidate();
}

SpriteWorld::~SpriteWorld() {
	disposeAllSprites();

	if (_backgroundPicture)
		_compositor.releaseLayer(_backgroundPicture);

	if (_picture)
		_compositor.releaseLayer(_picture);
}

IcmDestination SpriteWorld::destinationOf(Layer *layer) const {
	IcmDestination destination;
	destination.plain32 = _plain32;
	destination.surface = layer->surface().surfacePtr();
	destination.rect = Common::Rect(_width, _height);

	if (_indexed) {
		destination.palette = layer->palette();
		destination.paletteSize = _worldColors;
		destination.depth = _worldDepth;
	}

	return destination;
}

void SpriteWorld::paintBackground(Layer *layer, const Common::Rect &area) {
	Common::Rect visible = area;
	visible.clip(Common::Rect(layer->surface().w, layer->surface().h));
	if (visible.isEmpty())
		return;

	const Graphics::PixelFormat &format = layer->surface().format;
	uint32 color;
	if (format.bytesPerPixel == 1)
		color = nearestIndex(layer->palette(), _worldColors, _background);
	else
		color = format.RGBToColor((byte)(_background[0] >> 8), (byte)(_background[1] >> 8), (byte)(_background[2] >> 8));

	// The fill of the picture comes out with the two bytes of a pixel of 16 bits swapped; the background
	// picture of the sprites of the background layer is painted by the handler and comes out right
	if (format.bytesPerPixel == 2 && layer != _backgroundPicture)
		color = (uint32)SWAP_BYTES_16((uint16)color);

	fillRect(TransferTarget(*layer->surface().surfacePtr()), visible, color);
}

void SpriteWorld::restoreCells(const Common::Rect &area) {
	if (_backgroundPicture)
		_picture->surface().surfacePtr()->copyRectToSurface(*_backgroundPicture->surface().surfacePtr(), area.left, area.top, area);
	else
		paintBackground(_picture, area);
}

void SpriteWorld::markDirty(const Sprite *sprite) {
	_map.merge(sprite->_cells);
	_dirty = true;
}

void SpriteWorld::updateMask(Sprite *sprite) {
	if (!sprite->_image)
		return;

	sprite->_cells = _map.maskForImage(sprite->_image->description.video.width, sprite->_image->description.video.height, sprite->_matrix);
}

void SpriteWorld::closeSequence(Sprite *sprite) {
	sprite->_sequence.reset();
	sprite->_sequenceImage.reset();
}

bool SpriteWorld::openSequence(Sprite *sprite) {
	closeSequence(sprite);

	if (!sprite->_image || !sprite->_image->ready)
		return false;

	Layer *target = sprite->_background ? _backgroundPicture : _picture;
	if (!target)
		return false;

	ComponentResult error = kNoErr;
	DecompressionSequence *sequence = _icm.beginSequence(sprite->_image->description, destinationOf(target), _compositor, error);
	if (!sequence)
		return false;

	sequence->setMatrix(sprite->_matrix);
	sequence->setTransferMode(sprite->_mode);

	// the pixels that the data skips are left as they are; the image shows only the rest
	if (!sprite->_image->coverage.isEmpty())
		sequence->setMatte(&sprite->_image->coverage);

	// the sequence keeps looking at the description of the image that it was made for
	sprite->_sequenceImage = sprite->_image;
	sprite->_sequence.reset(sequence);
	return true;
}

Sprite *SpriteWorld::newSprite(const SpriteImagePtr &image, const Matrix &matrix, bool visible, int16 layer, const GraphicsMode &mode) {
	Sprite *sprite = new Sprite();
	sprite->_image = image;
	sprite->_matrix = matrix;
	sprite->_transformed = matrixType(matrix) >= kMatrixScale;
	sprite->_visible = visible;
	sprite->_layer = layer;
	sprite->_mode = mode;
	sprite->_background = layer == kBackgroundSpriteLayer;

	if (image)
		openSequence(sprite);

	_sprites.push_back(sprite);
	_orderValid = false;

	updateMask(sprite);
	markDirty(sprite);

	if (sprite->_background)
		drawBackgroundSprite(sprite);

	return sprite;
}

void SpriteWorld::disposeSprite(Sprite *sprite) {
	for (uint i = 0; i < _sprites.size(); i++) {
		if (_sprites[i] == sprite) {
			_sprites.remove_at(i);
			break;
		}
	}

	for (uint i = 0; i < _updating.size(); i++) {
		if (_updating[i] == sprite) {
			_updating.remove_at(i);
			break;
		}
	}

	_orderValid = false;
	markDirty(sprite);
	delete sprite;
}

void SpriteWorld::disposeAllSprites() {
	while (!_sprites.empty())
		disposeSprite(_sprites[0]);
}

void SpriteWorld::setMatrix(Sprite *sprite, const Matrix &matrix) {
	if (matrixEqual(sprite->_matrix, matrix))
		return;

	if (sprite->_sequence)
		markDirty(sprite);

	sprite->_matrix = matrix;
	sprite->_transformed = matrixType(matrix) >= kMatrixScale;

	if (sprite->_sequence) {
		sprite->_imageChanged = true;
		updateMask(sprite);
		markDirty(sprite);
		sprite->_sequence->setMatrix(matrix);
	}

	if (sprite->_background)
		drawBackgroundSprite(sprite);
}

void SpriteWorld::setImage(Sprite *sprite, const SpriteImagePtr &image) {
	const bool sameCodec = sprite->_sequence && image && image->ready && sprite->_sequence->isEquivalent(image->description);

	markDirty(sprite);
	sprite->_image = image;

	if (!image) {
		closeSequence(sprite);
		return;
	}

	if (!sameCodec) {
		closeSequence(sprite);
		openSequence(sprite);
	} else {
		sprite->_sequence->setMatte(image->coverage.isEmpty() ? nullptr : &image->coverage);
	}

	sprite->_imageChanged = true;
	updateMask(sprite);
	markDirty(sprite);

	if (sprite->_background)
		drawBackgroundSprite(sprite);
}

void SpriteWorld::setVisible(Sprite *sprite, bool visible) {
	if (sprite->_visible == visible)
		return;

	sprite->_visible = visible;
	markDirty(sprite);

	if (sprite->_background)
		drawBackgroundSprite(sprite);
	else if (visible)
		sprite->_imageChanged = true;
}

void SpriteWorld::setLayer(Sprite *sprite, int16 layer) {
	if (sprite->_layer == layer)
		return;

	sprite->_layer = layer;
	_orderValid = false;

	bool redraw = true;
	const bool wasBackground = sprite->_background;
	sprite->_background = layer == kBackgroundSpriteLayer;

	if (wasBackground != sprite->_background) {
		// The sprite is drawn into the other picture now
		closeSequence(sprite);
		if (!openSequence(sprite))
			redraw = false;
		else if (sprite->_background)
			drawBackgroundSprite(sprite);
	}

	if (redraw) {
		sprite->_imageChanged = true;
		markDirty(sprite);
	}
}

void SpriteWorld::setGraphicsMode(Sprite *sprite, const GraphicsMode &mode) {
	sprite->_mode = mode;

	if (sprite->_sequence)
		sprite->_sequence->setTransferMode(mode);

	sprite->_imageChanged = true;
	markDirty(sprite);
}

void SpriteWorld::invalidateSprite(Sprite *sprite) {
	markDirty(sprite);

	if (sprite->_background)
		drawBackgroundSprite(sprite);
}

void SpriteWorld::invalidate(const Common::Rect *area) {
	if (area && area->isEmpty())
		return;

	_map.merge(_map.maskForRect(area ? *area : Common::Rect(_width, _height)));
	_dirty = true;
}

void SpriteWorld::setInvisible(bool invisible) {
	if (_invisible == invisible)
		return;

	_invisible = invisible;
	invalidate();
}

// The sprites from the back to the front: the highest layer number first, and the sprites of a
// layer in the order that they were made
void SpriteWorld::rebuildOrder() {
	_order.clear();

	for (uint i = 0; i < _sprites.size(); i++) {
		uint place = _order.size();
		while (place > 0 && _order[place - 1]->_layer < _sprites[i]->_layer)
			place--;

		_order.insert_at(place, _sprites[i]);
	}

	_orderValid = true;
}

// A sprite of the background layer is drawn once into the picture behind the others. What it
// covered is painted over with the background colour when it is hidden.
void SpriteWorld::drawBackgroundSprite(Sprite *sprite) {
	if (!_backgroundPicture || !sprite->_image)
		return;

	if (sprite->_visible && sprite->_sequence) {
		FrameOutcome outcome;
		sprite->_sequence->decompressFrame(sprite->_image->data.data(), sprite->_image->data.size(), 0, outcome);
		return;
	}

	Common::Rect bounds(sprite->_image->description.video.width, sprite->_image->description.video.height);
	transformRect(sprite->_matrix, bounds);
	paintBackground(_backgroundPicture, bounds);
}

void SpriteWorld::drawSprite(Sprite *sprite) {
	FrameOutcome outcome;
	const ComponentResult result = sprite->_sequence->decompressFrame(sprite->_image->data.data(), sprite->_image->data.size(), 0, outcome);

	// A picture that changes by itself is drawn again after the world was put into the movie
	const uint16 updates = _icm.version() >= kVersion4_12 ? (kCompletionUpdateOnTimeChange | kCompletionUpdateOnNextIdle) : kCompletionUpdateOnTimeChange;
	if (result == kNoErr && (outcome.completion & updates))
		_updating.push_back(sprite);
}

bool SpriteWorld::render() {
	if (!_dirty)
		return false;

	if (!_orderValid)
		rebuildOrder();

	if (_invisible)
		return false;

	Common::Array<Common::Rect> cells;
	_map.rectangles(cells);
	for (uint i = 0; i < cells.size(); i++)
		restoreCells(cells[i]);

	for (uint i = 0; i < _order.size(); i++) {
		Sprite *sprite = _order[i];
		if (!sprite->_sequence || sprite->_background)
			continue;

		if (sprite->_imageChanged || _map.intersects(sprite->_cells)) {
			if (sprite->_visible)
				drawSprite(sprite);

			sprite->_imageChanged = false;
		}
	}

	return true;
}

bool SpriteWorld::goesThroughBuffer(const Matrix &matrix, const GraphicsMode &mode) const {
	const int displayDepth = _compositor.display().depth;
	bool inDisplayFormat;
	if (_indexed)
		inDisplayFormat = _worldDepth == (uint)displayDepth;
	else if (_plain32)
		inDisplayFormat = false;
	else
		inDisplayFormat = _picture->surface().format.bytesPerPixel != 2 || displayDepth == 15 || displayDepth == 16;

	return !inDisplayFormat || !mode.isCopy() || matrixType(matrix) >= kMatrixScale;
}

bool SpriteWorld::drawsFirstPictureAgain(const Matrix &matrix, const GraphicsMode &mode) {
	if (_pictureCopied)
		return false;

	_pictureCopied = true;
	return goesThroughBuffer(matrix, mode);
}

void SpriteWorld::compose(const Matrix &matrix, const Region *clip, const GraphicsMode &trackMode, Layer *destination) {
	// A picture of indexes that is drawn with a mode that mixes by alpha has no alpha channel to mix with: it is
	// copied with the dither
	GraphicsMode mode = trackMode;
	const uint16 number = mode.mode & ~kModeDitherCopy;
	if (_indexed && (number == kModeStraightAlpha || number == kModePreWhiteAlpha || number == kModePreBlackAlpha || number == kModeStraightAlphaBlend)) {
		// QuickDraw draws it with the straight alpha blend through a picture of 32 bits in the releases before 5.0.2 on a display of 256 colours:
		// the colours of the indexes go back to the display with the dither of the colours of 32 bits
		const bool throughBuffer = number == kModeStraightAlphaBlend && _icm.version() < kVersion5_02 && _compositor.display().depth == 8;
		if (!throughBuffer)
			mode.mode = kModeDitherCopy;
	}

	const bool wholePicture = goesThroughBuffer(matrix, trackMode);
	Common::Array<Common::Rect> cells;
	_map.rectangles(cells);

	if (!cells.empty() && _copiesNothing && !destination) {
		Common::Rect bounds(_width, _height);
		transformRect(matrix, bounds);
		Region area(bounds);
		if (clip)
			area.intersectWith(*clip);

		_compositor.erase(area, true);
	}

	if (!cells.empty() && !_copiesNothing) {
		if (matrixType(matrix) <= kMatrixTranslate) {
			// The whole picture is drawn through the cells that changed, so the rows of a dither start at the top of the picture;
			// a picture that goes through a buffer is drawn whole
			Region changed;
			if (wholePicture) {
				changed.unionRect(Common::Rect(_width, _height));
			} else {
				for (uint i = 0; i < cells.size(); i++)
					changed.unionRect(cells[i]);
			}

			changed.offset((int)(matrix.m[2][0] >> 16), (int)(matrix.m[2][1] >> 16));
			if (clip)
				changed.intersectWith(*clip);

			_compositor.drawImage(*_picture, Common::Rect(_width, _height), matrix, &changed, nullptr, mode, destination);
		} else {
			// A matrix that scales or turns draws the cells together, so that the cells do not show
			Common::Rect all = cells[0];
			for (uint i = 1; i < cells.size(); i++)
				all.extend(cells[i]);

			if (wholePicture)
				all = Common::Rect(_width, _height);

			_compositor.drawImage(*_picture, all, matrix, clip, nullptr, mode, destination);
		}
	}

	_map.clear();
	_dirty = false;

	for (uint i = 0; i < _updating.size(); i++)
		markDirty(_updating[i]);

	_updating.clear();
}

bool SpriteWorld::hitsSprite(const Sprite *sprite, Fixed x, Fixed y, uint32 flags) const {
	if (!sprite->_image)
		return false;

	if (_hitNeedsCodec && !sprite->_sequence)
		return false;

	if (!sprite->_visible && !(flags & kSpriteHitInvisible))
		return false;

	Matrix inverse;
	matrixInverse(sprite->_matrix, inverse);

	Fixed point[2] = {x, y};
	transformPoints(inverse, point, 1);

	SpriteImage &image = *sprite->_image;
	const int px = fixRound(point[0]);
	const int py = fixRound(point[1]);
	if (px < 0 || px >= image.description.video.width || py < 0 || py >= image.description.video.height)
		return false;

	if (!(flags & kSpriteHitImage))
		return true;

	if (image.shapePending) {
		curveHitPixels(image.version, image.description.video.width, image.description.video.height, image.data.data(), image.data.size(),
			image.shape.alpha);
		image.shapePending = false;
	}

	if (image.shape.isEmpty())
		return true;

	// the codec tells the pixels of the pictures of 8 and 16 bits, and of 24 and 32 in the later
	// releases
	const uint depth = image.description.video.depth;
	if ((depth == 24 || depth == 32) && !_hitTrueColor)
		return true;

	return image.shape.alpha[(uint)(py * image.description.video.width + px)] != 0;
}

bool SpriteWorld::testWithCodec(const Sprite *sprite, Fixed x, Fixed y, uint32 flags, bool &hit) const {
	hit = false;
	if (!sprite->_image || !sprite->_sequence)
		return false;

	Matrix inverse;
	matrixInverse(sprite->_matrix, inverse);

	Fixed point[2] = {x, y};
	transformPoints(inverse, point, 1);

	const SpriteImage &image = *sprite->_image;
	const int px = fixRound(point[0]);
	const int py = fixRound(point[1]);
	if (px < 0 || px >= image.description.video.width || py < 0 || py >= image.description.video.height)
		return false;

	return sprite->_sequence->hitTestData(px, py, flags, hit) == kNoErr;
}

Sprite *SpriteWorld::hitTest(Fixed x, Fixed y, uint32 flags) {
	if (!_orderValid)
		rebuildOrder();

	// The sprites are searched from the front to the back, which is the order of drawing reversed
	for (uint i = _order.size(); i-- > 0;) {
		if (hitsSprite(_order[i], x, y, flags))
			return _order[i];
	}

	return nullptr;
}

} // End of namespace QuickTimeModern
