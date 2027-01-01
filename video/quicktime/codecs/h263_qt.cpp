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
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/codecs/h263_decoder.h"
#include "video/quicktime/codecs/h263_output.h"

namespace QuickTime {

namespace {

/**
 * H.263 as a codec of the built-in set.
 *
 * The decoder gives the planes of the picture and the release turns them into
 * pixels: 3.0 hands them to the converter of component video, the later ones
 * smooth the edges of the blocks first and convert with tables of their own.
 * The pictures are of the smallest of the three sizes of the standard that
 * holds the video, and the picture that the codec shows is the part of it that
 * the video has, rounded up to whole blocks of eight pixels.
 */
class H263Qt : public QtCodec {
public:
	H263Qt(uint16 width, uint16 height, Version version) :
			_decoder(width, height, behaviourOf(version)),
			_output(styleOf(version), MIN<int>((width + 7) & ~7, _decoder.pictureWidth()), MIN<int>((height + 7) & ~7, _decoder.pictureHeight())),
			_drawn(true), _drawnBefore(true), _skipsUndrawn(version >= kVersion4_12),
			_keepsBlocks(version >= kVersion4_12) {}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return H263Output::pixelFormat(); }

	// A frame that no display gets, because it only builds the next one, has no bitmap type.
	void setOutput(OutputType type, uint8 bitmapType) override { _drawn = bitmapType != 0; }

private:
	static H263Behaviour behaviourOf(Version version);
	static H263OutputStyle styleOf(Version version);

	H263Decoder _decoder;
	H263Output _output;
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

	// The later releases convert a picture only when the frame is drawn. When the frame before was drawn too, they leave the blocks that
	// the picture did not code as they were, which is why a picture can differ from the one that a seek to the same frame shows. 3.0
	// converts every picture, whole.
	if (_skipsUndrawn && !_drawn)
		return &_output.surface();

	_output.update(_decoder, !(_keepsBlocks && shownBefore));
	return &_output.surface();
}

} // End of anonymous namespace

Image::Codec *createH263Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new H263Qt(width, height, version);
}

} // End of namespace QuickTime
