#include "PluginAPI.h"
#include "json.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using json = nlohmann::json;
namespace fs = std::filesystem;

static PluginTool methods[] = {
    {
        "fs_list_dir",
        "List directory entries.",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" }
            },
            "required": ["path"],
            "additionalProperties": false
        })"
    },
    {
        "fs_read_file",
        "Read a UTF-8 text file.",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" }
            },
            "required": ["path"],
            "additionalProperties": false
        })"
    },
    {
        "fs_write_file",
        "Write text into a file (overwrite).",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" },
                "content": { "type": "string" }
            },
            "required": ["path", "content"],
            "additionalProperties": false
        })"
    },
    {
        "fs_exists",
        "Check if a path exists.",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" }
            },
            "required": ["path"],
            "additionalProperties": false
        })"
    },
    {
        "fs_stat",
        "Get info about a path (type, size).",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" }
            },
            "required": ["path"],
            "additionalProperties": false
        })"
    },
    {
        "fs_mkdir",
        "Create a directory recursively.",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" }
            },
            "required": ["path"],
            "additionalProperties": false
        })"
    },
    {
        "fs_remove",
        "Remove a file or directory recursively.",
        R"({
            "$schema": "http://json-schema.org/draft-07/schema#",
            "type": "object",
            "properties": {
                "path": { "type": "string" }
            },
            "required": ["path"],
            "additionalProperties": false
        })"
    }
};

static std::string readTextFile(const fs::path& p) {
    std::ifstream file(p, std::ios::in | std::ios::binary);
    if (!file.is_open())
        throw std::runtime_error("Unable to open file for reading: " + p.string());

    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

static void writeTextFile(const fs::path& p, const std::string& content) {
    std::ofstream file(p, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!file.is_open())
        throw std::runtime_error("Unable to open file for writing: " + p.string());

    file << content;
}

static json ok(const json& data) {
    return json{
        {"success", true},
        {"data", data}
    };
}

static json fail(const std::string& msg) {
    return json{
        {"success", false},
        {"error", msg}
    };
}

const char* GetNameImpl() { return "filesystem"; }
const char* GetVersionImpl() { return "1.0.0"; }
PluginType GetTypeImpl() { return PLUGIN_TYPE_TOOLS; }

int InitializeImpl() {
    return 1;
}

char* HandleRequestImpl(const char* req) {
    json response;

    try {
        auto request = json::parse(req);

        std::string toolName = request["name"].get<std::string>();
        auto args = request["params"]["arguments"];

        if (toolName == "fs_exists") {
            fs::path p = args["path"].get<std::string>();
            response = ok({{"exists", fs::exists(p)}});

        } else if (toolName == "fs_list_dir") {
            fs::path p = args["path"].get<std::string>();

            if (!fs::exists(p))
                throw std::runtime_error("Path does not exist: " + p.string());

            if (!fs::is_directory(p))
                throw std::runtime_error("Path is not a directory: " + p.string());

            json entries = json::array();

            for (const auto& entry : fs::directory_iterator(p)) {
                json e;
                e["path"] = entry.path().string();
                e["filename"] = entry.path().filename().string();
                e["is_directory"] = entry.is_directory();
                e["is_file"] = entry.is_regular_file();
                entries.push_back(e);
            }

            response = ok({{"entries", entries}});

        } else if (toolName == "fs_read_file") {
            fs::path p = args["path"].get<std::string>();

            if (!fs::exists(p))
                throw std::runtime_error("File does not exist: " + p.string());

            if (!fs::is_regular_file(p))
                throw std::runtime_error("Not a regular file: " + p.string());

            std::string content = readTextFile(p);
            response = ok({{"content", content}});

        } else if (toolName == "fs_write_file") {
            fs::path p = args["path"].get<std::string>();
            std::string content = args["content"].get<std::string>();

            writeTextFile(p, content);
            response = ok({{"written", true}});

        } else if (toolName == "fs_stat") {
            fs::path p = args["path"].get<std::string>();

            if (!fs::exists(p))
                throw std::runtime_error("Path does not exist: " + p.string());

            json info;
            info["path"] = p.string();
            info["is_directory"] = fs::is_directory(p);
            info["is_file"] = fs::is_regular_file(p);

            if (fs::is_regular_file(p)) {
                info["size"] = fs::file_size(p);
            } else {
                info["size"] = nullptr;
            }

            response = ok(info);

        } else if (toolName == "fs_mkdir") {
            fs::path p = args["path"].get<std::string>();

            bool created = fs::create_directories(p);
            response = ok({{"created", created}});

        } else if (toolName == "fs_remove") {
            fs::path p = args["path"].get<std::string>();

            if (!fs::exists(p))
                throw std::runtime_error("Path does not exist: " + p.string());

            std::uintmax_t removed = fs::remove_all(p);
            response = ok({{"removed_count", removed}});

        } else {
            response = fail("Unknown tool name: " + toolName);
        }

    } catch (const std::exception& ex) {
        response = fail(ex.what());
    }

    std::string result = response.dump();

    char* buffer = new char[result.size() + 1];
#ifdef _WIN32
    strcpy_s(buffer, result.size() + 1, result.c_str());
#else
    strcpy(buffer, result.c_str());
#endif
    return buffer;
}

void ShutdownImpl() {}

int GetToolCountImpl() {
    return sizeof(methods) / sizeof(methods[0]);
}

const PluginTool* GetToolImpl(int index) {
    if (index < 0 || index >= GetToolCountImpl()) return nullptr;
    return &methods[index];
}

static PluginAPI plugin = {
    GetNameImpl,
    GetVersionImpl,
    GetTypeImpl,
    InitializeImpl,
    HandleRequestImpl,
    ShutdownImpl,
    GetToolCountImpl,
    GetToolImpl,
    nullptr,
    nullptr,
    nullptr,
    nullptr
};

extern "C" PLUGIN_API PluginAPI* CreatePlugin() {
    return &plugin;
}

extern "C" PLUGIN_API void DestroyPlugin(PluginAPI*) {
    // No cleanup needed
}
