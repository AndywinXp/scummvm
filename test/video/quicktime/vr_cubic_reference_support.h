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

#ifndef TEST_VIDEO_QUICKTIME_VR_CUBIC_REFERENCE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_VR_CUBIC_REFERENCE_SUPPORT_H

#include "common/array.h"

#include "video/quicktime/vr/cubic_camera.h"
#include "video/quicktime/vr/cubic_raster.h"

namespace QuickTimeVrCubicTest {

// The numbers of the cases: the same generator makes them for the original engine and for these
// tests.
class Generator {
public:
	explicit Generator(uint32 seed) : _seed(seed) {}

	uint32 next() {
		_seed = _seed * 1664525u + 1013904223u;
		return _seed >> 8;
	}

private:
	uint32 _seed;
};

// A byte of the picture of a face that depends on the face, the pixel and the channel.
inline byte texel(int face, int x, int y, int channel) {
	uint32 h = (uint32)face * 7919u + (uint32)x * 31u + (uint32)y * 17u * 977u + (uint32)channel * 101u + 12345u;

	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	h *= 0x2c1b3c6du;
	h ^= h >> 12;
	return (byte)(h >> 8);
}

inline uint64 hashBytes(const byte *data, uint size, uint64 hash) {
	for (uint i = 0; i < size; i++) {
		hash ^= data[i];
		hash *= 0x100000001b3ull;
	}

	return hash;
}

inline uint32 bitsOf(float value) {
	union {
		float f;
		uint32 u;
	} bits;

	bits.f = value;
	return bits.u;
}

inline float radians(double degrees) {
	return (float)(degrees * 0.017453292519943295);
}

// The layout that the original named by a depth or four characters.
inline QuickTimeVr::PixelKind kindOfCode(uint32 code) {
	switch (code) {
	case 0x42475241u:
		return QuickTimeVr::kPixelBgra32;

	case 0x4c353535u:
		return QuickTimeVr::kPixelRgb555Le;

	case 0x4c353635u:
		return QuickTimeVr::kPixelRgb565Le;

	case 0x10u:
		return QuickTimeVr::kPixelRgb555Be;

	case 0x18u:
		return QuickTimeVr::kPixelRgb24;

	case 0x20u:
		return QuickTimeVr::kPixelArgb32;

	default:
		return QuickTimeVr::kPixelIndexed8;
	}
}

// Six faces of noise, as the original is given them, and the picture that a camera sees of them.
class Cube {
public:
	Cube(QuickTimeVr::PixelKind kind, int viewWidth, int viewHeight, int faceWidth, int faceHeight)
			: _kind(kind), _viewWidth(viewWidth), _viewHeight(viewHeight), _camera(viewWidth, viewHeight) {
		int bytes = QuickTimeVr::bytesPerPixel(kind);

		for (int face = 0; face < 6; face++) {
			QuickTimeVr::CubicFace orientation;

			QuickTimeVr::cubicDefaultFace(face, orientation);
			QuickTimeVr::cubicFaceMatrix(faceWidth, faceHeight, orientation, _inverse[face]);

			int rowBytes = (faceWidth + 1) * bytes;

			_pixels[face].resize((uint)(rowBytes * (faceHeight + 1)));
			for (int y = 0; y < faceHeight; y++) {
				for (int x = 0; x < faceWidth; x++) {
					for (int c = 0; c < bytes; c++)
						_pixels[face][(uint)(y * rowBytes + x * bytes + c)] = texel(face, x, y, c);
				}
			}

			_textures[face].pixels = _pixels[face].data();
			_textures[face].rowBytes = rowBytes;
			_textures[face].width = faceWidth;
			_textures[face].height = faceHeight;
		}
	}

	void setOrientation(int face, const QuickTimeVr::CubicFace &orientation) {
		QuickTimeVr::cubicFaceMatrix(_textures[face].width, _textures[face].height, orientation, _inverse[face]);
	}

	QuickTimeVr::CubicCamera &camera() { return _camera; }

	// The first face that shows a point of the picture, and where in the face it does.
	bool project(float x, float y, int &face, float &faceX, float &faceY) {
		QuickTimeVr::CubicMatrix view;

		_camera.viewMatrix(view);
		for (int i = 0; i < 6; i++) {
			QuickTimeVr::CubicMatrix projection;

			QuickTimeVr::cubicMultiply(_inverse[i], view, projection);
			if (QuickTimeVr::cubicProjectToFace(projection, _textures[i].width, _textures[i].height, x, y, faceX, faceY)) {
				face = i;
				return true;
			}
		}

		face = -1;
		return false;
	}

	// Draw what the camera sees; the picture is filled first with a byte that no face is expected
	// to leave.
	bool draw(QuickTimeVr::CubicSampling sampling, Common::Array<byte> &picture) {
		QuickTimeVr::CubicMatrix view;
		QuickTimeVr::CubicMatrix projections[6];
		QuickTimeVr::CubicTarget target;
		int bytes = QuickTimeVr::bytesPerPixel(_kind);

		_camera.viewMatrix(view);
		for (int face = 0; face < 6; face++)
			QuickTimeVr::cubicMultiply(_inverse[face], view, projections[face]);

		picture.resize((uint)(_viewWidth * _viewHeight * bytes));
		for (uint i = 0; i < picture.size(); i++)
			picture[i] = 0x5A;

		target.pixels = picture.data();
		target.rowBytes = _viewWidth * bytes;
		target.width = _viewWidth;
		target.height = _viewHeight;
		target.kind = _kind;
		return QuickTimeVr::cubicRenderFaces(_textures, projections, 6, sampling, target);
	}

private:
	QuickTimeVr::PixelKind _kind;
	int _viewWidth;
	int _viewHeight;
	QuickTimeVr::CubicCamera _camera;
	QuickTimeVr::CubicMatrix _inverse[6];
	Common::Array<byte> _pixels[6];
	QuickTimeVr::CubicTexture _textures[6];
};

} // End of namespace QuickTimeVrCubicTest

#endif
