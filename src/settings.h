// Settings: where you are and a few options, read from a JSON file.
//
// The file is settings.json (your own, never committed) or, if there is none,
// settings.sample.json. --settings PATH names another file. A missing or damaged
// file never stops the program: the built-in defaults are used and `notes` says why.
#pragma once

#include <string>

#include "view.h"

namespace imw {

// The radar is updated about every 5 minutes, so asking more often only adds load to
// a free service. Whatever the file says, the refresh is never shorter than this.
constexpr int MIN_REFRESH_MINUTES = 5;

// Where the GPS position is read from (see gps_feed.h): a file in memory that rasfled2 keeps up to date.
constexpr const char* DEFAULT_GPS_FILE = "/dev/shm/exchange/gps.json";

struct Settings {
    // location and zoom_km: where the map starts when there is no remembered view (the name is not shown any more)
    std::string place_name = "Wichita, Kansas (sample)";
    GeoPoint home{37.69, -97.34};
    double zoom_km = 80;              // ground distance across the screen
    int refresh_minutes = MIN_REFRESH_MINUTES;
    std::string contact;              // for the User-Agent, optional
    bool remember_view = true;        // start where you were looking last time
    std::string cache_dir;            // where radar pictures and the last view are kept; "" = the usual place
    std::string gps_file = DEFAULT_GPS_FILE;   // the file the GPS position is read from; "" = no GPS
    double moving_mph = 5.0;          // at this speed and above the car counts as moving (an arrow; below it a +, and the position is held)
    std::string source = "built-in defaults";   // the file the settings came from
};

// Where imweather keeps what is yours: ~/.config/imweather (or $XDG_CONFIG_HOME/imweather). "" if there is no home folder.
std::string config_dir();
// The terminal version's folder, ~/.config/vtweather: what it has is read when imweather has nothing of its own yet (settings.json
// and places.json), and never written.
std::string vtweather_config_dir();

// Read the settings. path "" means: settings.json in the folder you run from, else settings.json in config_dir(), else the one in the
// terminal version's folder, else settings.sample.json, else the defaults. Anything odd (a missing file, a wrong type, a value out of range) is
// described in notes, one line each, and the default or the nearest allowed value is used.
Settings load_settings(const std::string& path, std::string& notes);

// Where changes to the settings are written. A file of your own is written back: the one named with --settings (explicit_path), the
// settings.json of the folder you run from, or the one in config_dir(). The terminal version's file, the sample and the defaults are never
// written over: changes go to settings.json in config_dir().
std::string settings_save_path(const Settings& settings, bool explicit_path);

// Write the settings to a file. What the file already holds that is not a setting of ours is kept, and a file that is not valid JSON is
// never written over (false, with error saying why). The folder is made if it is not there; the file is written whole or not at all.
bool save_settings(const std::string& path, const Settings& settings, std::string& error);

// Find an option such as "--settings PATH" in the command line, remove it from argv (so the library's own
// option reader does not see it) and return the path, or "" if it was not given.
std::string take_settings_option(int& argc, char** argv, const char* option = "--settings");

// Find a flag such as "--offline" in the command line, remove it from argv and say whether it
// was there.
bool take_flag(int& argc, char** argv, const char* flag);

}  // namespace imw
