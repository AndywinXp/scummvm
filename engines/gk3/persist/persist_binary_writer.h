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

#ifndef GK3_PERSIST_PERSIST_BINARY_WRITER_H
#define GK3_PERSIST_PERSIST_BINARY_WRITER_H

#include "gk3/persist/persist_writer.h"

namespace Gk3 {

class PersistBinaryWriter : public PersistWriter {
public:
	PersistBinaryWriter(PersistSaveDb *owner, GOutputStream *stream);
	~PersistBinaryWriter() override;

	bool persistString(const char *name, Common::String *value, bool multiLine) override;
	bool persistCString(const char *name, char **value, bool multiLine) override;
	bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) override;
	bool persistBinary(const char *name, void *data, int32 size) override;

private:
	bool writeString(const char *text);
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_BINARY_WRITER_H
