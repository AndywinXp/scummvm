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

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/picture.h"
#include "video/quicktime/legacy/picture_decode.h"
#include "video/quicktime/legacy/picture_source.h"
#include "video/quicktime/legacy/video.h"
#include "video/quicktime/legacy/video_description.h"

namespace QuickTimeLegacy {

namespace {

const int32 kInvalidSampleDescription = -2041;

// The bytes of a row of the raw image that a movie gives a picture. 2.01 computes it in 16 bits:
// three bytes a pixel at 24 bits, else the words of the bits of a row and 31 added, bits 3 and 4 of
// the low byte cleared, shifted by 3. A depth over 32 is a depth of grey levels.
uint32 movieRowBytes(Version version, uint16 depth, uint16 width) {
	if (depth > 32)
		depth = (uint16)(depth - 32);

	if (version == QuickTime::kVersion2_01) {
		if (depth == 24)
			return (uint16)(3 * width);

		return (uint16)((uint16)((uint16)(depth * width) + 31) & 0xFFE7u) >> 3;
	}

	if (depth == 24)
		return 3u * width;

	return 4u * (((uint32)depth * width + 31) / 32);
}

// The pixels of a decoded image in the rows of the raw data of a picture: pixels of 8 bits and less
// packed with the first on the left, 16 bit words of five bits for each color (big-endian when
// asked), red, green and blue, or alpha, red, green and blue.
void packRows(const Graphics::Surface &image, uint16 width, uint16 height, uint16 depth, uint32 rowBytes, bool swapWords, byte *out) {
	const uint16 bits = depth > 32 ? (uint16)(depth - 32) : depth;

	for (uint16 y = 0; y < height; y++) {
		byte *row = out + (uint32)y * rowBytes;
		const byte *source = static_cast<const byte *>(image.getBasePtr(0, y));
		for (uint16 x = 0; x < width; x++) {
			switch (bits) {
			case 16: {
				const uint16 word = READ_UINT16(source + 2 * x);
				row[2 * x] = swapWords ? (byte)(word >> 8) : (byte)word;
				row[2 * x + 1] = swapWords ? (byte)word : (byte)(word >> 8);
				break;
			}
			case 24:
			case 32: {
				byte alpha, red, green, blue;
				const byte *p = source + (bits / 8) * x;
				const uint32 pixel = bits == 24 ? READ_UINT24(p) : READ_UINT32(p);
				image.format.colorToARGB(pixel, alpha, red, green, blue);
				if (bits == 32)
					row[4 * x] = alpha;

				row[bits / 8 * x + (bits == 32 ? 1 : 0)] = red;
				row[bits / 8 * x + (bits == 32 ? 2 : 1)] = green;
				row[bits / 8 * x + (bits == 32 ? 3 : 2)] = blue;
				break;
			}
			case 8:
				row[x] = source[x];
				break;
			case 4:
				row[x / 2] |= (x & 1) ? (source[x] & 0x0F) : (byte)(source[x] << 4);
				break;
			case 2:
				row[x / 4] |= (byte)((source[x] & 3) << (6 - 2 * (x % 4)));
				break;
			default:
				row[x / 8] |= (byte)((source[x] & 1) << (7 - x % 8));
				break;
			}
		}
	}
}

} // End of anonymous namespace

int32 VideoMedia::pictureNode(PictureHost &host, TimeValue time, PictureNode &node) {
	const uint32 record = _schedule.recordAtTime(time, QuickTime::FrameSchedule::kNoRecord, 0);
	const uint32 sampleId = record + 1;
	if (record == QuickTime::FrameSchedule::kNoRecord || sampleId > _schedule.count())
		return 1;

	const uint16 descriptionId = descriptionIdOf(sampleId);
	if (descriptionId == 0 || descriptionId > _descriptions.size())
		return 1;

	const QuickTime::SampleDescription &entry = _descriptions[descriptionId - 1]->entry();
	const Version version = host.version();

	// the node that holds the description: the codec's own pixels are written by the decompressor
	// of the description
	PictureNode source;
	source.codec = entry.format;
	source.width = entry.video.width;
	source.height = entry.video.height;
	source.depth = entry.video.depth;
	source.clutId = entry.video.clutId;
	source.hasColorTable = entry.video.hasColorTable;
	source.colorTable = entry.video.colorTable;
	source.hRes = entry.video.hRes;
	source.vRes = entry.video.vRes;
	source.descriptionVersion = entry.video.version;
	source.descriptionRevision = entry.video.revision;
	source.vendor = entry.video.vendor;
	source.temporalQuality = entry.video.temporalQuality;
	source.spatialQuality = entry.video.spatialQuality;

	RawNodeDecoder decoder(host);
	int32 error = decoder.open(source);
	if (error != 0)
		return error;

	// from the key frame to the sample, every sample that has data is decoded, so that the images
	// that build on the one before see it
	for (uint32 sample = keyFrameOf(sampleId); sample <= sampleId; sample++) {
		if (descriptionIdOf(sample) == 0)
			return kInvalidSampleDescription;

		uint32 size = 0;
		const ComponentResult read = readSample(sample, size);
		if (read != QuickTime::kNoErr)
			return read;

		if (size == 0)
			continue;

		error = decoder.decode(_sample.data(), size, (int32)_schedule.record(sample - 1).sample + 1);
		if (error != 0)
			return error;
	}

	// 2.01 and 2.12 say in the node the depth that the decompressor wrote; 1.1 keeps the depth of
	// the description
	const uint16 written = decoder.wantedDepth();
	const uint16 depth = version >= QuickTime::kVersion2_01 ? written : source.depth;
	uint32 rowBytes;
	if (version >= QuickTime::kVersion2_01) {
		rowBytes = movieRowBytes(version, depth, source.width);
	} else {
		const uint16 bits = depth > 32 ? (uint16)(depth - 32) : depth;
		rowBytes = bits == 24 ? (uint16)(3 * source.width) : (uint16)((uint16)((uint16)(source.width * bits) + 31) & 0xFFE7u) >> 3;
	}

	node = source;
	node.codec = MKTAG('r', 'a', 'w', ' ');
	node.depth = depth;
	node.compressorName.clear();
	node.dataSize = (uint32)source.height * rowBytes;
	node.sourceSize = version >= QuickTime::kVersion2_01 ? node.dataSize : 0;
	node.bitmap.rowBytes = (uint16)rowBytes;
	node.sourceKind = 1;
	node.headerVersionOpcode = 0x100;
	node.data.clear();
	node.data.resize(node.dataSize);

	// 16 bit images of a description of 16 bits are handed over as the big-endian words of a
	// picture
	const Graphics::Surface whole = decoder.surface().getSubArea(Common::Rect(source.width, source.height));
	packRows(whole, source.width, source.height, written, rowBytes, entry.video.depth == 16, node.data.data());
	return 0;
}

Picture *LegacyMovie::moviePicture(TimeValue time, int32 &error) {
	RuntimePictureHost *hostObject = new RuntimePictureHost(_runtime);
	Common::ScopedPtr<PictureHost> hostOwner(hostObject);
	PictureHost &host = *hostObject;
	LegacyTrack *videoTrack = nullptr;

	error = 0;
	for (uint i = 0; i < _tracks.size() && !videoTrack; i++) {
		if (_tracks[i]->video())
			videoTrack = _tracks[i];
	}

	if (time < 0 || time > duration()) {
		error = kInvalidTime;
		setError(error);
		return nullptr;
	}

	if (!videoTrack) {
		error = kNoVideoTrackInMovie;
		setError(error);
		return nullptr;
	}

	PictureNode node;
	error = videoTrack->video()->pictureNode(host, time, node);
	if (error == 1) {
		error = 0;
		return nullptr;
	}

	if (error != 0) {
		setError(error);
		return nullptr;
	}

	if (version() < QuickTime::kVersion2_01) {
		// 1.1: the picture is the size of the image, whatever the boxes of the movie say
		node.pictureFrame = PictureRect(0, 0, node.width, node.height);
		node.sourceRect = node.pictureFrame;
		node.bitmap.bounds = node.sourceRect;

		Common::Array<PictureNode> single;
		single.push_back(node);
		Picture *picture = Picture::fromNodes(host, single);
		picture->adoptHost(hostOwner.release());
		setError(0);
		return picture;
	}

	// the frame is the box of the movie, moved to the origin; the image goes where the matrices of
	// the movie and of the track put it
	const Common::Rect boxRect = box();
	const PictureRect frame(0, 0, boxRect.width(), boxRect.height());
	PictureRect place(0, 0, node.width, node.height);
	transformPictureRect(version(), math(), place, _matrix);
	transformPictureRect(version(), math(), place, videoTrack->matrix());
	place.offset(-boxRect.left, -boxRect.top);

	node.pictureFrame = frame;
	node.sourceRect = place;
	node.bitmap.bounds = place;

	// the colors of the movie: those of the description that has a table
	if (node.hasColorTable && version() >= QuickTime::kVersion2_12) {
		node.hasMovieColorTable = true;
		node.movieColorTable = node.colorTable;
	}

	Common::Array<PictureNode> nodes;
	nodes.push_back(node);
	Picture *picture = Picture::fromNodes(host, nodes);
	picture->adoptHost(hostOwner.release());
	setError(0);
	return picture;
}

Picture *LegacyMovie::posterPicture(int32 &error) {
	return moviePicture(_info ? _info->posterTime : 0, error);
}

// The pixels of a picture in the display of the movie, as the picture draws them into a window of its own size
static Graphics::Surface *drawnPicture(const Picture &picture, const QuickTime::DisplayModel &display, int32 &error) {
	PictureInfo info;
	error = picture.info(info);
	if (error != 0)
		return nullptr;

	Graphics::Surface *surface = new Graphics::Surface();
	surface->create(info.width, info.height, display.frameFormat());
	memset(surface->getPixels(), 0, (size_t)surface->pitch * surface->h);

	error = picture.draw(*surface, display, PictureRect(0, 0, info.width, info.height));
	if (error != 0) {
		surface->free();
		delete surface;
		return nullptr;
	}

	return surface;
}

Graphics::Surface *LegacyMovie::pictureAt(TimeValue time, int32 &error) {
	Common::ScopedPtr<Picture> picture(moviePicture(time, error));
	return picture ? drawnPicture(*picture, options().display, error) : nullptr;
}

Graphics::Surface *LegacyMovie::posterImage(int32 &error) {
	Common::ScopedPtr<Picture> picture(posterPicture(error));
	return picture ? drawnPicture(*picture, options().display, error) : nullptr;
}

} // End of namespace QuickTimeLegacy
