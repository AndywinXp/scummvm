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

#ifndef GK3_SIDNEY_SIDNEY_EMAIL_FILE_H
#define GK3_SIDNEY_SIDNEY_EMAIL_FILE_H

#include "gk3/sidney/sidney_file.h"

namespace Gk3 {

class SidneyEMailFile : public SidneyFile {
public:
	explicit SidneyEMailFile(int type);
	explicit SidneyEMailFile(void *dynamicCtor);
	~SidneyEMailFile() override;

	bool isRead() const { return _read; }
	void setRead(bool read) { _read = read; }
	bool isAvailable() const { return _available; }
	void setAvailable(bool available) { _available = available; }

	static void serializeFieldsCallback(SidneyEMailFile *object, Persist *persist, int version);
	static SidneyEMailFile *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	bool _read;
	bool _available;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_EMAIL_FILE_H
