// DbJsonUtil: JsonUtil-style json files (same folder, same layout) with an extra jsonObjPath argument,
// so values can be put in nested objects: "JsonObjectList/Object1" -> root["JsonObjectList"]["Object1"].
// An empty jsonObjPath puts values at the top level, exactly like JsonUtil.
//
// Inside each object, values are grouped by type like JsonUtil does:
//     "int", "float", "string", "form", "intList", "floatList", "stringList", "formList"
// Keys and object path names are found ignoring case. Keys are saved with the case of the last Set / Add,
// object names with the case they were created with.
// Forms are saved as "0x<local id>|<plugin name>", or "0x<full id>" for forms created in game.
//
// Comments: JsonCpp keeps // comments when reading and writes them back, attached to the value after them. Comments at the top
// of the file (above the first "{") belong to the root. Comments just below an object's "{" belong to its first member, so
// HeaderComment moves them to the new first member when members are added or removed. Minified saves have no comments.
//
// Files are loaded on first use and kept in memory. Changes are written by Save(), and on game save (OnSaveGame).
// On loading a save, unsaved changes are dropped and files are read again from disk (OnPreLoadGame), like JsonUtil.
//
// Needs JsonCpp (add_requires("jsoncpp") / add_packages("jsoncpp")).

#include <cstdint>
#include <json/json.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include "RE/T/TESForm.h"
#include "DbJsonUtil.h"
#include "GeneralFunctions.h"

namespace DbJsonUtil {
	struct JsonFile {
		std::filesystem::path path;   // as given (the map key is lower case)
		Json::Value root{ Json::objectValue };
		bool        dirty = false;
		bool        good = true;
		std::string errors;
	};

	std::mutex filesMutex;
	std::unordered_map<std::string, JsonFile> files;   // normalized lower case path -> file

	// ---- helpers ----

	//relative to skyrim's root folder. Use "Data/MyFile.json" E.G to put in data.
	std::filesystem::path GetFilePath(std::string fileName) {
		
		if (!gfuncs::ToLowerCase(fileName).ends_with(".json")) {
			fileName += ".json";
		}
		return std::filesystem::path(fileName).lexically_normal();
	}

	void ReadFile(const std::filesystem::path& path, JsonFile& file) {
		file.root = Json::Value(Json::objectValue);
		file.good = true;
		file.errors.clear();
		file.dirty = false;

		std::error_code ec;
		if (!std::filesystem::exists(path, ec)) {
			return;   // a new file
		}

		std::ifstream in(path, std::ios::binary);
		std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

		Json::CharReaderBuilder builder;
		std::unique_ptr<Json::CharReader> reader{ builder.newCharReader() };
		Json::Value root;
		std::string errors;
		if (!text.empty() && !reader->parse(text.data(), text.data() + text.size(), &root, &errors)) {
			file.good = false;
			file.errors = errors;
			logger::error("DbJsonUtil: couldn't parse {}: {}", path.generic_string(), errors);
			return;
		}
		if (root.isObject()) {
			file.root = root;
		}
	}

	bool WriteFile(const std::filesystem::path& path, JsonFile& file, bool minify) { 
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);

		Json::StreamWriterBuilder builder;
		builder["indentation"] = minify ? "" : "\t";
		// a // comment runs to the end of the line, so a minified file (one line) can't have any
		builder["commentStyle"] = minify ? "None" : "All";
		builder["emitUTF8"] = true;
		builder["precision"] = 15;
		builder["precisionType"] = "significant";
		
		std::unique_ptr<Json::StreamWriter> writer{ builder.newStreamWriter() };

		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) {
			logger::error("DbJsonUtil: couldn't write {}", path.generic_string());
			return false;
		}
		writer->write(file.root, &out);
		file.dirty = false;
		return true;
	}

	// The file, loaded on first use. filesMutex must be locked.
	JsonFile& GetFile(const std::string& fileName) {
		auto path = GetFilePath(fileName);
		auto key = gfuncs::ToLowerCase(path.generic_string());
		auto it = files.find(key);
		if (it == files.end()) {
			it = files.emplace(key, JsonFile{}).first;
			it->second.path = path;
			ReadFile(path, it->second);
		}
		return it->second;
	}

	// The member name in obj that matches name ignoring case, or "".
	std::string FindMemberName(const Json::Value& obj, const std::string& name) {
		if (!obj.isObject()) {
			return "";
		}
		if (obj.isMember(name)) {
			return name;
		}
		for (const auto& member : obj.getMemberNames()) {
			if (_stricmp(member.c_str(), name.c_str()) == 0) {
				return member;
			}
		}
		return "";
	}

	// ---- comments ----

	// JsonCpp saves comments at the top of an object (just below its "{") as the comment before its first member.
	// Adding a member that sorts first, or removing the first one, would move them down or drop them.
	// This keeps them at the top:
	//     HeaderComment header(obj);   // before changing obj's members
	//     ...
	//     header.Restore(obj);         // after
	// If obj ends up with no members there's nowhere left to put them, and they're dropped.
	// Removes the comment before a value. JsonCpp has no call for it (setComment refuses ""), so the value is moved
	// into a new Value without comments, and the comments after it are put back.
	void ClearCommentBefore(Json::Value& value) {
		std::string sameLine = value.getComment(Json::commentAfterOnSameLine);
		std::string after = value.getComment(Json::commentAfter);
		Json::Value plain;
		plain.swapPayload(value);
		value = std::move(plain);
		if (!sameLine.empty()) {
			value.setComment(sameLine, Json::commentAfterOnSameLine);
		}
		if (!after.empty()) {
			value.setComment(after, Json::commentAfter);
		}
	}

	struct HeaderComment {
		std::string first;
		std::string comment;

		explicit HeaderComment(const Json::Value& obj) {
			if (obj.isObject() && !obj.empty()) {
				first = obj.begin().name();
				comment = obj[first].getComment(Json::commentBefore);
			}
		}

		void Restore(Json::Value& obj) const {
			if (comment.empty() || !obj.isObject() || obj.empty()) {
				return;
			}
			std::string newFirst = obj.begin().name();
			if (newFirst == first) {
				return;
			}
			if (obj.isMember(first)) {
				ClearCommentBefore(obj[first]);
			}
			Json::Value& value = obj[newFirst];
			std::string own = value.getComment(Json::commentBefore);
			value.setComment(own.empty() ? comment : comment + "\n" + own, Json::commentBefore);
		}
	};

	// Removes a member, keeping the object's top comments.
	void RemoveMember(Json::Value& obj, const std::string& name) {
		HeaderComment header(obj);
		obj.removeMember(name);
		header.Restore(obj);
	}

	// Adds a member (or sets it if it exists), keeping the object's top comments. Returns the member.
	Json::Value& AddMember(Json::Value& obj, const std::string& name, Json::Value value) {
		HeaderComment header(obj);
		obj[name] = std::move(value);
		header.Restore(obj);
		return obj[name];
	}

	// " my comment" -> "// my comment". Several lines (separated by \n) -> one // line each.
	std::string ToCommentLines(const std::string& comment) {
		std::string result;
		std::string line;
		auto addLine = [&]() {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			if (!result.empty()) {
				result += '\n';
			}
			result += line.starts_with("//") ? line : "//" + line;
			line.clear();
		};
		for (char c : comment) {
			if (c == '\n') {
				addLine();
			}
			else {
				line += c;
			}
		}
		addLine();
		return result;
	}

	// "// a\n// b" -> ["a", "b"] without the // and surrounding spaces. /* */ comments are returned whole.
	std::vector<std::string> GetCommentTexts(const std::string& comments) {
		auto trim = [](std::string text) {
			auto start = text.find_first_not_of(" \t\r");
			auto end = text.find_last_not_of(" \t\r");
			return start == std::string::npos ? std::string() : text.substr(start, end - start + 1);
		};
		std::vector<std::string> texts;
		std::size_t pos = 0;
		while (pos <= comments.size()) {
			auto end = comments.find('\n', pos);
			std::string line = comments.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
			std::string text = trim(line);
			if (text.starts_with("//")) {
				text = trim(text.substr(2));
			}
			if (!line.empty()) {
				texts.push_back(text);
			}
			if (end == std::string::npos) {
				break;
			}
			pos = end + 1;
		}
		return texts;
	}

	// The key's member name in a type group ("string", "intList", ...), found ignoring case, or "" if missing.
	// write: the key is being set. A missing key returns key, and a key found with different case is renamed to key's case,
	// so the case of the last Set / Add is what's saved (this also fixes keys saved in lower case by older versions).
	std::string FindKey(Json::Value& section, const std::string& key, bool write) {
		std::string member = FindMemberName(section, key);
		if (member.empty()) {
			if (!write) {
				return "";
			}
			AddMember(section, key, Json::Value());   // null until the caller sets it
			return key;
		}
		if (write && member != key) {
			HeaderComment header(section);
			Json::Value value;
			section.removeMember(member, &value);
			section[key] = std::move(value);
			header.Restore(section);
			return key;
		}
		return member;
	}

	// "A/B/C" -> ["A", "B", "C"]. Empty parts ("A//B", "/A/") are skipped.
	std::vector<std::string> SplitPath(const std::string& objPath) {
		std::vector<std::string> parts;
		std::string part;
		for (char c : objPath) {
			if (c == '/' || c == '\\') {
				if (!part.empty()) {
					parts.push_back(part);
				}
				part.clear();
			}
			else {
				part += c;
			}
		}
		if (!part.empty()) {
			parts.push_back(part);
		}
		return parts;
	}

	// The object at "A/B/C" under root ("" = root), or nullptr.
	// create: make missing objects. A value that isn't an object is never overwritten: that returns nullptr.
	Json::Value* FindJsonObject(Json::Value& root, const std::string& objPath, bool create) {
		Json::Value* current = &root;
		for (const auto& part : SplitPath(objPath)) {
			std::string member = FindMemberName(*current, part);
			if (member.empty()) {
				if (!create) {
					return nullptr;
				}
				member = part;
				AddMember(*current, member, Json::Value(Json::objectValue));
			}
			current = &(*current)[member];
			if (!current->isObject()) {
				return nullptr;
			}
		}
		return current->isObject() ? current : nullptr;
	}

	// The type group ("int", "stringList", ...) in the object at objPath, or nullptr.
	Json::Value* GetSection(JsonFile& file, const std::string& objPath, const char* section, bool create) {
		Json::Value* obj = FindJsonObject(file.root, objPath, create);
		if (!obj) {
			return nullptr;
		}
		if (!obj->isMember(section)) {
			if (!create) {
				return nullptr;
			}
			AddMember(*obj, section, Json::Value(Json::objectValue));
		}
		Json::Value* result = &(*obj)[section];
		return result->isObject() ? result : nullptr;
	}

	// ---- value types ----

	std::int32_t ToInt(const Json::Value& v, std::int32_t missing) {
		if (v.isInt()) {
			return v.asInt();
		}
		if (v.isNumeric()) {
			return static_cast<std::int32_t>(v.asDouble());
		}
		if (v.isBool()) {
			return v.asBool() ? 1 : 0;
		}
		return missing;
	}

	std::string FormToString(RE::TESForm* form) {
		if (!gfuncs::IsFormValid(form)) {
			return "";
		}
		auto* file = form->GetFile(0);
		if (!file || form->IsDynamicForm()) {
			return std::format("0x{:x}", form->GetFormID());
		}
		return std::format("0x{:x}|{}", form->GetLocalFormID(), file->GetFilename());
	}

	RE::TESForm* StringToForm(const std::string& s) {
		if (s.empty()) {
			return nullptr;
		}
		auto separator = s.find('|');
		std::string idText = s.substr(0, separator);
		RE::FormID id = 0;
		try {
			id = static_cast<RE::FormID>(std::stoul(idText, nullptr, 16));   // accepts "0x" in front
		}
		catch (...) {
			return nullptr;
		}
		
		RE::TESForm* akForm = nullptr;
		if (separator == std::string::npos) {
			akForm = RE::TESForm::LookupByID(id);
		}
		else {
			auto* dataHandler = RE::TESDataHandler::GetSingleton();
			if (dataHandler){
				akForm = dataHandler->LookupForm(id, s.substr(separator + 1));
			}
		}
		
		return gfuncs::IsFormValid(akForm, false, false) ? akForm : nullptr;
	}

	template <class T>
	struct Traits;

	template <>
	struct Traits<std::int32_t> {
		static constexpr const char* value = "int";
		static constexpr const char* list = "intList";
		static Json::Value  ToJson(std::int32_t v) { return Json::Value(v); }
		static std::int32_t FromJson(const Json::Value& v, std::int32_t missing) { return ToInt(v, missing); }
		static bool         Equal(const Json::Value& v, std::int32_t value) { return v.isNumeric() && ToInt(v, 0) == value; }
		static std::int32_t Empty() { return 0; }
	};

	template <>
	struct Traits<float> {
		static constexpr const char* value = "float";
		static constexpr const char* list = "floatList";

		// The double that the float's shortest decimal text means: 2.9f -> 2.9, not 2.9000000953674316.
		// It still reads back as exactly the same float.
		static Json::Value ToJson(float v) {
			char buffer[32];
			auto [end, ec] = std::to_chars(buffer, buffer + sizeof(buffer), v);
			if (ec != std::errc{}) {
				return Json::Value(static_cast<double>(v));
			}
			return Json::Value(std::strtod(std::string(buffer, end).c_str(), nullptr));
		}
		static float FromJson(const Json::Value& v, float missing) { return v.isNumeric() ? static_cast<float>(v.asDouble()) : missing; }
		static bool  Equal(const Json::Value& v, float value) { return v.isNumeric() && static_cast<float>(v.asDouble()) == value; }
		static float Empty() { return 0.0f; }
	};
	
	template <>
	struct Traits<std::string> {
		static constexpr const char* value = "string";
		static constexpr const char* list = "stringList";
		static Json::Value ToJson(const std::string& v) { return Json::Value(v); }
		static std::string FromJson(const Json::Value& v, const std::string& missing) { return v.isString() ? v.asString() : missing; }
		static bool        Equal(const Json::Value& v, const std::string& value) { return v.isString() && _stricmp(v.asCString(), value.c_str()) == 0; }
		static std::string Empty() { return ""; }
	};

	template <>
	struct Traits<RE::TESForm*> {
		static constexpr const char* value = "form";
		static constexpr const char* list = "formList";
		static Json::Value  ToJson(RE::TESForm* v) { return Json::Value(FormToString(v)); }
		static RE::TESForm* FromJson(const Json::Value& v, RE::TESForm* missing) {
			if (!v.isString()) {
				return missing;
			}
			auto* form = StringToForm(v.asString());
			return form ? form : missing;
		}
		static bool Equal(const Json::Value& v, RE::TESForm* value) {
			return v.isString() && _stricmp(v.asCString(), FormToString(value).c_str()) == 0;
		}
		static RE::TESForm* Empty() { return nullptr; }
	};

	// The list at key, or nullptr. create: make it if missing.
	template <class T>
	Json::Value* GetList(JsonFile& file, const std::string& objPath, const std::string& key, bool create) {
		Json::Value* section = GetSection(file, objPath, Traits<T>::list, create);
		if (!section) {
			return nullptr;
		}
		std::string member = FindKey(*section, key, create);
		if (member.empty()) {
			return nullptr;
		}
		Json::Value* list = &(*section)[member];
		if (create && list->isNull()) {
			Json::Value empty(Json::arrayValue);
			list->swapPayload(empty);   // just added by FindKey. swapPayload keeps the comments above it
		}
		return list->isArray() ? list : nullptr;
	}

	// ---- Papyrus: single values ----

	template <class T>
	T SetValue(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, T value) {
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			if (Json::Value* section = GetSection(file, objPath, Traits<T>::value, true)) {
				// swapPayload, not =: = would also replace the comments above the key
				Json::Value newValue = Traits<T>::ToJson(value);
				(*section)[FindKey(*section, key, true)].swapPayload(newValue);
				file.dirty = true;
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return value;
	}

	template <class T>
	T GetValue(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, T missing) {
		T result = missing;
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			if (Json::Value* section = GetSection(file, objPath, Traits<T>::value, false)) {
				std::string member = FindKey(*section, key, false);
				if (!member.empty()) {
					result = Traits<T>::FromJson((*section)[member], missing);
				}
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	bool UnsetValue(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key) {
		bool result = false;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		if (Json::Value* section = GetSection(file, objPath, Traits<T>::value, false)) {
			std::string member = FindKey(*section, key, false);
			if (!member.empty()) {
				RemoveMember(*section, member);
				file.dirty = true;
				result = true;
			}
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	bool HasValue(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key) {
		bool result = false;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		if (Json::Value* section = GetSection(file, objPath, Traits<T>::value, false)) {
			result = !FindKey(*section, key, false).empty();
		}
		filesMutex.unlock();
		return result;
	}

	// ---- Papyrus: lists ----

	// Returns the new index, or -1 if allowDuplicate is false and the value is already in the list.
	template <class T>
	std::int32_t ListAdd(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, T value, bool allowDuplicate) {
		std::int32_t result = -1;
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			if (Json::Value* list = GetList<T>(file, objPath, key, true)) {
				bool duplicate = false;
				if (!allowDuplicate) {
					for (const auto& v : *list) {
						if (Traits<T>::Equal(v, value)) {
							duplicate = true;
							break;
						}
					}
				}
				if (!duplicate) {
					list->append(Traits<T>::ToJson(value));
					file.dirty = true;
					result = static_cast<std::int32_t>(list->size()) - 1;
				}
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	T ListGet(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, std::int32_t index) {
		T result = Traits<T>::Empty();
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			Json::Value* list = GetList<T>(file, objPath, key, false);
			if (list && index >= 0 && index < static_cast<std::int32_t>(list->size())) {
				result = Traits<T>::FromJson((*list)[index], Traits<T>::Empty());
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// Returns the previous value at index.
	template <class T>
	T ListSet(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, std::int32_t index, T value) {
		T result = Traits<T>::Empty();
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			Json::Value* list = GetList<T>(file, objPath, key, false);
			if (list && index >= 0 && index < static_cast<std::int32_t>(list->size())) {
				result = Traits<T>::FromJson((*list)[index], Traits<T>::Empty());
				Json::Value newValue = Traits<T>::ToJson(value);
				(*list)[index].swapPayload(newValue);
				file.dirty = true;
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// Returns how many were removed.
	template <class T>
	std::int32_t ListRemove(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, T value, bool allInstances) {
		std::int32_t removed = 0;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		if (Json::Value* list = GetList<T>(file, objPath, key, false)) {
			Json::Value kept(Json::arrayValue);
			for (const auto& v : *list) {
				if ((allInstances || removed == 0) && Traits<T>::Equal(v, value)) {
					removed++;
					continue;
				}
				kept.append(v);
			}
			if (removed > 0) {
				list->swapPayload(kept);   // keeps the comments above the list
				file.dirty = true;
			}
		}
		filesMutex.unlock();
		return removed;
	}

	template <class T>
	bool ListInsertAt(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, std::int32_t index, T value) {
		bool result = false;
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			Json::Value* list = GetList<T>(file, objPath, key, true);
			if (list && index >= 0 && index <= static_cast<std::int32_t>(list->size())) {
				result = list->insert(static_cast<Json::ArrayIndex>(index), Traits<T>::ToJson(value));
				file.dirty = file.dirty || result;
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	bool ListRemoveAt(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, std::int32_t index) {
		bool result = false;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		Json::Value* list = GetList<T>(file, objPath, key, false);
		if (list && index >= 0 && index < static_cast<std::int32_t>(list->size())) {
			Json::Value removed;
			result = list->removeIndex(static_cast<Json::ArrayIndex>(index), &removed);
			file.dirty = file.dirty || result;
		}
		filesMutex.unlock();
		return result;
	}

	// Returns the previous size.
	template <class T>
	std::int32_t ListClear(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key) {
		std::int32_t result = 0;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		if (Json::Value* section = GetSection(file, objPath, Traits<T>::list, false)) {
			std::string member = FindKey(*section, key, false);
			if (!member.empty()) {
				const Json::Value& list = (*section)[member];
				result = list.isArray() ? static_cast<std::int32_t>(list.size()) : 0;
				RemoveMember(*section, member);
				file.dirty = true;
			}
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	std::int32_t ListCount(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key) {
		std::int32_t result = 0;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		if (Json::Value* list = GetList<T>(file, objPath, key, false)) {
			result = static_cast<std::int32_t>(list->size());
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	std::int32_t ListFind(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, T value) {
		std::int32_t result = -1;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);
		if (Json::Value* list = GetList<T>(file, objPath, key, false)) {
			for (Json::ArrayIndex i = 0; i < list->size(); i++) {
				if (Traits<T>::Equal((*list)[i], value)) {
					result = static_cast<std::int32_t>(i);
					break;
				}
			}
		}
		filesMutex.unlock();
		return result;
	}

	template <class T>
	bool ListHas(RE::StaticFunctionTag* tag, std::string fileName, std::string objPath, std::string key, T value) {
		return ListFind<T>(tag, fileName, objPath, key, value) != -1;
	}

	template <class T>
	std::vector<T> ListToArray(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key) {
		std::vector<T> result;
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			if (Json::Value* list = GetList<T>(file, objPath, key, false)) {
				result.reserve(list->size());
				for (const auto& v : *list) {
					result.push_back(Traits<T>::FromJson(v, Traits<T>::Empty()));
				}
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// Replaces the list with the array.
	template <class T>
	bool ListCopy(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string key, std::vector<T> copy) {
		bool result = false;
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			if (Json::Value* list = GetList<T>(file, objPath, key, true)) {
				Json::Value values(Json::arrayValue);
				for (const auto& v : copy) {
					values.append(Traits<T>::ToJson(v));
				}
				list->swapPayload(values);   // keeps the comments above the list
				file.dirty = true;
				result = true;
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// ---- Papyrus: files and objects ----

	// Reads the file from disk again, dropping unsaved changes.
	bool Load(RE::StaticFunctionTag*, std::string fileName) {
		filesMutex.lock();
		auto path = GetFilePath(fileName);
		JsonFile& file = files[gfuncs::ToLowerCase(path.generic_string())];
		file.path = path;
		ReadFile(path, file);
		bool good = file.good;
		filesMutex.unlock();
		return good;
	}

	bool Save(RE::StaticFunctionTag*, std::string fileName, bool minify) {
		filesMutex.lock();
		bool result = false;
		try {
			JsonFile& file = GetFile(fileName);
			result = WriteFile(GetFilePath(fileName), file, minify);
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// Removes the file from memory, saving it first if saveChanges and it has changes.
	bool Unload(RE::StaticFunctionTag*, std::string fileName, bool saveChanges, bool minify) {
		filesMutex.lock();
		auto path = GetFilePath(fileName);
		auto key = gfuncs::ToLowerCase(path.generic_string());
		bool result = false;
		auto it = files.find(key);
		if (it != files.end()) {
			if (saveChanges && it->second.dirty) {
				WriteFile(path, it->second, minify);
			}
			files.erase(it);
			result = true;
		}
		filesMutex.unlock();
		return result;
	}

	bool IsPendingSave(RE::StaticFunctionTag*, std::string fileName) {
		filesMutex.lock();
		auto it = files.find(gfuncs::ToLowerCase(GetFilePath(fileName).generic_string()));
		bool result = it != files.end() && it->second.dirty;
		filesMutex.unlock();
		return result;
	}

	bool IsGood(RE::StaticFunctionTag*, std::string fileName) {
		filesMutex.lock();
		bool result = GetFile(fileName).good;
		filesMutex.unlock();
		return result;
	}

	std::string GetErrors(RE::StaticFunctionTag*, std::string fileName) {
		filesMutex.lock();
		std::string result = GetFile(fileName).errors;
		filesMutex.unlock();
		return result;
	}

	bool JsonExists(RE::StaticFunctionTag*, std::string fileName) {
		std::error_code ec;
		return std::filesystem::exists(GetFilePath(fileName), ec);
	}

	// The member names of the object at jsonObjPath ("" = the top level), in alphabetical order (JsonCpp keeps members sorted).
	// E.G "JsonObjectList" -> ["Object1", "Object2"], "string" -> the string keys at the top level.
	// fullPaths: "JsonObjectList" -> ["JsonObjectList/Object1", "JsonObjectList/Object2"], with the names as saved in the file.
	std::vector<std::string> GetAllJsonKeys(RE::StaticFunctionTag*, std::string fileName, std::string objPath, bool fullPaths) {
		std::vector<std::string> result;
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);

			// walk the path to get the names as saved, so full paths use the file's case
			const Json::Value* obj = &file.root;
			std::string path;
			for (const auto& part : SplitPath(objPath)) {
				std::string member = FindMemberName(*obj, part);
				if (member.empty() || !(*obj)[member].isObject()) {
					obj = nullptr;
					break;
				}
				obj = &(*obj)[member];
				path = path.empty() ? member : path + "/" + member;
			}

			if (obj && obj->isObject()) {
				result = obj->getMemberNames();
				if (fullPaths && !path.empty()) {
					for (auto& name : result) {
						name = path + "/" + name;
					}
				}
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// Case insensitive: exactMatch = equal, otherwise name contains toFind.
	bool KeyMatches(const std::string& name, const std::string& toFind, bool exactMatch) {
		if (exactMatch) {
			return _stricmp(name.c_str(), toFind.c_str()) == 0;
		}
		return gfuncs::ToLowerCase(name).find(gfuncs::ToLowerCase(toFind)) != std::string::npos;
	}

	// Adds the full path of every member under obj (at any depth) whose name matches. Lists (arrays) have no keys, so they aren't searched.
	void FindKeysIn(const Json::Value& obj, const std::string& path, const std::string& toFind, bool exactMatch, std::vector<std::string>& result) {
		for (const auto& name : obj.getMemberNames()) {
			std::string childPath = path.empty() ? name : path + "/" + name;
			if (KeyMatches(name, toFind, exactMatch)) {
				result.push_back(childPath);
			}
			const Json::Value& child = obj[name];
			if (child.isObject()) {
				FindKeysIn(child, childPath, toFind, exactMatch, result);
			}
		}
	}

	// Finds keys at any depth under jsonObjPath ("" = the whole file) and returns their full paths, with the names as saved.
	// E.G FindAllJsonKeys(file, "JsonObjectList", "stringKeyA") -> ["JsonObjectList/Object1/string/stringKeyA", "JsonObjectList/Object2/string/stringKeyA"]
	std::vector<std::string> FindAllJsonKeys(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string keyToFind, bool exactMatch) {
		std::vector<std::string> result;
		if (keyToFind.empty()) {
			return result;
		}
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);

			// walk the path to get the names as saved, so results use the file's case
			const Json::Value* obj = &file.root;
			std::string path;
			for (const auto& part : SplitPath(objPath)) {
				std::string member = FindMemberName(*obj, part);
				if (member.empty() || !(*obj)[member].isObject()) {
					obj = nullptr;
					break;
				}
				obj = &(*obj)[member];
				path = path.empty() ? member : path + "/" + member;
			}

			if (obj && obj->isObject()) {
				FindKeysIn(*obj, path, keyToFind, exactMatch, result);
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	bool HasJsonObjPath(RE::StaticFunctionTag*, std::string fileName, std::string objPath) {
		filesMutex.lock();
		bool result = FindJsonObject(GetFile(fileName).root, objPath, false) != nullptr;
		filesMutex.unlock();
		return result;
	}

	// Removes the object at jsonObjPath and everything in it. "" clears the whole file, but keeps the comments at its top.
	bool ClearJsonObjPath(RE::StaticFunctionTag*, std::string fileName, std::string objPath) {
		bool result = false;
		filesMutex.lock();
		JsonFile& file = GetFile(fileName);

		// SplitPath, so "JsonObjectList/" is JsonObjectList and not the whole file
		auto parts = SplitPath(objPath);
		if (parts.empty()) {
			// the comments above the first "{" and just below it go above the "{", the only place left for them
			std::string top = file.root.getComment(Json::commentBefore);
			std::string bottom = file.root.getComment(Json::commentAfter);
			HeaderComment header(file.root);
			if (!header.comment.empty()) {
				top = top.empty() ? header.comment : top + "\n" + header.comment;
			}

			file.root = Json::Value(Json::objectValue);
			if (!top.empty()) {
				file.root.setComment(top, Json::commentBefore);
			}
			if (!bottom.empty()) {
				file.root.setComment(bottom, Json::commentAfter);
			}
			file.dirty = true;
			result = true;
		}
		else {
			std::string name = parts.back();
			parts.pop_back();
			std::string parentPath;
			for (auto& part : parts) {
				parentPath += part + "/";
			}
			if (Json::Value* parent = FindJsonObject(file.root, parentPath, false)) {
				std::string member = FindMemberName(*parent, name);
				if (!member.empty()) {
					RemoveMember(*parent, member);
					file.dirty = true;
					result = true;
				}
			}
		}
		filesMutex.unlock();
		return result;
	}

	// The comments at the top of the object at jsonObjPath (below its "{"), as saved: "// a\n// b".
	// For "" (the root): the comments above the first "{" and then the ones below it.
	std::string GetObjComments(JsonFile& file, const std::string& objPath) {
		std::string comments;
		if (Json::Value* obj = FindJsonObject(file.root, objPath, false)) {
			if (SplitPath(objPath).empty()) {
				comments = file.root.getComment(Json::commentBefore);   // above the first "{"
			}
			std::string header = HeaderComment(*obj).comment;            // below the "{"
			if (!header.empty()) {
				comments = comments.empty() ? header : comments + "\n" + header;
			}
		}
		return comments;
	}

	// All comment lines at the top of the object at jsonObjPath ("" = the top of the file), in order,
	// without the // and the spaces at the start and end: "// comment 1" -> "comment 1".
	std::vector<std::string> GetAllComments(RE::StaticFunctionTag*, std::string fileName, std::string objPath) {
		std::vector<std::string> result;
		filesMutex.lock();
		try {
			std::string comments = GetObjComments(GetFile(fileName), objPath);
			if (!comments.empty()) {
				result = GetCommentTexts(comments);
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	// Checks for a comment line at the top of the object at jsonObjPath, or at the top of the file for "".
	// Compared ignoring case, the // and spaces at the start and end: " comment 1" finds "// comment 1".
	// exactMatch false: a line that contains comment counts, like FindAllJsonKeys.
	bool HasComment(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string comment, bool exactMatch) {
		bool result = false;
		filesMutex.lock();
		try {
			std::string comments = GetObjComments(GetFile(fileName), objPath);
			auto wanted = GetCommentTexts(ToCommentLines(comment));
			if (!wanted.empty() && !comments.empty()) {
				for (auto& text : GetCommentTexts(comments)) {
					if (KeyMatches(text, wanted.front(), exactMatch)) {
						result = true;
						break;
					}
				}
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}
	
	// Adds comment lines at the top of the object at jsonObjPath (below its "{" and any comments already there),
	// or at the top of the file for "" (above the first "{"). " my comment" is written as "// my comment".
	// False if jsonObjPath isn't found, or the object is empty: JsonCpp keeps an object's comments on its first member.
	bool AddComment(RE::StaticFunctionTag*, std::string fileName, std::string objPath, std::string comment, bool allowDuplicates, bool exactMatch) {
		if (!allowDuplicates){
			if (HasComment(nullptr, fileName, objPath, comment, exactMatch)){
				return false;
			}
		}
		
		bool result = false;
		
		filesMutex.lock();
		try {
			JsonFile& file = GetFile(fileName);
			std::string lines = ToCommentLines(comment);
			Json::Value* target = nullptr;

			if (SplitPath(objPath).empty()) {
				target = &file.root;
			}
			else if (Json::Value* obj = FindJsonObject(file.root, objPath, false)) {
				if (obj->empty()) {
					logger::warn("DbJsonUtil AddComment: [{}] in {} is empty, a comment can't be added until it has something in it", objPath, fileName);
				}
				else {
					target = &(*obj)[obj->begin().name()];
				}
			}

			if (target) {
				std::string existing = target->getComment(Json::commentBefore);
				target->setComment(existing.empty() ? lines : existing + "\n" + lines, Json::commentBefore);
				file.dirty = true;
				result = true;
			}
		}
		catch (const std::exception& e) {
			logger::error("DbJsonUtil: {}", e.what());
		}
		filesMutex.unlock();
		return result;
	}

	
	// ---- game save / load: call from the plugin's SKSE message listener ----

	// kSaveGame: write every file with changes, like JsonUtil does when the game is saved.
	void OnSaveGame() {
		filesMutex.lock();
		for (auto& [key, file] : files) {
			if (file.dirty) {
				WriteFile(file.path, file, false);
			}
		}
		filesMutex.unlock();
	}

	// kPreLoadGame: drop unsaved changes, so files are read from disk again.
	void OnPreLoadGame() {
		filesMutex.lock();
		files.clear();
		filesMutex.unlock();
	}
	
	template <class T>
	void RegisterType(RE::BSScript::IVirtualMachine* vm, const std::string& name) {
		vm->RegisterFunction("Set" + name + "Value", "DbJsonUtil", SetValue<T>, true);
		vm->RegisterFunction("Get" + name + "Value", "DbJsonUtil", GetValue<T>, true);
		vm->RegisterFunction("Unset" + name + "Value", "DbJsonUtil", UnsetValue<T>, true);
		vm->RegisterFunction("Has" + name + "Value", "DbJsonUtil", HasValue<T>, true);
		vm->RegisterFunction(name + "ListAdd", "DbJsonUtil", ListAdd<T>, true);
		vm->RegisterFunction(name + "ListGet", "DbJsonUtil", ListGet<T>, true);
		vm->RegisterFunction(name + "ListSet", "DbJsonUtil", ListSet<T>, true);
		vm->RegisterFunction(name + "ListRemove", "DbJsonUtil", ListRemove<T>, true);
		vm->RegisterFunction(name + "ListInsertAt", "DbJsonUtil", ListInsertAt<T>, true);
		vm->RegisterFunction(name + "ListRemoveAt", "DbJsonUtil", ListRemoveAt<T>, true);
		vm->RegisterFunction(name + "ListClear", "DbJsonUtil", ListClear<T>, true);
		vm->RegisterFunction(name + "ListCount", "DbJsonUtil", ListCount<T>, true);
		vm->RegisterFunction(name + "ListFind", "DbJsonUtil", ListFind<T>, true);
		vm->RegisterFunction(name + "ListHas", "DbJsonUtil", ListHas<T>, true);
		vm->RegisterFunction(name + "ListToArray", "DbJsonUtil", ListToArray<T>, true);
		vm->RegisterFunction(name + "ListCopy", "DbJsonUtil", ListCopy<T>, true);
	}

	bool BindPapyrusFunctions(RE::BSScript::IVirtualMachine* vm) {
		vm->RegisterFunction("Load", "DbJsonUtil", Load, true);
		vm->RegisterFunction("Save", "DbJsonUtil", Save, true);
		vm->RegisterFunction("Unload", "DbJsonUtil", Unload, true);
		vm->RegisterFunction("IsPendingSave", "DbJsonUtil", IsPendingSave, true);
		vm->RegisterFunction("IsGood", "DbJsonUtil", IsGood, true);
		vm->RegisterFunction("GetErrors", "DbJsonUtil", GetErrors, true);
		vm->RegisterFunction("JsonExists", "DbJsonUtil", JsonExists, true);
		vm->RegisterFunction("GetAllJsonKeys", "DbJsonUtil", GetAllJsonKeys, true);
		vm->RegisterFunction("FindAllJsonKeys", "DbJsonUtil", FindAllJsonKeys, true);
		vm->RegisterFunction("HasJsonObjPath", "DbJsonUtil", HasJsonObjPath, true);
		vm->RegisterFunction("ClearJsonObjPath", "DbJsonUtil", ClearJsonObjPath, true);
		vm->RegisterFunction("AddComment", "DbJsonUtil", AddComment, true);
		vm->RegisterFunction("HasComment", "DbJsonUtil", HasComment, true);
		vm->RegisterFunction("GetAllComments", "DbJsonUtil", GetAllComments, true);

		RegisterType<std::int32_t>(vm, "Int");
		RegisterType<float>(vm, "Float");
		RegisterType<std::string>(vm, "String");
		RegisterType<RE::TESForm*>(vm, "Form");
		return true;
	}
}

