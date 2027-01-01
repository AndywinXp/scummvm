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

#ifndef VIDEO_QUICKTIME_MODERN_SPRITE_WORLD_H
#define VIDEO_QUICKTIME_MODERN_SPRITE_WORLD_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/rect.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

/**
 * The layer number of the sprites that are drawn once, behind all the others.
 */
static const int16 kBackgroundSpriteLayer = 32767;

enum SpriteHitFlag {
	kSpriteHitBounds = 1,              // The point is inside the bounds of the image.
	kSpriteHitImage = 2,               // The point is on a pixel that the image draws.
	kSpriteHitInvisible = 4,           // Sprites that are not shown can be hit.
	kSpriteHitInDisplayCoordinates = 16  // The point is in the coordinates of the movie.
};

/**
 * One image of a sprite track: the image description and the compressed picture
 * that an 'imag' atom of the key sample holds.
 */
struct SpriteImage {
	QuickTime::SampleDescription description;
	Common::Array<byte> data;
	Matte coverage;                      // The pixels that the data writes, when it skips some of them; empty otherwise.
	Matte shape;                         // The pixels that a hit test finds, when the data has a test and some pixels are not found; empty otherwise.
	QuickTime::Fixed registrationX;      // The point of the image that the matrix of a sprite places.
	QuickTime::Fixed registrationY;
	uint32 flags;                        // The group of the image.
	int16 defaultImage;                  // The image to show until the data of this one is there, 0 for none.
	bool ready;                          // The description and the data are there.
	bool shapePending;                   // The pixels that a hit test finds are not made yet: a test asks for them.
	QuickTime::Version version;          // The release that makes them.

	SpriteImage() : registrationX(0), registrationY(0), flags(0), defaultImage(0), ready(false), shapePending(false), version(QuickTime::kVersion3_0) {}
};

typedef Common::SharedPtr<SpriteImage> SpriteImagePtr;

/**
 * The cells of the picture of a sprite world that have to be drawn again.
 *
 * The picture is cut into a grid of at most 32 by 32 square cells whose side is a
 * power of two of at least 16 pixels. A mask says which cells a rectangle covers:
 * one bit for every column and one for every row, the first column and the first
 * row being the highest bit. The map holds a row of bits for each row of cells,
 * and it only ever takes in the cells of the picture.
 */
class SpriteDirtyMap {
public:
	/** The columns and the rows that something covers. */
	struct Mask {
		uint32 columns;
		uint32 rows;

		Mask() : columns(0), rows(0) {}
	};

	SpriteDirtyMap();

	/** Cut a picture of a size into cells; nothing is dirty after it. */
	void setup(int width, int height);

	int cellSize() const { return _cellSize; }
	int cellShift() const { return _shift; }

	/**
	 * The cells that a rectangle covers, the rectangle being in the pixels of the
	 * picture; the part of it outside the picture is not counted.
	 */
	Mask maskForRect(const Common::Rect &rect) const;

	/**
	 * The cells that an image of a size covers when a matrix puts it into the
	 * picture. A matrix that only moves puts the image where its translation says,
	 * rounded the way that the cells of a sprite are; any other one gives the cells
	 * of the rectangle that bounds the transformed image.
	 */
	Mask maskForImage(int width, int height, const QuickTime::Matrix &matrix) const;

	/** Mark the cells of a mask that the picture has. */
	void merge(const Mask &mask);

	/** Whether the mask covers one of the cells that are marked. */
	bool intersects(const Mask &mask) const;

	void clear();

	/**
	 * The marked cells as rectangles of the picture, one for each run of cells in a
	 * row; the cells at the edges are cut to the picture.
	 */
	void rectangles(Common::Array<Common::Rect> &rects) const;

private:
	int _width;
	int _height;
	int _cellSize;
	int _shift;
	int _rowCount;
	Mask _picture;
	uint32 _rows[32];
};

class SpriteWorld;

/**
 * A sprite: an image with a matrix, a place in the order of the layers, a
 * graphics mode and a state of being shown. It belongs to a SpriteWorld, which
 * makes and draws it.
 */
class Sprite {
public:
	const SpriteImage *image() const { return _image.get(); }
	const QuickTime::Matrix &matrix() const { return _matrix; }
	bool isVisible() const { return _visible; }
	int16 layer() const { return _layer; }
	const GraphicsMode &graphicsMode() const { return _mode; }

	/** Whether the sprite is drawn once into the picture behind the others. */
	bool isBackground() const { return _background; }

	/** Whether the sprite has an image that a codec can draw. */
	bool canDraw() const { return _sequence.get() != nullptr; }

	/** The cells that the sprite covers now. */
	const SpriteDirtyMap::Mask &cells() const { return _cells; }

private:
	friend class SpriteWorld;

	Sprite();

	SpriteImagePtr _image;
	SpriteImagePtr _sequenceImage;       // The image that the sequence was begun with, which it keeps looking at.
	Common::ScopedPtr<DecompressionSequence> _sequence;
	QuickTime::Matrix _matrix;
	bool _visible;
	bool _background;
	bool _imageChanged;
	bool _transformed;
	int16 _layer;
	GraphicsMode _mode;
	SpriteDirtyMap::Mask _cells;
};

/**
 * The picture of a sprite track and the sprites that make it.
 *
 * The world holds a picture of its own (a layer of the compositor) the size of
 * the track, in the pixel format of the display. Sprites are drawn into it from
 * the back to the front, the sprites of the highest layer number first and, in a
 * layer, the oldest first; what is behind them is the colour of the background
 * or the picture of the sprites of the background layer. The sprites are drawn
 * into the picture and the picture into the movie, and only the cells of the
 * picture that changed are drawn again. A sprite that touches a cell that
 * changed is drawn whole, which with a graphics mode that blends shows in the
 * cells that did not change.
 *
 * Everything the world draws and every matrix that it is given is in the
 * pixels of its picture, the first pixel being 0, 0.
 */
class SpriteWorld {
public:
	/**
	 * @param icm          The codecs of the images.
	 * @param width        The size of the picture, in pixels.
	 * @param height       The size of the picture, in pixels.
	 * @param background   The colour behind the sprites, 16 bits of red, green
	 *                     and blue.
	 * @param hasBackgroundSprites  The world has sprites of the background layer,
	 *                     so it keeps a picture for them.
	 * @param widePicture  The picture is of 32 bits with an alpha channel, not in the
	 *                     pixel format of the display.
	 * @param highColorPicture  The picture is of 16 bits (5-5-5 words) on a display of fewer.
	 * @param atDisplayDepth  The track asks for a depth of its own on a display of fewer than 8 bits: the picture
	 *                     has the depth and the colours of the display, and the copy of it to the display draws nothing.
	 * @param displayColors  The picture is of indexes of 8 bits into the colours of a display of fewer than 8 bits.
	 */
	SpriteWorld(Compositor &compositor, ImageCodecManager &icm, int width, int height, const uint16 *background, bool hasBackgroundSprites,
		bool widePicture = false, bool highColorPicture = false, bool atDisplayDepth = false, bool displayColors = false);
	~SpriteWorld();

	int width() const { return _width; }
	int height() const { return _height; }

	Layer *picture() const { return _picture; }

	/**
	 * Make a sprite and put it in the world, which then has to draw it.
	 *
	 * A sprite whose image no codec decodes is made too, and never drawn.
	 */
	Sprite *newSprite(const SpriteImagePtr &image, const QuickTime::Matrix &matrix, bool visible, int16 layer, const GraphicsMode &mode);

	void disposeSprite(Sprite *sprite);
	void disposeAllSprites();

	uint spriteCount() const { return _sprites.size(); }
	Sprite *spriteAt(uint index) const { return _sprites[index]; }

	/** Move a sprite: its old place and the new one are drawn again. */
	void setMatrix(Sprite *sprite, const QuickTime::Matrix &matrix);

	/** Show another image, or none. */
	void setImage(Sprite *sprite, const SpriteImagePtr &image);

	void setVisible(Sprite *sprite, bool visible);
	void setLayer(Sprite *sprite, int16 layer);
	void setGraphicsMode(Sprite *sprite, const GraphicsMode &mode);

	/** A sprite whose picture was changed behind the back of the world. */
	void invalidateSprite(Sprite *sprite);

	/**
	 * Draw an area again, the whole picture when 0.
	 *
	 * @param area  In the pixels of the picture.
	 */
	void invalidate(const Common::Rect *area = nullptr);

	/** Whether something has to be drawn. */
	bool isDirty() const { return _dirty; }

	/** The world draws nothing while it is invisible. */
	bool isInvisible() const { return _invisible; }
	void setInvisible(bool invisible);

	/**
	 * Draw what is dirty into the picture of the world.
	 *
	 * @return whether there was something to draw
	 */
	bool render();

	/**
	 * Whether the first picture that the world gives the movie has to be drawn twice.
	 *
	 * A world whose picture goes through a buffer on its way to the movie (see compose()) is not copied the
	 * first time it is asked to: the sprites are drawn once more and the copy follows. The answer is yes once.
	 *
	 * @param matrix  From the picture of the world to the destination.
	 * @param mode    The graphics mode of the track.
	 */
	bool drawsFirstPictureAgain(const QuickTime::Matrix &matrix, const GraphicsMode &mode);

	/**
	 * Put the cells that were drawn into a picture of the movie, and forget that they
	 * were dirty. The picture goes through the matrix and the clip and is drawn
	 * with the mode of the track.
	 *
	 * The cells that changed are copied, except when the picture goes through a buffer: the pixels of the picture
	 * are not in the format of the display, or the track draws them with a mode other than copy or through a matrix
	 * that scales or turns. The buffer holds the picture and the sprites that changed are drawn into it, but
	 * everything that is in it goes to the movie each time.
	 *
	 * @param matrix       From the picture of the world to the destination.
	 * @param clip         The part of the destination that may change, 0 for all.
	 * @param mode         The graphics mode of the track.
	 * @param destination  The layer to draw into, 0 for the surface of the movie.
	 */
	void compose(const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const GraphicsMode &mode, Layer *destination);

	/**
	 * Say how the hit tests of the release go: what they do with the pictures
	 * that a codec does not draw, and whether they tell the pixels of a
	 * picture of 24 and 32 bits.
	 *
	 * @param needsCodec         A sprite is only found when a codec draws its image.
	 * @param trueColorShapes    The pixels of the images of 24 and 32 bits are told.
	 */
	void setHitRules(bool needsCodec, bool trueColorShapes) {
		_hitNeedsCodec = needsCodec;
		_hitTrueColor = trueColorShapes;
	}

	/**
	 * The sprite at a point, the one in front when sprites overlap.
	 *
	 * @param x      The point in the pixels of the picture, as 16.16 numbers.
	 * @param y      The point in the pixels of the picture, as 16.16 numbers.
	 * @param flags  SpriteHitFlag bits; see hitsSprite().
	 * @return the sprite, 0 for none
	 */
	Sprite *hitTest(QuickTime::Fixed x, QuickTime::Fixed y, uint32 flags);

	/**
	 * Whether a point is on a sprite. The point is turned into a point of the image
	 * by the matrix of the sprite and rounded once, and it has to be inside the
	 * bounds of the image. With kSpriteHitImage it has to be on a pixel that the
	 * image draws as well, where the codec of the image can tell, and where it
	 * cannot the point counts.
	 *
	 * @param x      The point in the pixels of the picture, as 16.16 numbers.
	 * @param y      The point in the pixels of the picture, as 16.16 numbers.
	 * @param flags  SpriteHitFlag bits: a sprite that is not shown is only found
	 *               with kSpriteHitInvisible.
	 */
	bool hitsSprite(const Sprite *sprite, QuickTime::Fixed x, QuickTime::Fixed y, uint32 flags) const;

	/**
	 * Let the codec that draws the image of a sprite test a point, with the flags of the test, as it
	 * does when the image is tested: a codec that reacts to a click does it there.
	 *
	 * @param hit  What the codec answers, when it does.
	 * @return     Whether the codec answered.
	 */
	bool testWithCodec(const Sprite *sprite, QuickTime::Fixed x, QuickTime::Fixed y, uint32 flags, bool &hit) const;

	/**
	 * Whether the world keeps a picture for sprites of the background layer.
	 */
	bool hasBackgroundPicture() const { return _backgroundPicture != nullptr; }

private:
	Compositor &_compositor;
	ImageCodecManager &_icm;
	int _width;
	int _height;
	uint16 _background[3];
	Layer *_picture;
	Layer *_backgroundPicture;
	SpriteDirtyMap _map;
	Common::Array<Sprite *> _sprites;   // In the order that they were made.
	Common::Array<Sprite *> _order;     // From the back to the front.
	Common::Array<Sprite *> _updating;  // The sprites whose picture changes by itself, drawn again at the next idle.
	bool _orderValid;
	bool _dirty;
	bool _invisible;
	bool _hitNeedsCodec;
	bool _hitTrueColor;
	bool _plain32;                      // The picture of 32 bits is not in the order of the display: a display that is not of 32 bits has none.
	bool _indexed;                      // The picture is of indexes into a palette.
	bool _systemColors;                 // The palette is the one of 256 colours of the system, because the display has fewer than 8 bits.
	bool _copiesNothing;                // The picture has the depth of a display of fewer than 8 bits, which the copy to the display leaves as it is.
	bool _pictureCopied;                // The picture was copied to the movie once.
	byte _systemPalette[256 * 3];
	uint _worldColors;                  // The colours of the palette of the picture.
	uint _worldDepth;                   // The bits of the indexes of the picture.

	bool goesThroughBuffer(const QuickTime::Matrix &matrix, const GraphicsMode &mode) const;
	void markDirty(const Sprite *sprite);
	void rebuildOrder();
	bool openSequence(Sprite *sprite);
	void closeSequence(Sprite *sprite);
	void drawSprite(Sprite *sprite);
	void drawBackgroundSprite(Sprite *sprite);
	void paintBackground(Layer *layer, const Common::Rect &area);
	void restoreCells(const Common::Rect &area);
	void updateMask(Sprite *sprite);
	IcmDestination destinationOf(Layer *layer) const;
};

} // End of namespace QuickTimeModern

#endif
