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

#include "common/util.h"

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/picture_source.h"
#include "video/quicktime/legacy/runtime.h"

namespace QuickTimeLegacy {

Version RuntimePictureHost::version() const {
	return _runtime.version();
}

QuickTime::ComponentManager &RuntimePictureHost::components() {
	return _runtime.components();
}

const FixMath &RuntimePictureHost::math() const {
	return _runtime.math();
}

void RuntimePictureHost::setError(int32 error) {
	_runtime.setError(error);
}

Picture::Picture(PictureHost &host) : _host(host), _isFile(false), _lastError(0) {
}

Picture::~Picture() {
}

// Read the header of the picture and of its first image. The reading goes on from the end of the
// header at every call that needs the images.
bool Picture::open(bool isFile, int32 &error) {
	PictureSource source(_host.version(), _host.math(), _bytes.data(), _bytes.size());
	PictureNode context;

	_isFile = isFile;
	error = isFile ? source.initFile(context) : source.initMemory(context);
	if (error != 0)
		return false;

	const uint32 readOffset = context.readOffset;
	if (!source.parseFirst(context)) {
		error = pictureErrorCode(_host.version(), kPictureNoPictureInFile);
		return false;
	}

	context.readOffset = readOffset;
	context.sourceKind = 0;
	_first = context;
	return true;
}

Picture *Picture::fromFile(PictureHost &host, Common::SeekableReadStream &file, int32 &error) {
	Picture *picture = new Picture(host);
	const int64 size = file.size();

	error = 0;
	if (size > 0) {
		picture->_bytes.resize((uint32)size);
		file.seek(0);
		if (file.read(picture->_bytes.data(), (uint32)size) != (uint32)size)
			picture->_bytes.clear();
	}

	if (!picture->open(true, error)) {
		host.setError(error);
		delete picture;
		return nullptr;
	}

	host.setError(0);
	return picture;
}

Picture *Picture::fromNodes(PictureHost &host, const Common::Array<PictureNode> &nodes) {
	if (nodes.empty())
		return nullptr;

	Picture *picture = new Picture(host);
	picture->_nodes = nodes;
	picture->_first = nodes[0];
	host.setError(0);
	return picture;
}

Picture *Picture::fromMemory(PictureHost &host, const byte *data, uint32 size, int32 &error) {
	Picture *picture = new Picture(host);

	error = 0;
	picture->_bytes.resize(size);
	if (size != 0)
		memcpy(picture->_bytes.data(), data, size);

	if (!picture->open(false, error)) {
		host.setError(error);
		delete picture;
		return nullptr;
	}

	host.setError(0);
	return picture;
}

// The size of the picture is the size of its frame; the depth names the colors of its first image.
int32 Picture::info(PictureInfo &info) const {
	const PictureNode &node = _first;

	info.codec = node.codec;
	info.reserved1 = node.reserved1;
	info.version = node.descriptionVersion;
	info.revision = node.descriptionRevision;
	info.vendor = node.vendor;
	info.temporalQuality = node.temporalQuality;
	info.spatialQuality = node.spatialQuality;
	info.width = (uint16)(node.pictureFrame.right - node.pictureFrame.left);
	info.height = (uint16)(node.pictureFrame.bottom - node.pictureFrame.top);

	if (node.headerVersionOpcode == 0xFFFE) {
		info.hRes = node.headerHRes;
		info.vRes = node.headerVRes;
	} else {
		info.hRes = node.hRes;
		info.vRes = node.vRes;
	}

	info.dataSize = node.dataSize;
	info.compressorName = node.compressorName;
	info.depth = node.depth;

	switch (node.depth) {
	case 16:
	case 24:
	case 32:
		info.clutId = -1;
		break;
	case 34:
	case 36:
	case 40:
		info.clutId = (int16)node.depth;
		break;
	default:
		info.clutId = node.clutId;
		break;
	}

	_host.setError(0);
	return 0;
}

// A picture without an extended header answers the resolution of its first image and the version of
// its format.
int32 Picture::fileHeader(PictureFileHeader &header) const {
	const PictureNode &node = _first;

	header.frame = node.pictureFrame;
	if (node.headerVersionOpcode == 0xFFFE) {
		for (int i = 0; i < 4; i++)
			header.sourceRect[i] = node.headerRect[i];

		header.hRes = node.headerHRes;
		header.vRes = node.headerVRes;
		header.version = node.headerVersionOpcode;
		header.revision = node.headerVersion;
		header.reserved = node.headerReserved;
	} else {
		header.hRes = node.hRes;
		header.vRes = node.vRes;
		header.version = node.bitmap.version;
	}

	_host.setError(0);
	return 0;
}

// Make the images of the picture: the nodes of the bitmaps and of the QuickTime opcodes of a
// picture, or the one image of a JPEG file.
int32 Picture::buildNodes(Common::Array<PictureNode> &nodes) const {
	PictureSource source(_host.version(), _host.math(), _bytes.data(), _bytes.size());
	const uint16 format = _first.bitmap.version;
	int32 error = 0;

	nodes.clear();
	if (!_nodes.empty()) {
		nodes = _nodes;
		_lastError = 0;
		return 0;
	}

	// 2.01 and 2.12 take the first image as it is when it needs nothing to be read: a solid
	// rectangle has no data.
	if (_host.version() >= QuickTime::kVersion2_01 && (_first.sourceKind != 0 || _first.sourceSize == 0)) {
		nodes.push_back(_first);
		_lastError = 0;
		return 0;
	}

	if (format == kPictureFormatV1 || format == kPictureFormatV2) {
		error = source.buildNodes(_first, nodes);
	} else if (format == kPictureFormatJpeg) {
		PictureNode node;
		error = source.buildJpegNode(_first, node);
		if (error == 0)
			nodes.push_back(node);
	} else {
		error = kInvalidDataRef;
	}

	_lastError = error;
	return error;
}

} // End of namespace QuickTimeLegacy
