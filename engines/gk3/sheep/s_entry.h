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

#ifndef GK3_SHEEP_S_ENTRY_H
#define GK3_SHEEP_S_ENTRY_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

namespace Gk3 {

class SEntry {
public:
	virtual ~SEntry();

	virtual int32 getNameSize() const;
	virtual int32 getSize() const;
	virtual void writeName(Common::WriteStream *stream) const;
	virtual void write(Common::WriteStream *stream) const;
};

class SNamedEntry : public SEntry {
public:
	SNamedEntry();
	SNamedEntry(const SNamedEntry &other);
	~SNamedEntry() override;

	int32 getNameSize() const override;
	void writeName(Common::WriteStream *stream) const override;

	void setName(const char *name) { _name = name; }

protected:
	Common::String _name;
};

class SImportEntry : public SNamedEntry {
public:
	SImportEntry();
	SImportEntry(const SImportEntry &other);
	~SImportEntry() override;

	SImportEntry &operator=(const SImportEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

	const int32 *getParamTypes() const;
	int32 getReturnType() const { return _returnType; }
	void setReturnType(int32 returnType) { _returnType = returnType; }
	void addParamType(int32 type) { _paramTypes.push_back(type); }
	int32 getParamCount() const { return (int32)_paramTypes.size(); }

protected:
	int32 _returnType;
	Common::Array<int32> _paramTypes;
};

class SFunctionEntry : public SImportEntry {
public:
	SFunctionEntry();
	~SFunctionEntry() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

	void setCodeOffset(int32 codeOffset) { _codeOffset = codeOffset; }

private:
	int32 _codeOffset;
};

class SVariableEntry : public SNamedEntry {
public:
	SVariableEntry();
	~SVariableEntry() override;

	SVariableEntry &operator=(const SVariableEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

	int32 getType() const { return _type; }
	void setType(int32 type) { _type = type; }
	void setValue(int32 value) { _value = value; }

private:
	int32 _type;
	int32 _value;
};

class SStringEntryBase : public SEntry {
public:
	SStringEntryBase();
	SStringEntryBase(const SStringEntryBase &other);
	~SStringEntryBase() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

protected:
	Common::String _text;
};

class SStringEntry : public SStringEntryBase {
public:
	explicit SStringEntry(const char *text);
	~SStringEntry() override;

	SStringEntry &operator=(const SStringEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;
};

class SExportEntry : public SEntry {
public:
	explicit SExportEntry(int32 functionOffset);
	~SExportEntry() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

private:
	int32 _functionOffset;
};

class SIntEntry : public SEntry {
public:
	explicit SIntEntry(int32 value);
	~SIntEntry() override;

	SIntEntry &operator=(const SIntEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

private:
	int32 _value;
};

class SDebugEntry : public SEntry {
public:
	SDebugEntry(int32 codeOffset, int32 line);
	~SDebugEntry() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

private:
	int32 _kind;
	int32 _codeOffset;
	int32 _line;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_ENTRY_H
