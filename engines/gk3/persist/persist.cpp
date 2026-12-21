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

#include "common/textconsole.h"

#include "gk3/base/point.h"
#include "gk3/base/ptr_array.h"
#include "gk3/base/rect.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vec4.h"
#include "gk3/gk3.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

const char *const Persist::kPersistErrorTexts[9] = {
	"Write error",
	"Read error",
	"Cannot create save file",
	"File not found",
	"Unrecognized format",
	"Corruption detected in save file",
	"Client code: unable to handle this save file version",
	"Core code: unable to handle this save file version",
	"Unknown error"
};

const char *const Persist::kPersistLoadErrorTexts[10] = {
	"Bad file format",
	"(DbLoad) Class does not exist",
	"(DbLoad) Lookup failure",
	"(DbLoad) Cannot instantiate abstract class",
	"(DbLoad) Contained type of class changed structure",
	"(DbLoad) Class version mismatch",
	"(DbLoad) Class size mismatch",
	"(DbSave) Unexpected leaf detected",
	"(XferSave) Attempt to resolve unregistered object",
	"(XferLoad) Lookup failure"
};

Persist::Persist(PersistSaveDb *saveDb, PersistLoadDb *loadDb, bool isSaving, bool isTextFormat) : _isSaving(isSaving), _isTextFormat(isTextFormat), _saveDb(saveDb), _loadDb(loadDb), _state(0), _inObject(false), _reporter(nullptr), _streamError(-1) {
}

Persist::~Persist() {
}

void Persist::enterState1(const char *name) {
	_state = 1;
}

void Persist::leaveState1() {
	_state = 0;
}

void Persist::enterState2(const char *name) {
	_state = 2;
}

void Persist::leaveState2() {
	_state = 0;
}

void Persist::enterState3(int32 serial) {
	_state = 3;
}

void Persist::leaveState3() {
	_state = 2;
}

void Persist::enterState4(const char *name) {
	_state = 4;
}

void Persist::leaveState4() {
	_state = 3;
}

void Persist::beginObject(const char *name) {
	_inObject = true;
}

void Persist::endObject() {
	_inObject = false;
}

void Persist::comment(const char *format, ...) {
}

bool Persist::logMember(void *owner, ClassInfo *ownerClass, void *member, ClassInfo *memberClass) {
	comment("member: type=%s, owner type=%s", memberClass->getName(), ownerClass->getName());
	return true;
}

void Persist::setReporter(SaveLoadReporter *reporter) {
	_reporter = reporter;
}

void Persist::setStreamError(int32 errorCode) {
	if (_streamError == -1)
		_streamError = errorCode;
}

const char *Persist::getErrorText(int32 errorCode) {
	if (errorCode < 0 || errorCode > kPersistUnknownError) {
		warning("Persist::getErrorText(): error code %d out of range", errorCode);
		return kPersistErrorTexts[kPersistUnknownError];
	}

	return kPersistErrorTexts[errorCode];
}

const char *Persist::getLoadErrorText(int32 errorCode) {
	if (errorCode < 0 || errorCode > 9) {
		warning("Persist::getLoadErrorText(): error code %d out of range", errorCode);
		return kPersistLoadErrorTexts[0];
	}

	return kPersistLoadErrorTexts[errorCode];
}

bool Persist::persistBool(Persist *persist, const char *name, bool *value, const bool *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistBoolText(name, value, defaultValue);

	return persist->persistBinaryBool(name, value, defaultValue);
}

bool Persist::persistBool(Persist *persist, const char *name, bool *value) {
	const bool defaultValue = false;

	return persistBool(persist, name, value, &defaultValue);
}

bool Persist::persistInt(Persist *persist, const char *name, int32 *value, const int32 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistIntText(name, value, defaultValue);

	return persist->persistBinaryInt(name, value, defaultValue);
}

bool Persist::persistDouble(Persist *persist, const char *name, double *value, const double *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistDoubleText(name, value, defaultValue);

	if (persist->persistBinary(name, value, 8))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistPointOrBytes(Persist *persist, const char *name, int32 *point, const int32 *defaultPoint) {
	if (persist->isTextFormat())
		return persist->persistPoint(name, point, defaultPoint);

	return persist->persistBinaryPoint(name, point, defaultPoint);
}

bool Persist::persistString(Persist *persist, const char *name, Common::String *value) {
	const Common::String defaultValue;

	return persistString(persist, name, value, &defaultValue);
}

bool Persist::persistString(Persist *persist, const char *name, Common::String *value, const Common::String *defaultValue) {
	if (persist->persistString(name, value, false))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistStringFlagged(Persist *persist, const char *name, Common::String *value) {
	return persist->persistString(name, value, true);
}

bool Persist::persistValue(Persist *persist, const char *name, uint32 *value) {
	const uint32 defaultValue = 0;

	return persistValue(persist, name, value, &defaultValue);
}

bool Persist::persistValue(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistTextValue(name, value, defaultValue);

	if (persist->persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistValue(Persist *persist, const char *name, int16 *value) {
	const int16 defaultValue = 0;

	return persistValue(persist, name, value, &defaultValue);
}

bool Persist::persistValue(Persist *persist, const char *name, int16 *value, const int16 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistTextValue(name, value, defaultValue);

	if (persist->persistBinary(name, value, 2))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistValue(Persist *persist, const char *name, uint16 *value, const uint16 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistTextValue(name, value, defaultValue);

	if (persist->persistBinary(name, value, 2))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistValue(Persist *persist, const char *name, float *value) {
	const float defaultValue = 0.0f;

	return persistValue(persist, name, value, &defaultValue);
}

bool Persist::persistValue(Persist *persist, const char *name, float *value, const float *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistTextValue(name, value, defaultValue);

	if (persist->persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistValue(Persist *persist, const char *name, int32 *value) {
	const int32 defaultValue = 0;

	return persistValue(persist, name, value, &defaultValue);
}

bool Persist::persistValue(Persist *persist, const char *name, int32 *value, const int32 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistTextValue(name, value, defaultValue);

	if (persist->persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistValue(Persist *persist, const char *name, char *value, const char *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistChar(name, value, defaultValue);

	if (persist->persistBinary(name, value, 1))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistByte(Persist *persist, const char *name, uint8 *value, const uint8 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistByteText(name, value, defaultValue);

	if (persist->persistBinary(name, value, 1))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistVec2(Persist *persist, const char *name, Vec2 *value, const Vec2 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistVec2Text(name, value, defaultValue);

	if (persist->persistBinary(name, value, 8))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistVec3(Persist *persist, const char *name, Vec3 *value) {
	return persistVec3(persist, name, value, &Vec3::zero);
}

bool Persist::persistVec3(Persist *persist, const char *name, Vec3 *value, const Vec3 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistTextVec3(name, value, defaultValue);

	if (persist->persistBinary(name, value, 12))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistVec4(Persist *persist, const char *name, Vec4 *value, const Vec4 *defaultValue) {
	if (persist->isTextFormat())
		return persist->persistVec4Text(name, value, defaultValue);

	if (persist->persistBinary(name, value, 16))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistVec4Default(Persist *persist, const char *name, Vec4 *value) {
	return persistVec4(persist, name, value, &Vec4::zero);
}

bool Persist::persistTransientPtr(Persist *persist, const char *name, void **value) {
	if (!persist->isSaving())
		*value = nullptr;

	return true;
}

bool Persist::persistPointWithDefault(Persist *persist, const char *name, int32 *point) {
	const int32 defaultPoint[2] = { 0, 0 };

	return persistPointOrBytes(persist, name, point, defaultPoint);
}

bool Persist::serializeRect(Persist *persist, const char *name, int32 *rect, const int32 *defaultRect) {
	if (persist->isTextFormat())
		return persist->serializeRectAsText(name, rect, defaultRect);

	if (persist->persistBinary(name, rect, 16))
		return true;

	rect[0] = defaultRect[0];
	rect[1] = defaultRect[1];
	rect[2] = defaultRect[2];
	rect[3] = defaultRect[3];
	return false;
}

bool Persist::persistRectWithDefault(Persist *persist, const char *name, int32 *rect) {
	const int32 defaultRect[4] = { 0, 0, 0, 0 };

	return serializeRect(persist, name, rect, defaultRect);
}

bool Persist::persistCurrentIndex(Persist *persist, const char *name, int32 *value) {
	const int32 defaultValue = 0;

	return persistInt(persist, name, value, &defaultValue);
}

bool Persist::persistBlob(Persist *persist, const char *name, Common::Array<byte> *blob) {
	bool result = true;
	int32 size = blob->size();
	const int32 defaultSize = 0;
	Common::String sizeName = Common::String(name) + "-size";

	if (!persistInt(persist, sizeName.c_str(), &size, &defaultSize))
		result = false;

	if (size < 0) {
		warning("Persist::persistBlob(): negative size %d for key '%s'", size, name);
		return false;
	}

	blob->resize(size);

	if (size && !persist->persistBinary(name, blob->begin(), size))
		return false;

	return result;
}

bool Persist::persistSystemTime(Persist *persist, const char *name, uint16 *systemTime) {
	static const char *const kFieldNames[8] = {
		"wYear", "wMonth", "wDayOfWeek", "wDay", "wHour", "wMinute", "wSecond", "wMilliseconds"
	};

	bool result = true;
	const uint16 defaultValue = 0;

	persist->beginObject(name);

	for (int32 i = 0; i < 8; i++) {
		if (!persistValue(persist, kFieldNames[i], &systemTime[i], &defaultValue))
			result = false;
	}

	persist->endObject();
	return result;
}

bool Persist::persistFourCC(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue) {
	char text[7];

	if (persist->isSaving()) {
		text[0] = '\'';
		text[1] = (char)(*value >> 24);
		text[2] = (char)(*value >> 16);
		text[3] = (char)(*value >> 8);
		text[4] = (char)*value;
		text[5] = '\'';
		text[6] = '\0';

		return persist->persistCharBuffer(name, text, 7, false);
	}

	bool result = persist->persistCharBuffer(name, text, 7, false);
	if (result) {
		if (text[0] != '\'' || text[5] != '\'')
			return false;

		*value = ((uint32)(byte)text[1] << 24) | ((uint32)(byte)text[2] << 16) | ((uint32)(byte)text[3] << 8) | (uint32)(byte)text[4];
	} else {
		*value = *defaultValue;
	}

	return result;
}

bool Persist::persistHexValue(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue) {
	if (persist->isTextFormat()) {
		if (persist->isSaving()) {
			Common::String text = Common::String::format("0x%08X", *value);
			char buffer[20];

			Gk3Engine::copyStringToBuffer(buffer, text, 20);
			return persist->persistCharBuffer(name, buffer, 20, false);
		}

		return persist->persistTextValue(name, value, defaultValue);
	}

	if (persist->persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistFourCCValue(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue) {
	if (persist->isTextFormat())
		return persistFourCC(persist, name, value, defaultValue);

	if (persist->persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistBoolText(const char *name, bool *value, const bool *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistBoolText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistIntText(const char *name, int32 *value, const int32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString((uint32)*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			uint32 number = 0;

			if (Gk3Engine::fromString(text.c_str(), &number)) {
				*value = (int32)number;
			} else {
				warning("Persist::persistIntText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextValue(const char *name, uint32 *value, const uint32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistTextValue(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextValue(const char *name, int16 *value, const int16 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistTextValue(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextValue(const char *name, float *value, const float *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistTextValue(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextValue(const char *name, int32 *value, const int32 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistTextValue(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextValue(const char *name, uint16 *value, const uint16 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistTextValue(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistDoubleText(const char *name, double *value, const double *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistDoubleText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistChar(const char *name, char *value, const char *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistChar(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistByteText(const char *name, uint8 *value, const uint8 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(*value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistByteText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistVec2Text(const char *name, Vec2 *value, const Vec2 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistVec2Text(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistTextVec3(const char *name, Vec3 *value, const Vec3 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistTextVec3(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistVec4Text(const char *name, Vec4 *value, const Vec4 *defaultValue) {
	bool result = true;

	if (_isSaving) {
		Common::String text = Gk3Engine::toString(value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			if (!Gk3Engine::fromString(text.c_str(), value)) {
				warning("Persist::persistVec4Text(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				*value = *defaultValue;
			}
		} else {
			*value = *defaultValue;
		}
	}

	return result;
}

bool Persist::persistPoint(const char *name, int32 *point, const int32 *defaultPoint) {
	bool result = true;

	if (_isSaving) {
		Point value(point[0], point[1]);
		Common::String text = Gk3Engine::toString(&value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			Point value(point[0], point[1]);

			if (Gk3Engine::fromString(text.c_str(), &value)) {
				point[0] = value.x;
				point[1] = value.y;
			} else {
				warning("Persist::persistPoint(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				point[0] = defaultPoint[0];
				point[1] = defaultPoint[1];
			}
		} else {
			point[0] = defaultPoint[0];
			point[1] = defaultPoint[1];
		}
	}

	return result;
}

bool Persist::serializePointAsText(const char *name, int32 *point, const int32 *defaultPoint) {
	bool result = true;

	if (_isSaving) {
		Point value(point[0], point[1]);
		Common::String text = Gk3Engine::toString(&value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			Point value(point[0], point[1]);

			if (Gk3Engine::fromString(text.c_str(), &value)) {
				point[0] = value.x;
				point[1] = value.y;
			} else {
				warning("Persist::serializePointAsText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				point[0] = defaultPoint[0];
				point[1] = defaultPoint[1];
			}
		} else {
			point[0] = defaultPoint[0];
			point[1] = defaultPoint[1];
		}
	}

	return result;
}

bool Persist::serializeRectAsText(const char *name, int32 *rect, const int32 *defaultRect) {
	bool result = true;

	if (_isSaving) {
		Rect value(rect[0], rect[1], rect[2], rect[3]);
		Common::String text = Gk3Engine::toString(&value);

		persistString(name, &text, false);
	} else {
		Common::String text;

		result = persistString(name, &text, false);
		if (result) {
			Rect value(rect[0], rect[1], rect[2], rect[3]);

			if (Gk3Engine::fromString(text.c_str(), &value)) {
				rect[0] = value.left;
				rect[1] = value.top;
				rect[2] = value.right;
				rect[3] = value.bottom;
			} else {
				warning("Persist::serializeRectAsText(): unable to convert value '%s' for key '%s'", text.c_str(), name);
				result = false;
				rect[0] = defaultRect[0];
				rect[1] = defaultRect[1];
				rect[2] = defaultRect[2];
				rect[3] = defaultRect[3];
			}
		} else {
			rect[0] = defaultRect[0];
			rect[1] = defaultRect[1];
			rect[2] = defaultRect[2];
			rect[3] = defaultRect[3];
		}
	}

	return result;
}

bool Persist::persistBinaryInt(const char *name, int32 *value, const int32 *defaultValue) {
	if (persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistBinaryBool(const char *name, bool *value, const bool *defaultValue) {
	uint8 flag = *value ? 1 : 0;

	if (persistBinary(name, &flag, 1)) {
		*value = flag != 0;
		return true;
	}

	*value = *defaultValue;
	return false;
}

bool Persist::persistBinaryUInt(const char *name, uint32 *value, const uint32 *defaultValue) {
	if (persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistBinaryDword(const char *name, uint32 *value, const uint32 *defaultValue) {
	if (persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistBinaryPoint(const char *name, Point *point, const Point *defaultPoint) {
	if (persistBinary(name, point, 8))
		return true;

	point->x = defaultPoint->x;
	point->y = defaultPoint->y;
	return false;
}

bool Persist::persistBinaryPoint(const char *name, int32 *point, const int32 *defaultPoint) {
	if (persistBinary(name, point, 8))
		return true;

	point[0] = defaultPoint[0];
	point[1] = defaultPoint[1];
	return false;
}

bool Persist::persistBinaryByte(const char *name, uint8 *value, const uint8 *defaultValue) {
	if (persistBinary(name, value, 1))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistBinaryFloat(const char *name, float *value, const float *defaultValue) {
	if (persistBinary(name, value, 4))
		return true;

	*value = *defaultValue;
	return false;
}

bool Persist::persistBinaryVec3(const char *name, float *value, const float *defaultValue) {
	if (persistBinary(name, value, 12))
		return true;

	value[0] = defaultValue[0];
	value[1] = defaultValue[1];
	value[2] = defaultValue[2];
	return false;
}

bool Persist::persistBinaryVec2(const char *name, float *value, const float *defaultValue) {
	if (persistBinary(name, value, 8))
		return true;

	value[0] = defaultValue[0];
	value[1] = defaultValue[1];
	return false;
}

bool Persist::persistVec2Range(const char *name, Vec2 *first, Vec2 *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistVec2Range(first, last, &scope);
	return result;
}

bool Persist::persistVec2Range(Vec2 *first, Vec2 *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Vec2 *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistVec2(this, key.c_str(), current, &Vec2::zero))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVec3Range(Vec3 *first, Vec3 *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Vec3 *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistVec3(this, key.c_str(), current, &Vec3::zero))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVec3ListNodes(Common::List<Vec3>::iterator first, Common::List<Vec3>::iterator last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Common::List<Vec3>::iterator current = first; current != last; ++current) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistVec3(this, key.c_str(), &*current, &Vec3::zero))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistFloatRange(const char *name, float *first, float *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistFloatRange(first, last, &scope);
	return result;
}

bool Persist::persistFloatRange(float *first, float *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const float defaultValue = 0.0f;

	for (float *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistValue(this, key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistUIntRange(uint32 *first, uint32 *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const uint32 defaultValue = 0;

	for (uint32 *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistValue(this, key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistBoolRange(const char *name, bool *first, bool *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistBoolRangeElements(first, last, &scope);
	return result;
}

bool Persist::persistBoolRangeElements(bool *first, bool *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const bool defaultValue = false;

	for (bool *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistBool(this, key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointRange(const char *name, int32 *first, int32 *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistPointRangeElements(first, last, &scope);
	return result;
}

bool Persist::persistPointRangeElements(int32 *first, int32 *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const int32 defaultPoint[2] = { 0, 0 };

	for (int32 *current = first; current != last; current += 2) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistPointOrBytes(this, key.c_str(), current, defaultPoint))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistIntArray(const char *name, PtrArray *array, bool memberScope) {
	PersistScope scope(this, name, memberScope ? kScopeMember : kScopeNone);
	bool result = persistIntArrayCount(array, &scope);
	const int32 defaultValue = 0;

	for (int32 i = 0; i < array->_count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);
		int32 value = (int32)(intptr)array->_items[i];

		if (!persistValue(this, key.c_str(), &value, &defaultValue))
			result = false;

		array->_items[i] = (void *)(intptr)value;
	}

	return result;
}

bool Persist::persistIntArrayCount(PtrArray *array, const PersistScope *scope) {
	int32 count = array->_count;
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistIntArrayCount(): negative count %d", count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::persistIntArrayElements(int32 *first, int32 *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;
	const int32 defaultValue = 0;

	for (int32 *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistValue(this, key.c_str(), current, &defaultValue))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistContainerCount(PtrArray *container, const PersistScope *scope) {
	int32 count = container->_count;
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistContainerCount(): negative count %d for key '%s'", count, key.c_str());
		count = 0;
	}

	container->ensureCapacity(count);
	container->_count = count;
	return result;
}

bool Persist::persistPtrArray(const char *name, PtrArray *array, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 autoDelete = array->_ownsItems;
	Common::String autoDeleteKey = scope.getName() + "-autoDelete";
	bool result = persistValue(this, autoDeleteKey.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->_ownsItems = autoDelete != 0;

	if (!persistPtrArrayCount(array, &scope))
		result = false;

	for (int32 i = 0; i < array->_count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);

		if (!persistCString(key.c_str(), (char **)&array->_items[i], false))
			result = false;
	}

	return result;
}

bool Persist::persistPtrArrayElements(PtrArray *array, ClassInfo *classInfo) {
	bool result = true;

	for (int32 i = 0; i < array->_count; i++) {
		Common::String key = Gk3Engine::toString(i);

		if (!persistInstanceReference(key.c_str(), &array->_items[i], classInfo))
			result = false;
	}

	return result;
}

bool Persist::persistPtrArrayCount(PtrArray *array, const PersistScope *scope) {
	bool result = true;
	uint32 count = array->_count;
	Common::String key = scope->getName() + "-count";

	if (_isTextFormat) {
		if (_isSaving) {
			Common::String text = Gk3Engine::toString(count);

			persistString(key.c_str(), &text, false);
		} else {
			Common::String text;

			result = persistString(key.c_str(), &text, false);
			if (result && !Gk3Engine::fromString(text.c_str(), &count)) {
				warning("Persist::persistPtrArrayCount(): unable to convert value '%s' for key '%s'", text.c_str(), key.c_str());
				result = false;
			}
		}
	} else {
		result = persistBinaryUInt(key.c_str(), &count, &count);
	}

	if ((int32)count < 0) {
		warning("Persist::persistPtrArrayCount(): negative count %d", (int32)count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::persistPtrListHeader(PtrArray *array, const PersistScope *scope) {
	int32 autoDelete = array->_ownsItems;
	Common::String key = scope->getName() + "-autoDelete";
	bool result = persistValue(this, key.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->_ownsItems = autoDelete != 0;

	if (!persistPtrListCount(array, scope))
		return false;

	return result;
}

bool Persist::persistPtrListCount(PtrArray *array, const PersistScope *scope) {
	int32 count = array->_count;
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistPtrListCount(): negative count %d", count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::serializeStringVector(const char *name, Common::Array<Common::String> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = serializeStringVectorCount(vector, &scope);

	if (!serializeStringVectorElements(vector->begin(), vector->end(), &scope))
		result = false;

	return result;
}

bool Persist::serializeIntVectorRange(const char *name, int32 *first, int32 *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistIntArrayElements(first, last, &scope);
	return result;
}

bool Persist::serializeStringVectorCount(Common::Array<Common::String> *vector, const PersistScope *scope) {
	int32 count = vector->size();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::serializeStringVectorCount(): negative count %d", count);
		count = 0;
	}

	vector->resize(count);
	return result;
}

bool Persist::serializeStringVectorElements(Common::String *first, Common::String *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Common::String *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		if (!persistString(this, key.c_str(), current))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistStringRange(const char *name, Common::String *first, Common::String *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = serializeStringVectorElements(first, last, &scope);
	return result;
}

bool Persist::serializeMapStringToString(const char *name, Common::StableMap<Common::String, Common::String, StringLessNoCase> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	int32 count = 0;
	const int32 defaultIndex = 0;
	const Common::String emptyValue;
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		count = map->size();
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!persistString(this, valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			Common::String value;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!persistString(this, valueName.c_str(), &value, &emptyValue))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

bool Persist::persistMapStringVec4(const char *name, Common::StableMap<Common::String, Vec4, StringLessNoCase> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	int32 count = 0;
	const int32 defaultIndex = 0;
	const Common::String emptyValue;
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		count = map->size();
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<Common::String, Vec4, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!persistVec4(this, valueName.c_str(), &it->second, &Vec4::zero))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			Vec4 value;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key, &emptyValue))
				result = false;

			if (!persistVec4Default(this, valueName.c_str(), &value))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

bool Persist::persistIntIntMap(const char *name, Common::StableMap<int32, int32> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	int32 count = 0;
	const int32 defaultIndex = 0;
	const int32 defaultValue = 0;
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		count = map->size();
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<int32, int32>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int32 key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistValue(this, keyName.c_str(), &key, &defaultValue))
				result = false;

			if (!persistValue(this, valueName.c_str(), &it->second, &defaultValue))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int32 key;
			int32 value;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistValue(this, keyName.c_str(), &key))
				result = false;

			if (!persistValue(this, valueName.c_str(), &value, &defaultValue))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

} // End of namespace Gk3
