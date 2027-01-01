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

#ifndef VIDEO_QUICKTIME_LEGACY_PICTURE_H
#define VIDEO_QUICKTIME_LEGACY_PICTURE_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/str.h"
#include "graphics/surface.h"

#include "video/quicktime/component.h"
#include "video/quicktime/display.h"
#include "video/quicktime/legacy/picture_nodes.h"

namespace QuickTimeLegacy {

class FixMath;
class LegacyRuntime;
class PictureSource;

/**
 * What the picture calls need of the runtime.
 */
class PictureHost {
public:
	virtual ~PictureHost() {}

	virtual Version version() const = 0;

	/** The decompressors of the images of a picture are found here. */
	virtual QuickTime::ComponentManager &components() = 0;
	virtual const FixMath &math() const = 0;

	/**
	 * The error that the toolbox keeps after a call: what the call answered.
	 */
	virtual void setError(int32 error) = 0;
};

/** The picture host of a runtime. */
class RuntimePictureHost : public PictureHost {
public:
	explicit RuntimePictureHost(LegacyRuntime &runtime) : _runtime(runtime) {}

	Version version() const override;
	QuickTime::ComponentManager &components() override;
	const FixMath &math() const override;
	void setError(int32 error) override;

private:
	LegacyRuntime &_runtime;
};

/**
 * What GetPictureInfo answers: the description of the first image of a
 * picture, with the size of the whole picture.
 */
struct PictureInfo {
	OSType codec;
	uint32 reserved1;
	uint16 version;
	uint16 revision;
	OSType vendor;
	uint32 temporalQuality;
	uint32 spatialQuality;
	uint16 width;
	uint16 height;
	Fixed hRes;       // 16.16
	Fixed vRes;
	uint32 dataSize;
	uint16 depth;
	int16 clutId;
	Common::String compressorName;

	PictureInfo() : codec(0), reserved1(0), version(0), revision(0), vendor(0), temporalQuality(0), spatialQuality(0), width(0), height(0),
		hRes(0), vRes(0), dataSize(0), depth(0), clutId(0) {}
};

/** What GetPictureFileHeader answers. */
struct PictureFileHeader {
	PictureRect frame;
	int16 sourceRect[4];    // The source rectangle of the extended header: left, top, right, bottom.
	Fixed hRes;
	Fixed vRes;
	uint16 version;
	uint16 revision;
	uint32 reserved;

	PictureFileHeader() : hRes(0), vRes(0), version(0), revision(0), reserved(0) {
		sourceRect[0] = sourceRect[1] = sourceRect[2] = sourceRect[3] = 0;
	}
};

/**
 * A picture of the Macintosh PICT format, as the picture calls of 1.1, 2.01 and
 * 2.12 read it.
 *
 * The picture is kept as the bytes of a picture file (512 bytes of header, then
 * the picture) or of a picture in memory, or of a JPEG file. Its images are
 * made at every call that draws it or turns it into a DIB, as the original
 * did; the calls that only describe it read the header of its first image.
 *
 * Every call answers the error that it reports to the host.
 */
class Picture {
public:
	~Picture();

	/**
	 * Read a picture file: the file is read whole.
	 *
	 * @param host   Outlives the picture.
	 * @param error  Receives 0, or the error of a file that is no picture
	 * @return 0 when the file holds no picture
	 */
	static Picture *fromFile(PictureHost &host, Common::SeekableReadStream &file, int32 &error);

	/**
	 * Read a picture that is in memory: it starts with its size, without the
	 * 512 bytes of header of a file. The bytes are copied.
	 */
	static Picture *fromMemory(PictureHost &host, const byte *data, uint32 size, int32 &error);

	/**
	 * Make a picture of images that are made already, as a picture of a movie is.
	 *
	 * The first node describes the picture. The nodes are copied.
	 */
	static Picture *fromNodes(PictureHost &host, const Common::Array<PictureNode> &nodes);

	/**
	 * Make the picture the owner of the host that it was made with, for a picture that outlives the
	 * call that made it.
	 */
	void adoptHost(PictureHost *host) { _ownedHost.reset(host); }

	/** GetPictureInfo and GetPictureFileInfo. */
	int32 info(PictureInfo &info) const;

	/** GetPictureFileHeader. */
	int32 fileHeader(PictureFileHeader &header) const;

	/**
	 * GetPicturePalette: the colors of the picture as the red, green and blue
	 * bytes of up to 256 entries.
	 *
	 * @param rgb    Receives three bytes for every entry; 768 bytes
	 * @param count  Receives the number of entries
	 * @return 0, or the error of a picture that has no colors to give
	 */
	int32 palette(byte *rgb, uint &count) const;

	/**
	 * DrawPicture: draw the picture into a rectangle of a window.
	 *
	 * Every image is scaled to its place in the rectangle, and what the images
	 * do not cover is painted white.
	 *
	 * @param window       The pixels of the window, in the layout of @p display
	 * @param display      The depth and the palette of the window
	 * @param destination  The rectangle of the window that the picture frame
	 *                     is drawn into
	 * @return 0, or the error that the drawing reports
	 */
	int32 draw(Graphics::Surface &window, const QuickTime::DisplayModel &display, const PictureRect &destination) const;

	/**
	 * PictureToDIB: make the device independent bitmap of the picture: a
	 * header of 40 bytes, the colors (four bytes each) and the rows from the
	 * bottom up.
	 *
	 * @return 0, or the error that the call reports
	 */
	int32 toDib(Common::Array<byte> &dib) const;

	/** The error of the last reading of the images: 0, or what was reported. */
	int32 lastError() const { return _lastError; }

private:
	Picture(PictureHost &host);

	bool open(bool isFile, int32 &error);
	int32 buildNodes(Common::Array<PictureNode> &nodes) const;

	PictureHost &_host;
	Common::ScopedPtr<PictureHost> _ownedHost;
	Common::Array<byte> _bytes;
	bool _isFile;
	PictureNode _first;       // The state after the header of the first image.
	Common::Array<PictureNode> _nodes;  // The images of a picture that was made from them.
	mutable int32 _lastError;
};

} // End of namespace QuickTimeLegacy

#endif
