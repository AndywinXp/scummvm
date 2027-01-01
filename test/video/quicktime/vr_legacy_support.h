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

#ifndef TEST_VIDEO_QUICKTIME_VR_LEGACY_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_VR_LEGACY_SUPPORT_H

// What the tests of the first-generation players share: the reader of the recorded vectors, which
// are the output of the original code for the same input, and the folders of the data.
// QUICKTIME_VR_VECTORS names the folder of the vector files; without it the tests that read them
// pass at once.

#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "common/array.h"
#include "common/endian.h"
#include "common/events.h"
#include "common/keyboard.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/system.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"

namespace QuickTimeVrLegacyTest {

// One line of a vector file: the name of the function, the input bytes and the output bytes.
struct Vector {
	Common::String name;
	Common::Array<byte> input;
	Common::Array<byte> output;
};

inline int hexValue(char digit) {
	if (digit >= '0' && digit <= '9')
		return digit - '0';

	if (digit >= 'a' && digit <= 'f')
		return digit - 'a' + 10;

	if (digit >= 'A' && digit <= 'F')
		return digit - 'A' + 10;

	return -1;
}

inline void decodeHex(const char *text, uint length, Common::Array<byte> &bytes) {
	bytes.clear();
	for (uint i = 0; i + 1 < length; i += 2) {
		int high = hexValue(text[i]);
		int low = hexValue(text[i + 1]);
		if (high < 0 || low < 0)
			break;

		bytes.push_back((byte)(high * 16 + low));
	}
}

// Read the lines of a vector file that belong to one function (all of them for an empty name).
inline bool loadVectors(const Common::String &path, const char *function, Common::Array<Vector> &vectors) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

	uint position = 0;
	while (position < bytes.size()) {
		uint end = position;
		while (end < bytes.size() && bytes[end] != '\n')
			end++;

		const char *line = (const char *)&bytes[position];
		uint length = end - position;
		position = end + 1;

		if (length == 0 || line[0] == '#')
			continue;

		uint nameEnd = 0;
		while (nameEnd < length && line[nameEnd] != ' ')
			nameEnd++;

		uint inputStart = nameEnd + 1;
		uint inputEnd = inputStart;
		while (inputEnd < length && line[inputEnd] != ' ')
			inputEnd++;

		Vector vector;
		vector.name = Common::String(line, nameEnd);
		if (function && function[0] && vector.name != function)
			continue;

		if (inputStart > length)
			continue;

		decodeHex(line + inputStart, inputEnd - inputStart, vector.input);
		if (inputEnd + 1 <= length)
			decodeHex(line + inputEnd + 1, length - inputEnd - 1, vector.output);

		vectors.push_back(vector);
	}

	return true;
}

// The reader of the input blobs of the vectors: little endian words.
class VectorReader {
public:
	VectorReader(const Common::Array<byte> &bytes) : _bytes(bytes), _position(0) {}

	uint32 u32() {
		if (_position + 4 > _bytes.size())
			return 0;

		uint32 value = READ_LE_UINT32(&_bytes[_position]);
		_position += 4;
		return value;
	}

	// The next bytes, at most as many as are left.
	const byte *bytes(uint count) {
		const byte *result = _position < _bytes.size() ? &_bytes[_position] : nullptr;
		_position = _position + count > _bytes.size() ? _bytes.size() : _position + count;
		return result;
	}

	uint left() const { return _bytes.size() - _position; }

private:
	const Common::Array<byte> &_bytes;
	uint _position;
};

// Reaches the graphics manager of the null system of the tests: Cinepak asks the screen format of
// the system when it is created
class SystemGraphicsSlot : public ModularGraphicsBackend {
public:
	static GraphicsManager *&slot(ModularGraphicsBackend *backend) { return backend->*(&SystemGraphicsSlot::_graphicsManager); }
};

// The files are read through the file system of the host, which needs a system object, and the
// codecs of the tiles ask it for the screen format.
class SystemGuard {
public:
	SystemGuard() : _installed(false), _graphics(nullptr) {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		_installed = true;
		_graphics = new NullGraphicsManager();

		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();

		_graphics->initSize(16, 16, &format);
		SystemGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = _graphics;
#endif
	}

	~SystemGuard() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_installed) {
			SystemGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = nullptr;
			delete _graphics;
			Common::uninstall_null_g_system();
		}
#endif
	}

private:
	bool _installed;
	NullGraphicsManager *_graphics;
};

inline Common::Event mouseEvent(Common::EventType type, int x, int y) {
	Common::Event event;
	event.type = type;
	event.mouse = Common::Point(x, y);
	return event;
}

inline Common::Event keyEvent(Common::KeyCode keycode) {
	Common::Event event;
	event.type = Common::EVENT_KEYDOWN;
	event.kbd.keycode = keycode;
	return event;
}

// The key that has a virtual key code of Windows among the arrows: 37 left, 38 up, 39 right, and
// any other number is down.
inline Common::KeyCode arrowKey(int virtualKey) {
	switch (virtualKey) {
	case 37:
		return Common::KEYCODE_LEFT;
	case 38:
		return Common::KEYCODE_UP;
	case 39:
		return Common::KEYCODE_RIGHT;
	default:
		return Common::KEYCODE_DOWN;
	}
}

inline Common::String vectorFolder() {
	return QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_VECTORS");
}

} // End of namespace QuickTimeVrLegacyTest

#endif
