// game.h -- where the game's files and testdrive-enhanced are, the file checks and starting the game.
#pragma once

#include <wx/string.h>

// The folder the launcher runs from.
wxString LauncherDir();

// Where things are by default, beside the launcher: "Game" (the DOS files), "Game Amiga" (the Amiga disk) and
// testdrive-enhanced(.exe).
wxString DefaultGameDir();
wxString DefaultAmigaDisk();
wxString DefaultProgram();

// Test Drive II, for its courses: "Game TD2" beside the launcher, with the files of its PC version; "Game TD2 ADF" with
// the disk images of its Amiga version, for the look of the courses; and "Amiga" in "Game TD2" with the files of the
// Amiga version, or its WHDLoad folder.
wxString DefaultTd2Dir();
wxString DefaultTd2Disks();
wxString DefaultTd2Whdload();
struct Td2Files {
    wxString courses;     // the courses that can be driven, "" if there are none
    int count = 0;        // and their number,
    int all = 0;          // of this many
    wxString scenery;     // those of them that get the Amiga version's trees, buildings and horizons
    int sceneries = 0;
    bool stations = false;  // the Amiga version's petrol stations' figures and the graffiti (pics, on the disk The Duel)
    bool germany = false;   // North Germany can be driven but without its scenery, which no disk has
    bool zipped = false;    // no disk image in `disks`, but .zip files
};
Td2Files FindTd2(const wxString& dir, const wxString& disks, const wxString& whdload);

// The first of the DOS game's own files missing from `dir`, or empty if they are all there.
wxString MissingGameFile(const wxString& dir);

// What the Amiga disk `path` holds: an .adf file, a folder with an .adf in it, or a folder with the files of
// the disk (it has td). Returns the name found (the .adf or "td"), or empty if there is none.
wxString FindAmigaDisk(const wxString& path);

// The Amiga features (testdrive-enhanced --amiga), in the order of the launcher's checkboxes.
struct AmigaFeature {
    const char* name;      // on the command line
    const char* setting;   // in settings.ini
    const char* label;
    const char* tip;
    bool look;             // only changes how the game looks: on the launcher's Graphics page
};
extern const AmigaFeature AMIGA_FEATURES[];
extern const int AMIGA_FEATURE_COUNT;

struct GameOptions {
    wxString program;       // testdrive-enhanced(.exe)
    wxString gameDir;       // --game-dir
    int scale = 3;          // --scale: the window is 320x240 times this
    bool fullscreen = false;  // --fullscreen
    bool biosKeys = false;  // --bios-keys
    bool siren = true;      // else --no-siren
    bool gtSound = true;    // else --no-gt-sound
    int resScale = 4;       // --res-scale: the picture is 320x200 times this
    bool spriteMax = true;  // --sprite-detail max (else auto)
    int frameRate = 60;     // --frame-rate: frames a second while driving (0 = as fast as possible)
    wxString keys;          // --keys: the keys not on their defaults (keys::Argument)
    wxString amiga;         // --amiga: the features chosen, comma separated; empty = the PC version
    wxString amigaDisk;     // --amiga-disk
    wxString td2Dir;        // --td2-dir; empty = where the game looks itself
    wxString td2Disks;      // --td2-disks, likewise
    wxString td2Whdload;    // --td2-whdload, likewise
    wxString crashSound;    // --crash-sound; empty = the game's own
};

// Puts the high scores of a course ("mountain", "master", ...; empty: of every course) back as they were before the first game: the Amiga's tables if options.amiga has
// "menu", else the DOS game's. On failure returns false and says why in `error`; `changed` is false when there was nothing to do.
bool ResetScores(const GameOptions& options, const wxString& course, bool& changed, wxString& error);

// Starts the game. On failure returns false and says why in `error`.
bool LaunchGame(const GameOptions& options, wxString& error);
