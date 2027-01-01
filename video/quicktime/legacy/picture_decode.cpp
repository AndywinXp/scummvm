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

#include "video/quicktime/legacy/picture_decode.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/negotiation.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/video_description.h"

namespace QuickTimeLegacy {

void describeNode(const PictureNode &node, QuickTime::SampleDescription &entry) {
	entry.kind = QuickTime::kMediaVideo;
	entry.format = node.codec;
	entry.dataRefIndex = 1;
	QuickTime::VideoFields &video = entry.video;
	video.version = node.descriptionVersion;
	video.revision = node.descriptionRevision;
	video.vendor = node.vendor;
	video.temporalQuality = node.temporalQuality;
	video.spatialQuality = node.spatialQuality;
	video.width = node.width;
	video.height = node.height;
	video.hRes = node.hRes;
	video.vRes = node.vRes;
	video.dataSize = node.dataSize;
	video.depth = node.depth;
	video.clutId = node.clutId;
	video.compressorName = node.compressorName;
	video.hasColorTable = node.hasColorTable;
	video.colorTable = node.colorTable;
}

uint8 bitmapTypeOf(const QuickTime::DisplayModel &display, Version version) {
	switch (display.depth) {
	case 1:
		return QuickTime::kBitmapMono;
	case 2:
		return QuickTime::kBitmapDib;
	case 4:
		return QuickTime::kBitmapPacked4;
	case 8:
		return QuickTime::kBitmapIndex8;
	case 15:
		return QuickTime::kBitmapRgb555;
	case 16:
		return QuickTime::kBitmapRgb565;
	case 24:
		return QuickTime::kBitmapRgb888;
	default:
		return version >= QuickTime::kVersion2_12 ? QuickTime::kBitmapBgra32 : QuickTime::kBitmapDib;
	}
}

Graphics::PixelFormat rawFormatOf(uint16 wantedPixelSize) {
	switch (wantedPixelSize) {
	case 16:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case 24:
		return Graphics::PixelFormat::createFormatRGB24();
	case 32:
		return Graphics::PixelFormat::createFormatARGB32();
	default:
		return Graphics::PixelFormat::createFormatCLUT8();
	}
}

RawNodeDecoder::RawNodeDecoder(PictureHost &host)
	: _host(host), _display(QuickTime::DisplayModel::forDepth(32)), _converter(_display, host.version()), _wantedDepth(0), _height(0) {
}

RawNodeDecoder::~RawNodeDecoder() {
}

int32 RawNodeDecoder::open(const PictureNode &node) {
	const Version version = _host.version();

	describeNode(node, _entry);
	_description.reset(new VideoDescription(_host.components(), _entry, nullptr));
	if (!_description->isValid() || node.width == 0 || node.height == 0)
		return kInternalQuickTimeError;

	const uint8 bitmapType = bitmapTypeOf(_display, version);
	QuickTime::Matrix matrix;
	memset(&matrix, 0, sizeof(matrix));
	matrix.m[0][0] = 0x10000;
	matrix.m[1][1] = 0x10000;
	matrix.m[2][2] = 0x40000000;

	QuickTime::DecompressRequest query;
	query.width = _description->width();
	query.height = _description->height();
	query.depth = _description->depth();
	query.palette = _description->palette();
	query.paletteSize = (uint16)_description->paletteSize();
	query.sourceRect = Common::Rect(node.width, node.height);
	query.destRect = Common::Rect(node.width, node.height);
	query.matrix = version >= QuickTime::kVersion2_12 ? &matrix : nullptr;
	query.bitmapType = bitmapType;
	query.outputType = QuickTime::kOutputRaw;
	query.converter = &_converter;
	query.dither = _converter.ditherTable();
	query.sequenceId = 1;

	QuickTime::DecompressorChoice &choice = _description->choice();
	const QuickTime::ComponentResult found = QuickTime::findBestDecompressor(_host.components(), version, _description->codec(), bitmapType, query, choice);
	if (found == QuickTime::kCantOpenHandler)
		return kInternalQuickTimeError;

	const int32 invalid = version == QuickTime::kVersion2_12 ? -2041 : (int32)kInvalidTrack;
	if (found != QuickTime::kNoErr || choice.outputType != QuickTime::kOutputRaw)
		return invalid;

	_wantedDepth = choice.capabilities.wantedPixelSize;
	_height = node.height;

	const uint frameWidth = node.width + choice.capabilities.extendWidth;
	const uint frameHeight = node.height + choice.capabilities.extendHeight;
	const Graphics::PixelFormat format = rawFormatOf(_wantedDepth);
	if (frameWidth > 32000 || frameHeight > 32000 || (uint64)frameWidth * frameHeight * format.bytesPerPixel > (128u << 20))
		return version >= QuickTime::kVersion2_01 ? (int32)kInsufficientMemory : (int32)kQT1InsufficientMemory;

	_frame.create(frameWidth, frameHeight, format);
	_request = query;
	_request.outputType = choice.outputType;
	return 0;
}

int32 RawNodeDecoder::decode(const byte *data, uint32 size, int32 frameNumber) {
	static const byte kNothing = 0;
	QuickTime::DecompressRequest request = _request;

	request.compressed = data ? data : &kNothing;
	request.compressedSize = size;
	request.frameNumber = frameNumber;
	request.startRow = 0;
	request.stopRow = _height;
	request.firstBand = true;
	request.destination = _frame.surfacePtr();
	return QuickTime::callDecompressBand(_host.components(), _description->choice().instance, request);
}

} // End of namespace QuickTimeLegacy
