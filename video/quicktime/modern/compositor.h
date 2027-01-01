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

#ifndef VIDEO_QUICKTIME_MODERN_COMPOSITOR_H
#define VIDEO_QUICKTIME_MODERN_COMPOSITOR_H

#include "common/array.h"
#include "common/rect.h"
#include "graphics/managed_surface.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/display.h"

namespace QuickTimeModern {

/**
 * The transfer modes of QuickDraw and the graphics modes of QuickTime that a
 * track can ask for (the modes of ImageCompression.h and QuickDraw.h).
 */
enum GraphicsModeId {
	kModeSrcCopy = 0,
	kModeSrcOr = 1,
	kModeSrcXor = 2,
	kModeSrcBic = 3,
	kModeNotSrcCopy = 4,
	kModeNotSrcOr = 5,
	kModeNotSrcXor = 6,
	kModeNotSrcBic = 7,
	kModeBlend = 32,           // The opcolor is the weight of the source.
	kModeAddPin = 33,
	kModeAddOver = 34,
	kModeSubPin = 35,
	kModeTransparent = 36,     // Source pixels equal to the opcolor are not drawn.
	kModeAddMax = 37,
	kModeSubOver = 38,
	kModeAdMin = 39,
	kModeDitherCopy = 64,      // Also a flag: a mode with this bit dithers when it converts.
	kModeStraightAlpha = 256,
	kModePreWhiteAlpha = 257,
	kModePreBlackAlpha = 258,
	kModeComposition = 259,
	kModeStraightAlphaBlend = 260
};

/**
 * A graphics mode and its opcolor, the pair that a track has (the 'vmhd' and
 * 'gmin' atoms) and that a transfer takes.
 */
struct GraphicsMode {
	uint16 mode;        // A GraphicsModeId, possibly with kModeDitherCopy added.
	uint16 opColor[3];  // Red, green and blue, 16 bits each.

	GraphicsMode() : mode(kModeSrcCopy) {
		opColor[0] = opColor[1] = opColor[2] = 0;
	}

	/**
	 * Whether the mode reads an alpha channel of the source (the modes from
	 * kModeStraightAlpha).
	 */
	bool usesAlpha() const { return (mode & 0x3F) == 0 && mode >= kModeStraightAlpha; }

	/** Whether the mode is a plain copy that may dither. */
	bool isCopy() const { return (mode & ~kModeDitherCopy) == kModeSrcCopy; }
};

/**
 * Who draws a picture that is scaled, flipped or turned.
 *
 * The image codec of the compression manager has its own converters for these
 * draws: the picture that is exactly twice as large is made smooth, the other
 * scales step through the source, a turned one is mapped pixel by pixel. What
 * has no converter, and the draws that QuickDraw makes itself, step through the
 * source as CopyBits does.
 */
enum TransferPath {
	kPathImageCodec,  // The picture of a decompression sequence, and the images that a sprite world draws.
	kPathCopyBits     // A picture that a handler copies from an offscreen picture.
};

/**
 * A mask of 8 bit alpha values that a picture is seen through: the matte of a
 * track, decoded from the compressed matte that the 'matt' atom holds, or the
 * mask of the pixels of a text. ImageCodecManager::decodeMatte builds the
 * first.
 */
class Matte {
public:
	Matte() : shortRows(false) {}

	/** The area that the mask covers, in the coordinates of the picture. */
	Common::Rect bounds;

	/**
	 * One byte for each pixel of the bounds, rows from the top: 255 shows the
	 * picture, 0 hides it.
	 */
	Common::Array<byte> alpha;

	/**
	 * Whether the matte of a track is read as if its picture had one row less
	 * than it has: the row of the matte that a row of the picture gets is the one
	 * that a stretch from the height less one to the height gives.
	 */
	bool shortRows;

	/**
	 * Red, green and blue of every pixel of the bounds when the picture of the matte has
	 * colours; empty for a picture of grays, which the values of alpha stand for.
	 */
	Common::Array<byte> colors;

	bool isEmpty() const { return alpha.empty(); }
};

/**
 * An offscreen picture: the image of a track before it is drawn into the
 * movie, or the composite that overlapping tracks are drawn into first.
 *
 * Its pixel format is the one of the display model, or 32 bits with alpha
 * where a track needs an alpha channel; indexed layers have a palette.
 */
class Layer {
public:
	/**
	 * @param bounds  The area it covers, in movie coordinates.
	 * @param format  The pixel format; CLUT8 for the indexed display models.
	 */
	Layer(const Common::Rect &bounds, const Graphics::PixelFormat &format);

	const Common::Rect &bounds() const { return _bounds; }
	Graphics::ManagedSurface &surface() { return _surface; }
	const Graphics::ManagedSurface &surface() const { return _surface; }

	/**
	 * The palette of an indexed layer, 256 colours of red, green and blue
	 * bytes.
	 */
	const byte *palette() const { return _palette; }

	/** Set the palette, with the seed that says which colour table it is. */
	void setPalette(const byte *rgb, uint colors, uint32 seed);

	/**
	 * The number of entries that the colour table has: the pixels may hold more indexes than that.
	 */
	uint paletteColors() const { return _colors; }

	/**
	 * The seed of the palette; a changed seed makes the converters start over.
	 */
	uint32 paletteSeed() const { return _seed; }

	/**
	 * Whether the 32 bit pixels of the layer are in the order of the display, blue, green, red
	 * and alpha in memory, which the converters of 4.1.2 read as a picture of that format. The
	 * layers that have an alpha channel of their own are not.
	 */
	bool isDisplayOrder() const { return _displayOrder; }
	void setDisplayOrder(bool displayOrder) { _displayOrder = displayOrder; }

private:
	Common::Rect _bounds;
	Graphics::ManagedSurface _surface;
	byte _palette[256 * 3];
	uint _colors;
	uint32 _seed;
	bool _displayOrder;
};

/**
 * The picture of a movie and what draws into it: the part of QuickDraw that the
 * composition of tracks needs, and nothing more.
 *
 * It owns the surface of the movie box in the pixel format of the display
 * model, its palette at the indexed depths, the layers that tracks draw into,
 * the damage since the host last rendered, and the transfers: a source layer
 * into a destination under a matrix, a clip region, a matte and a graphics
 * mode (what CopyBits and DecompressImage do in QuickTime 3 to 5). The kernels
 * are parametric over the pixel format, the mode and the display model: direct
 * depths convert with the rules of common/pixel (the same pixels as the
 * legacy engine at 15 to 32 bits, checked), the indexed depths follow the
 * dithered colour lookup of the modern ICM, which is not the table of four
 * patterns of the legacy engine and has its own kernels.
 *
 * A movie draws its tracks from the back to the front into the surface, or
 * into the composite when some track is not opaque and tracks overlap, and
 * copies the composite to the surface with kModeDitherCopy through the region
 * of the visible tracks.
 */
class Compositor {
public:
	/**
	 * @param display  The display model; it must outlive the compositor. An
	 *                 indexed model with the system palette is shown with the
	 *                 default colour table of its depth, which is what the
	 *                 modern releases do; one with a custom palette keeps it.
	 */
	Compositor(const QuickTime::DisplayModel &display, QuickTime::Version version);
	~Compositor();

	const QuickTime::DisplayModel &display() const { return _display; }
	QuickTime::Version version() const { return _version; }

	/**
	 * Set the box of the movie and size the surface to it.
	 *
	 * The surface is new, filled with the background, and all of it is
	 * damaged. An empty or inverted box leaves the surface empty.
	 */
	void setBox(const Common::Rect &box);
	const Common::Rect &box() const { return _box; }

	/**
	 * The picture of the movie box, the first pixel being the top left corner
	 * of the box.
	 */
	Graphics::ManagedSurface &surface() {
		stopDeferring();
		return _surface;
	}

	/** The picture for a reader; the copies that are held back are made while the movie settles, so it is never asked for then. */
	const Graphics::ManagedSurface &surface() const { return _surface; }

	/**
	 * Start to hold back the plain copies of pictures into the surface: a copy that the next one, made the same way, draws over
	 * again is not made. Whatever else touches the surface makes the copy that is held, so the surface is as it would be
	 * without the holding back; endDeferral() makes it too.
	 */
	void beginDeferral();

	/** Make the copy that is held back and go on as before. */
	void endDeferral();

	/** The colour behind the tracks, in the display format. */
	uint32 background() const { return _background; }
	void setBackground(uint32 color) { _background = color; }

	/**
	 * The palette of the picture at the indexed depths: the default colour table
	 * of the depth that the modern releases show (white first, black last), the
	 * palette of the model when the host has set one, or the one of the movie
	 * when the model follows it.
	 */
	const byte *palette() const { return _palette; }

	/**
	 * Whether the palette changed since the last clearDamage(). A new
	 * compositor of an indexed display counts its first palette as a change.
	 */
	bool paletteChanged() const { return _paletteChanged; }

	/** Set the palette of the picture from a colour table of the movie. */
	void setPalette(const byte *rgb, uint colors, uint32 seed);

	/**
	 * Mark an area, in movie coordinates, as changed; damagedArea() answers it in
	 * the coordinates of the surface.
	 */
	void damage(const Common::Rect &area);

	/** Whether something was drawn or erased since the last clearDamage(). */
	bool needsRender() const { return _damaged; }

	/** The union of the damaged areas. */
	const Common::Rect &damagedArea() const { return _damagedArea; }

	/**
	 * The host has taken the picture: forget the damage and the palette flag.
	 */
	void clearDamage();

	/**
	 * Make an offscreen picture.
	 *
	 * @return the layer; the compositor keeps it until releaseLayer or until it
	 *         goes itself
	 */
	Layer *newLayer(const Common::Rect &bounds, const Graphics::PixelFormat &format);

	void releaseLayer(Layer *layer);

	/**
	 * The layer that overlapping tracks draw into, 0 while it is not needed.
	 *
	 * It covers the movie box and is in the pixel format of the display.
	 */
	Layer *composite() const { return _composite; }

	/**
	 * Make the composite (a movie with a track that is not opaque) or drop it.
	 */
	void setCompositeNeeded(bool needed);

	/**
	 * Fill the area with the background and damage it (the uncovering of a
	 * track that went).
	 *
	 * @param quickDraw  Whether QuickDraw erases the area, which 4.1.2 does with a
	 *                   clear low bit in the green of a 5-6-5 word.
	 */
	void erase(const QuickTime::Region &area, bool quickDraw = true);

	/**
	 * Draw a picture into another one.
	 *
	 * The source rectangle goes through the matrix to the destination, is cut by
	 * the clip region and the matte, and combines with what is there as the mode
	 * says. A matrix that only moves is a copy at an offset, one that scales
	 * resamples with the stepping that QuickDraw uses, any other one maps every
	 * destination pixel back to the source. The destination is damaged.
	 *
	 * @param sourceRect  The part of it, in its own coordinates.
	 * @param matrix      From source to destination coordinates.
	 * @param clip        The region of the destination that may change; 0 for all.
	 * @param matte       The mask; 0 for none.
	 * @param destination The layer to draw into; 0 for the movie surface.
	 */
	void draw(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination = nullptr);

	/**
	 * Draw a picture as the image codec of the original does.
	 *
	 * The same as draw(), except for the way that a picture is scaled, flipped
	 * or turned: a picture drawn at exactly twice its size is smooth, a turned
	 * one is mapped pixel by pixel, as the converters of the codec do. draw()
	 * scales as CopyBits does.
	 */
	void drawImage(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination = nullptr);

	/**
	 * Draw a picture that only moves as the image codec of the original does when its matrix has no
	 * scale: the converter that copies the picture as it is counts the pixels of its rows and its
	 * columns from the first one.
	 */
	void drawMoved(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination = nullptr);

	/**
	 * Copy the composite into the movie surface through the region with
	 * kModeDitherCopy, the way a movie shows what its tracks drew together.
	 */
	void flushComposite(const QuickTime::Region &mask);

private:
	/** The copy of a picture into the surface that is held back, with the picture as it was when the copy was asked for. */
	struct Deferred {
		Deferred() : active(false), layer(nullptr), hasClip(false), path(kPathImageCodec), moved(false), displayOrder(false), seed(0) {}

		bool active;
		Layer *layer;
		Common::Rect sourceRect;
		QuickTime::Matrix matrix;
		bool hasClip;
		QuickTime::Region clip;
		GraphicsMode mode;
		TransferPath path;
		bool moved;
		bool displayOrder;
		uint32 seed;
	};

	bool canDefer(const Layer &source, const Matte *matte, const GraphicsMode &mode, Layer *destination) const;
	bool sameAsDeferred(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip,
		const GraphicsMode &mode, TransferPath path, bool moved) const;
	void defer(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const GraphicsMode &mode,
		TransferPath path, bool moved);
	void flushDeferred();
	void stopDeferring();
	void drawThrough(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination, TransferPath path, bool moved);
	void drawNow(const Layer &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const QuickTime::Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination, TransferPath path, bool moved);
	void fillSurface(Graphics::ManagedSurface &surface);
	uint32 eraseColor(const Graphics::PixelFormat &format) const;
	void eraseSurface(Graphics::ManagedSurface &surface, const QuickTime::Region &area, int originX, int originY, bool quickDraw);

	const QuickTime::DisplayModel &_display;
	QuickTime::Version _version;
	Common::Rect _box;
	Graphics::ManagedSurface _surface;
	uint32 _background;
	byte _palette[256 * 3];
	bool _paletteChanged;
	bool _damaged;
	Common::Rect _damagedArea;
	Common::Array<Layer *> _layers;
	Layer *_composite;
	bool _deferring;
	Deferred _deferred;
};

} // End of namespace QuickTimeModern

#endif
