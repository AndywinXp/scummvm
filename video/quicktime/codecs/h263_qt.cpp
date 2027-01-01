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

#include "video/quicktime/codecs/qt_codecs.h"

#include "common/array.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/codecs/h263_decoder.h"
#include "video/quicktime/codecs/h263_output.h"
#include "video/quicktime/codecs/yuv_entries.h"

namespace QuickTime {

namespace {

/**
 * H.263 as a codec of the built-in set.
 *
 * The decoder gives the planes of the picture and the release turns them into
 * pixels: 3.0 hands them to the converter of component video, the later ones
 * smooth the edges of the blocks first and convert with tables of their own.
 * 3.0 converts with those tables too, and without the smoothing, when the
 * destination is a picture of 24 or 32 bits that has the format that the codec
 * asks for.
 * The pictures are of the smallest of the three sizes of the standard that
 * holds the video, and the picture that the codec shows is the part of it that
 * the video has, rounded up to whole blocks of eight pixels.
 */
class H263Qt : public QtCodec {
public:
	H263Qt(uint16 width, uint16 height, Version version) :
			_decoder(width, height, behaviourOf(version)), _version(version), _imageWidth(width), _imageHeight(height),
			_shownWidth(MIN<int>((width + 7) & ~7, _decoder.pictureWidth())), _shownHeight(MIN<int>((height + 7) & ~7, _decoder.pictureHeight())),
			_output(styleOf(version), _shownWidth, _shownHeight),
			_drawn(true), _drawnBefore(true), _skipsUndrawn(version >= kVersion4_12),
			_keepsBlocks(version >= kVersion4_12) {}

	~H263Qt() override { _indices.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	const Graphics::Surface *decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) override;
	Graphics::PixelFormat getPixelFormat() const override { return H263Output::pixelFormat(); }

	// A frame that no display gets, because it only builds the next one, has no bitmap type. 3.0
	// asks for packed pictures, which component video converts, and the bitmap type tells whether the
	// destination is one that the decoder converts to itself.
	void setOutput(OutputType type, uint8 bitmapType) override {
		_drawn = bitmapType != 0;
		if (_version < kVersion4_12 && bitmapType != 0)
			_output.setStyle(bitmapType == kBitmapRgb888 || bitmapType == kBitmapRgba32 ? kH263Direct : kH263ComponentVideo);

		// a display of one bit shows the levels of grey that the luma makes
		_output.setGrey(bitmapType == kBitmapMono);
	}

private:
	static H263Behaviour behaviourOf(Version version);
	static H263OutputStyle styleOf(Version version);

	H263Decoder _decoder;
	Version _version;
	int _imageWidth;
	int _imageHeight;
	int _shownWidth;
	int _shownHeight;
	H263Output _output;
	Graphics::Surface _indices;
	Common::ScopedPtr<YuvEntries> _entries;
	Common::Array<byte> _rows;
	bool _drawn;         // Whether the frame that is decoded is shown.
	bool _drawnBefore;   // Whether the frame before it was.
	bool _skipsUndrawn;  // Whether a frame that is only decoded is not converted at all.
	bool _keepsBlocks;   // Whether a picture drawn after a drawn one converts only the blocks that it changed.
	Common::Array<byte> _sample;
};

H263Behaviour H263Qt::behaviourOf(Version version) {
	H263Behaviour behaviour;
	behaviour.border = version >= kVersion4_12 ? 16 : 32;
	behaviour.extendForAdvancedPrediction = version >= kVersion4_12;
	behaviour.edgeVectorLimit = version >= kVersion5_02 ? 32 : (version >= kVersion4_12 ? 30 : 0);
	behaviour.fourVectorsAlways = version != kVersion4_12;
	behaviour.quarterSampleChroma = version >= kVersion5_02;
	behaviour.wholeMacroblockPrediction = version >= kVersion4_12;
	behaviour.strictHeader = version >= kVersion4_12;
	behaviour.wideVectorWrap = version >= kVersion4_12;
	behaviour.keepsQuantizers = version >= kVersion4_12;
	behaviour.sixteenBitBlocks = version >= kVersion5_02;
	behaviour.transposedTransform = version >= kVersion4_12;
	behaviour.byteScanResync = version >= kVersion4_12;
	behaviour.extendsWorkFrame = version < kVersion4_12;
	behaviour.repeatsGroups = version < kVersion4_12;
	return behaviour;
}

H263OutputStyle H263Qt::styleOf(Version version) {
	switch (version >= kVersion5_02 ? 2 : (version >= kVersion4_12 ? 1 : 0)) {
	case 1:
		return kH263Deblocked;
	case 2:
		return kH263Filtered;
	default:
		return kH263ComponentVideo;
	}
}

const Graphics::Surface *H263Qt::decodeFrame(Common::SeekableReadStream &stream) {
	const bool shownBefore = _drawnBefore;
	_drawnBefore = _drawn;

	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return nullptr;

	// a frame that gives no picture leaves the picture as it was
	if (!_decoder.decodeFrame(_sample.data(), size))
		return nullptr;

	// The later releases convert a picture only when the frame is drawn. When the frame before was
	// drawn too, they leave the blocks that the picture did not code as they were, which is why a
	// picture can differ from the one that a seek to the same frame shows. 3.0 converts every
	// picture, whole.
	if (_skipsUndrawn && !_drawn)
		return &_output.surface();

	// the converter of the decoder leaves the blocks that the picture did not code in the pixels of the
	// destination
	const bool all = _output.style() == kH263Direct ? false : !(_keepsBlocks && shownBefore);
	_output.update(_decoder, all);
	return &_output.surface();
}

// 3.0 hands the planes to component video as rows of groups of four bytes, the chroma samples
// repeated for two rows and their sign bit inverted, and the converter of component video makes the
// entries of a display of 256 colours from them. The later releases convert the planes themselves.
const Graphics::Surface *H263Qt::decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) {
	if (_version >= kVersion4_12 || !display.palette || display.colors == 0)
		return nullptr;

	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return nullptr;

	// a frame that gives no picture leaves the picture as it was
	if (!_decoder.decodeFrame(_sample.data(), size))
		return nullptr;

	const H263Frame &picture = _decoder.picture();
	const int rowBytes = 2 * _shownWidth;
	_rows.resize((size_t)rowBytes * _shownHeight);
	for (int y = 0; y < _shownHeight; y++) {
		const byte *luma = picture.plane[0].at(0, y);
		const byte *blue = picture.plane[1].at(0, y >> 1);
		const byte *red = picture.plane[2].at(0, y >> 1);
		byte *row = _rows.data() + (size_t)y * rowBytes;
		for (int x = 0; x < _shownWidth; x += 2) {
			row[2 * x] = luma[x];
			row[2 * x + 1] = blue[x >> 1] ^ 0x80;
			row[2 * x + 2] = luma[x + 1];
			row[2 * x + 3] = red[x >> 1] ^ 0x80;
		}
	}

	if (!_entries || !_entries->isFor(display.palette, display.colors))
		_entries.reset(new YuvEntries(_version, display.palette, display.colors));

	// the converter sees the picture that was written for it, which is a multiple of 8 pixels wide
	YuvEntries::Sampling sampling = YuvEntries::of(display, _shownWidth, _shownHeight);
	if (display.columns <= 0 || display.rows <= 0) {
		sampling.columns = MIN<int>(_imageWidth, _shownWidth);
		sampling.rows = MIN<int>(_imageHeight, _shownHeight);
	}

	if (!_indices.getPixels() || _indices.w != sampling.columns || _indices.h != sampling.rows) {
		_indices.free();
		_indices.create(sampling.columns, sampling.rows, Graphics::PixelFormat::createFormatCLUT8());
		memset(_indices.getPixels(), 0, (size_t)_indices.pitch * _indices.h);
	}

	_entries->convert(_rows.data(), rowBytes, _shownHeight, sampling, (byte *)_indices.getPixels(), _indices.pitch, display.misalignment);
	return &_indices;
}

} // End of anonymous namespace

Image::Codec *createH263Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new H263Qt(width, height, version);
}

} // End of namespace QuickTime
