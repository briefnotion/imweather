#include "settings.h"

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace imw {

namespace {

using Json = nlohmann::json;

std::string folder_under_config(const char* name) {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) return std::string(xdg) + "/" + name;
    const char* home = std::getenv("HOME");
    if (home && *home) return std::string(home) + "/.config/" + name;
    return "";
}

bool file_exists(const std::string& path) { return std::ifstream(path).good(); }

// Read key into out if it is there. A value of the wrong type is left at its default
// and described in notes.
template <class T>
void read_key(const Json& object, const char* key, T& out, std::string& notes) {
    if (!object.contains(key)) return;
    try {
        object.at(key).get_to(out);
    } catch (const Json::exception&) {
        notes += std::string("'") + key + "' has the wrong type: using the default\n";
    }
}

// Keep value inside [low, high]; say so in notes if it had to move.
template <class T>
void keep_between(T& value, T low, T high, const char* name, std::string& notes) {
    const T before = value;
    value = std::min(std::max(value, low), high);
    if (value != before) {
        std::ostringstream line;
        line << "'" << name << "' = " << before << " is out of range: using " << value << "\n";
        notes += line.str();
    }
}

void read_settings(const Json& json, Settings& s, std::string& notes) {
    if (json.contains("location") && json["location"].is_object()) {
        const Json& place = json["location"];
        read_key(place, "name", s.place_name, notes);
        read_key(place, "lat", s.home.lat, notes);
        read_key(place, "lon", s.home.lon, notes);
    }
    read_key(json, "zoom_km", s.zoom_km, notes);
    read_key(json, "refresh_minutes", s.refresh_minutes, notes);
    read_key(json, "user_agent_contact", s.contact, notes);
    read_key(json, "remember_view", s.remember_view, notes);
    read_key(json, "cache_dir", s.cache_dir, notes);
    read_key(json, "gps_file", s.gps_file, notes);
    read_key(json, "moving_mph", s.moving_mph, notes);

    keep_between(s.home.lat, -MAX_CENTRE_LATITUDE, MAX_CENTRE_LATITUDE, "lat", notes);
    keep_between(s.home.lon, -180.0, 180.0, "lon", notes);
    keep_between(s.zoom_km, MIN_KM_ACROSS, MAX_KM_ACROSS, "zoom_km", notes);
    keep_between(s.refresh_minutes, MIN_REFRESH_MINUTES, 24 * 60, "refresh_minutes", notes);
    keep_between(s.moving_mph, 1.0, 30.0, "moving_mph", notes);
}

}  // namespace

std::string config_dir() { return folder_under_config("imweather"); }
std::string vtweather_config_dir() { return folder_under_config("vtweather"); }

Settings load_settings(const std::string& path, std::string& notes) {
    Settings settings;
    std::string file = path;
    if (file.empty()) {
        const std::string own = config_dir(), terminal = vtweather_config_dir();
        if (file_exists("settings.json")) file = "settings.json";
        else if (!own.empty() && file_exists(own + "/settings.json")) file = own + "/settings.json";
        else if (!terminal.empty() && file_exists(terminal + "/settings.json")) file = terminal + "/settings.json";
        else if (file_exists("settings.sample.json")) file = "settings.sample.json";
    } else if (!file_exists(file)) {
        notes += "settings file '" + file + "' not found: using the defaults\n";
        file.clear();
    }
    if (file.empty()) return settings;

    std::ifstream in(file);
    const Json json = Json::parse(in, nullptr, false);       // false: no exception
    if (json.is_discarded() || !json.is_object()) {
        notes += "settings file '" + file + "' is not valid JSON: using the defaults\n";
        return settings;
    }
    settings.source = file;
    read_settings(json, settings, notes);
    return settings;
}

std::string settings_save_path(const Settings& settings, bool explicit_path) {
    const std::string own = config_dir();
    const std::string& source = settings.source;
    const bool real_file = source != Settings().source;
    if (real_file && explicit_path) return source;
    if (real_file && source == "settings.json") return source;
    if (real_file && !own.empty() && source == own + "/settings.json") return source;
    return own.empty() ? "" : own + "/settings.json";
}

bool save_settings(const std::string& path, const Settings& settings, std::string& error) {
    if (path.empty()) { error = "there is nowhere to keep settings (no home folder)"; return false; }
    Json json = Json::object();
    if (file_exists(path)) {
        std::ifstream in(path);
        Json existing = Json::parse(in, nullptr, false);
        if (existing.is_discarded() || !existing.is_object()) {
            error = path + " is not valid JSON: fix it or move it away first";
            return false;
        }
        json = std::move(existing);
    }
    if (!json.contains("location") || !json["location"].is_object()) json["location"] = Json::object();
    json["location"]["name"] = settings.place_name;
    json["location"]["lat"] = settings.home.lat;
    json["location"]["lon"] = settings.home.lon;
    json["zoom_km"] = settings.zoom_km;
    json["refresh_minutes"] = settings.refresh_minutes;
    json["user_agent_contact"] = settings.contact;
    json["remember_view"] = settings.remember_view;
    json["cache_dir"] = settings.cache_dir;
    json["gps_file"] = settings.gps_file;
    json["moving_mph"] = settings.moving_mph;

    const std::string temporary = path + ".tmp";
    {
        std::error_code made;
        const std::filesystem::path folder = std::filesystem::path(path).parent_path();
        if (!folder.empty()) std::filesystem::create_directories(folder, made);
        std::ofstream out(temporary, std::ios::trunc);
        out << json.dump(2, ' ', false, Json::error_handler_t::replace) << "\n";
        out.flush();
        if (!out.good()) {
            error = "could not write " + temporary;
            std::remove(temporary.c_str());
            return false;
        }
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        error = "could not write " + path;
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}

std::string take_settings_option(int& argc, char** argv, const char* option) {
    for (int i = 1; i + 1 < argc; i++) {
        if (std::string(argv[i]) != option) continue;
        const std::string path = argv[i + 1];
        for (int j = i; j + 2 < argc; j++) argv[j] = argv[j + 2];
        argc -= 2;
        return path;
    }
    return "";
}

bool take_flag(int& argc, char** argv, const char* flag) {
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) != flag) continue;
        for (int j = i; j + 1 < argc; j++) argv[j] = argv[j + 1];
        argc -= 1;
        return true;
    }
    return false;
}

}  // namespace imw
