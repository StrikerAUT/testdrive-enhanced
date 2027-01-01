// game.cpp -- the files the game needs, the Amiga features and starting the game.
#include "game.h"

#include <wx/dir.h>
#include <wx/ffile.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>

#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../src/adf.h"

const AmigaFeature AMIGA_FEATURES[] = {
    {"intro", "AmigaIntro", "Amiga &intro", "The Amiga title sequence instead of the DOS one.", false},
    {"menu", "AmigaMenu", "Amiga &menu", "The Amiga car selection, showroom, play-again menu and high scores.", false},
    {"dashboards", "AmigaDashboards", "Amiga das&hboards",
     "The Amiga cockpits: each car's dashboard, gauges, steering wheel and gear knob, with the roof, the window "
     "post, the hood and the mirror; the road fills the screen above them.", true},
    {"music", "AmigaMusic", "Amiga m&usic", "The Amiga songs, on an emulated Paula, instead of the PC speaker's.", false},
    {"engine", "AmigaEngine", "Amiga &engine sound",
     "The Amiga's sampled sounds while driving instead of the PC speaker's: the engine, which follows the revs and "
     "the gas, the turbo, the squealing tyres and the radar detector.", false},
    {"projection", "AmigaProjection", "Amiga &projection",
     "The road's shape as the Amiga draws it: gentler bends and crests, turning up to 90 degrees.", true},
    {"sky", "AmigaSky", "Amiga s&ky", "The Amiga's blue sky with drifting clouds instead of the mountains.", true},
    {"cliffs", "AmigaCliffs", "Amiga &cliffs", "The Amiga's brown rock face.", true},
    {"vehicles", "AmigaVehicles", "Amiga &vehicles",
     "The Amiga's truck, sports car, van, sedan and police car on the road and in the mirror, in turn with the EGA ones.", true},
    {"traffic", "AmigaTraffic", "Amiga &traffic speed",
     "The traffic drives as on the Amiga: at the speed limit, the RX-7 a quarter faster, its own speeds before "
     "the first sign, and slower in the outer lane of a wide road.", false},
    {"cops", "AmigaCops", "Amiga c&ops",
     "The Amiga police: a radar trap goes off at more than 15 mph over the limit, and the patrol car comes from "
     "further back at a steady 108 mph or more, tails you, passes you and stops you, but never near the end of a "
     "stage.", false},
    {"wide-roads", "AmigaWideRoads", "Amiga &wide roads",
     "The passing lanes of the first two stages, which the DOS version leaves out: the road widens to two "
     "lanes each way with lane marks.", false},
    {"signs", "AmigaSigns", "Amiga road &signs",
     "The Amiga's road signs and poles, with its speed limits of 30, 55 and 65 mph and the passing-lane and "
     "merge signs.", false},
};
const int AMIGA_FEATURE_COUNT = static_cast<int>(sizeof AMIGA_FEATURES / sizeof AMIGA_FEATURES[0]);

namespace {

// A file of `dir` whose name matches `name` as written, in upper or in lower case (case matters outside
// Windows); empty if there is none.
wxString FindFile(const wxString& dir, const wxString& name) {
    for (const wxString& n : {name, name.Upper(), name.Lower()}) {
        const wxString path = wxFileName(dir, n).GetFullPath();
        if (wxFileName::FileExists(path)) return path;
    }
    return wxString();
}

}  // namespace

wxString LauncherDir() { return wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath(); }

wxString DefaultGameDir() { return wxFileName(LauncherDir(), "Game").GetFullPath(); }
wxString DefaultAmigaDisk() { return wxFileName(LauncherDir(), "Game Amiga").GetFullPath(); }

wxString DefaultTd2Dir() { return wxFileName(LauncherDir(), "Game TD2").GetFullPath(); }

wxString DefaultTd2Disks() { return wxFileName(LauncherDir(), "Game TD2 ADF").GetFullPath(); }
wxString DefaultTd2Whdload() { return wxFileName(DefaultTd2Dir(), "Amiga").GetFullPath(); }

namespace {

// The Amiga files of Test Drive II where the game looks for them (src/td2_files.c).
class Td2Amiga {
public:
    Td2Amiga(const wxString& dir, const wxString& disks, const wxString& whdload) {
        if (!whdload.empty()) AddRoot(FilesRoot(whdload, 0));
        if (!dir.empty()) AddRoot(wxFileName(dir, "Amiga").GetFullPath());
        wxString folder = disks;
        if (wxFileName::FileExists(folder)) folder = wxFileName(folder).GetPath();
        if (folder.empty() || !wxFileName::DirExists(folder)) return;
        wxDir open(folder);
        wxString name;
        for (bool more = open.IsOpened() && open.GetFirst(&name, wxEmptyString, wxDIR_FILES); more; more = open.GetNext(&name)) {
            const wxString ext = wxFileName(name).GetExt().Lower();
            zips_ |= ext == "zip";
            if (ext != "adf" || disks_.size() >= 32) continue;
            wxLogNull quiet;
            wxFFile file(wxFileName(folder, name).GetFullPath(), "rb");
            if (!file.IsOpened() || file.Length() <= 0 || file.Length() > 0x400000) continue;
            std::vector<u8> data(static_cast<size_t>(file.Length()));
            Adf adf;
            if (file.Read(data.data(), data.size()) == data.size() && adf_open(&adf, data.data(), data.size()))
                disks_.push_back(std::move(data));
        }
    }

    bool Has(const char* dir, const wxString& name) const {
        for (const wxString& root : roots_)
            for (const wxFileName& path : {wxFileName(wxFileName(root, dir).GetFullPath(), name), wxFileName(root, name)})
                if (path.FileExists()) return true;
        const wxString path = wxString(dir) + "/" + name;
        for (const std::vector<u8>& data : disks_) {
            Adf adf;
            if (adf_open(&adf, data.data(), data.size()) && adf_find(&adf, path.utf8_str())) return true;
        }
        return false;
    }

    bool OnlyZips() const { return disks_.empty() && zips_; }

private:
    void AddRoot(const wxString& root) {
        if (!root.empty() && wxFileName::DirExists(root)) roots_.push_back(root);
    }

    // The folder in `dir`, or in one inside it, that has "scen" or the files of "scen" in it.
    static wxString FilesRoot(const wxString& dir, int depth) {
        if (!wxFileName::DirExists(dir)) return wxString();
        if (wxFileName::DirExists(wxFileName(dir, "scen").GetFullPath())) return dir;
        for (const char* mark : {"sc1_gasstation", "rock_gasstation", "euro_gasstation", "ger_gasstation"})
            if (wxFileName::FileExists(wxFileName(dir, mark).GetFullPath())) return dir;
        if (depth >= 3) return wxString();
        wxLogNull quiet;
        wxDir open(dir);
        wxString name;
        for (bool more = open.IsOpened() && open.GetFirst(&name, wxEmptyString, wxDIR_DIRS); more; more = open.GetNext(&name)) {
            const wxString found = FilesRoot(wxFileName(dir, name).GetFullPath(), depth + 1);
            if (!found.empty()) return found;
        }
        return wxString();
    }

    std::vector<wxString> roots_;
    std::vector<std::vector<u8>> disks_;
    bool zips_ = false;
};

}  // namespace

Td2Files FindTd2(const wxString& dir, const wxString& disks, const wxString& whdload) {
    // the stages of each course (src/course.c); North Germany is made of the others' stages
    static const struct { const char* name; const char* scenery; const char* stages[8]; } COURSES[] = {
        {"Master Scenery", "sc1", {"TDS20", "TDS21", "TDS22", "TDS23", "TDS24", "TDS25"}},
        {"California", "rock", {"CCC0", "CCC1", "CCC2", "CCC3", "CCC4", "CCC5", "CCC6"}},
        {"Europe", "euro", {"EC_0", "EC_1", "EC_2", "EC_3", "EC_4", "EC_5"}},
        {"North Germany", "ger", {"CCC6", "TDS22", "EC_3", "CCC2", "TDS24", "EC_5", "EC_1"}},
    };
    Td2Files found;
    const Td2Amiga amiga(dir, disks, whdload);
    const bool there = !dir.empty() && wxFileName::DirExists(dir);
    for (const auto& course : COURSES) {
        ++found.all;
        bool complete = there, scenery = true;
        int stages = 0;
        for (const char* stage : course.stages) {
            if (!stage) continue;
            if (complete) complete = !FindFile(dir, wxString(stage) + ".DAT").empty();
            scenery = scenery && amiga.Has("scen", wxString::Format("%s_roaddata%d", course.scenery, stages++));
        }
        if (!complete) continue;
        ++found.count;
        found.courses += (found.courses.empty() ? "" : ", ") + wxString(course.name);
        if (scenery) {
            ++found.sceneries;
            found.scenery += (found.scenery.empty() ? "" : ", ") + wxString(course.name);
        } else if (!strcmp(course.scenery, "ger")) {
            found.germany = true;
        }
    }
    found.stations = amiga.Has("pics", "road.shp") && amiga.Has("pics", "endgame.shp") && amiga.Has("cars", "f40.gas.p");
    found.zipped = amiga.OnlyZips();
    return found;
}

wxString DefaultProgram() {
    wxFileName name(LauncherDir(), "testdrive-enhanced");
#ifdef __WXMSW__
    name.SetExt("exe");
#endif
    return name.GetFullPath();
}

wxString MissingGameFile(const wxString& dir) {
    if (dir.empty() || !wxFileName::DirExists(dir)) return "TDEGA.EXE";
    for (const char* name : {"TDEGA.EXE", "CARS.TXT", "TDSND.SND"})
        if (FindFile(dir, name).empty()) return name;
    wxDir folder(dir);
    wxString pes;
    if (!folder.IsOpened() || !(folder.GetFirst(&pes, "*.PES", wxDIR_FILES) || folder.GetFirst(&pes, "*.pes", wxDIR_FILES)))
        return "the *.PES files";
    return wxString();
}

wxString FindAmigaDisk(const wxString& path) {
    if (path.empty()) return wxString();
    if (wxFileName::FileExists(path)) {
        wxFileName name(path);
        return name.GetExt().CmpNoCase("adf") == 0 ? name.GetFullName() : wxString();
    }
    if (!wxFileName::DirExists(path)) return wxString();
    if (!FindFile(path, "td").empty()) return "td";
    wxDir folder(path);
    wxString adf;
    if (folder.IsOpened() && (folder.GetFirst(&adf, "*.adf", wxDIR_FILES) || folder.GetFirst(&adf, "*.ADF", wxDIR_FILES)))
        return adf;
    return wxString();
}

bool ResetScores(const GameOptions& o, const wxString& course, bool& changed, wxString& error) {
    changed = false;
    std::vector<wxString> args{o.program, course.empty() ? wxString("--reset-scores") : "--reset-scores=" + course, "--game-dir", o.gameDir};
    if (!o.amiga.empty()) args.insert(args.end(), {"--amiga", o.amiga, "--amiga-disk", o.amigaDisk});
    std::vector<std::wstring> wide;
    for (const wxString& a : args) wide.push_back(a.ToStdWstring());
    std::vector<const wchar_t*> argv;
    for (const std::wstring& w : wide) argv.push_back(w.c_str());
    argv.push_back(nullptr);

    wxExecuteEnv env;
    env.cwd = wxFileName(o.program).GetPath();
    long code;
    {
        wxLogNull quiet;
        code = wxExecute(argv.data(), wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE, nullptr, &env);
    }
    changed = code == 0;
    if (code == 0 || code == 3) return true;  // 3: never saved, so already as they were
    error = code == -1 ? wxString::Format("Couldn't start %s.", wxFileName(o.program).GetFullName())
                       : wxString("The high scores couldn't be reset.");
    return false;
}

bool LaunchGame(const GameOptions& o, wxString& error) {
    if (!wxFileName::FileExists(o.program)) {
        error = wxString::Format("The game's program isn't there:\n\n%s", o.program);
        return false;
    }
    std::vector<wxString> args{o.program,
                               "--game-dir", o.gameDir,
                               "--scale", wxString::Format("%d", o.scale),
                               "--res-scale", wxString::Format("%d", o.resScale),
                               "--sprite-detail", o.spriteMax ? "max" : "auto",
                               "--frame-rate", wxString::Format("%d", o.frameRate)};
    if (o.fullscreen) args.push_back("--fullscreen");
    if (o.biosKeys) args.push_back("--bios-keys");
    if (!o.siren) args.push_back("--no-siren");
    if (!o.gtSound) args.push_back("--no-gt-sound");
    if (!o.keys.empty()) args.insert(args.end(), {"--keys", o.keys});
    if (!o.amiga.empty()) args.insert(args.end(), {"--amiga", o.amiga, "--amiga-disk", o.amigaDisk});
    if (!o.td2Dir.empty()) args.insert(args.end(), {"--td2-dir", o.td2Dir});
    if (!o.td2Disks.empty()) args.insert(args.end(), {"--td2-disks", o.td2Disks});
    if (!o.td2Whdload.empty()) args.insert(args.end(), {"--td2-whdload", o.td2Whdload});
    if (!o.crashSound.empty()) args.insert(args.end(), {"--crash-sound", o.crashSound});

    std::vector<std::wstring> wide;
    for (const wxString& a : args) wide.push_back(a.ToStdWstring());
    std::vector<const wchar_t*> argv;
    for (const std::wstring& w : wide) argv.push_back(w.c_str());
    argv.push_back(nullptr);

    wxExecuteEnv env;  // an empty variable map: the game inherits the launcher's environment
    env.cwd = wxFileName(o.program).GetPath();
    long pid;
    {
        wxLogNull quiet;  // wxExecute would show its own error box
        pid = wxExecute(argv.data(), wxEXEC_ASYNC, nullptr, &env);
    }
    if (pid == 0) {
        error = wxString::Format("Couldn't start %s.\n\n%s", wxFileName(o.program).GetFullName(),
                                 wxSysErrorMsgStr(wxSysErrorCode()));
        return false;
    }
    return true;
}
