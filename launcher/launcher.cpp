// launcher.cpp -- the launcher window.
#include "launcher.h"

#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/hyperlink.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/simplebook.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/statbmp.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#ifdef __WXMSW__
#include <wx/msw/wrapcctl.h>
#include <shellapi.h>
#endif

#include "game.h"
#include "icon.h"
#include "settings.h"
#include "version.h"

const char* const APP_TITLE = "Test Drive Enhanced";

namespace {

const char* const WEBSITE = "https://github.com/StrikerAUT";
const char* const SOURCE = "https://github.com/StrikerAUT/testdrive-enhanced";
const char* const SUPPORT = "https://www.youtube.com/@preretro-gamingmitreini";
const char* const SECTION = "Game";

const int ID_VERSION = wxID_HIGHEST + 1, ID_OPTIONS = wxID_HIGHEST + 2, ID_AMIGA_FEATURES = wxID_HIGHEST + 3,
          ID_GRAPHICS = wxID_HIGHEST + 4, ID_KEY_BINDINGS = wxID_HIGHEST + 5, ID_ABOUT = wxID_HIGHEST + 6;
enum Page { PAGE_MAIN, PAGE_VERSION, PAGE_OPTIONS, PAGE_GRAPHICS, PAGE_AMIGA, PAGE_KEYS };
// The Game settings items, disabled while a page is open.
const int PAGE_ITEMS[] = {ID_VERSION, ID_OPTIONS, ID_GRAPHICS, ID_AMIGA_FEATURES, ID_KEY_BINDINGS};

// The width of the window's client area (DIP), the same in every launcher: the main page and the settings pages,
// and the wide one for a page that can't fit in it.
const int PAGE_WIDTH = 520, WIDE_PAGE_WIDTH = 780;
// The outer margin, the space between boxes and rows, and between a label and its control (DIP).
const int MARGIN = 12, GAP = 8, SMALL = 4;

const int MIN_SCALE = 1, MAX_SCALE = 6, DEFAULT_SCALE = 3;
const int MIN_RES = 1, MAX_RES = 8;
const int MAX_FRAME_RATE = 240;

#ifdef __WXMSW__
HRESULT CALLBACK AboutCallback(HWND hwnd, UINT msg, WPARAM, LPARAM lp, LONG_PTR) {
    if (msg == TDN_HYPERLINK_CLICKED)
        ShellExecuteW(hwnd, L"open", reinterpret_cast<LPCWSTR>(lp), nullptr, nullptr, SW_SHOWNORMAL);
    return S_OK;
}
#else
// A label and a link on one line, for the portable About box.
void AddLink(wxWindow* parent, wxSizer* sizer, const wxString& label, const wxString& text, const wxString& url) {
    auto* line = new wxBoxSizer(wxHORIZONTAL);
    line->Add(new wxStaticText(parent, wxID_ANY, label + " "), 0, wxALIGN_CENTER_VERTICAL);
    line->Add(new wxHyperlinkCtrl(parent, wxID_ANY, text, url), 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(line);
}
#endif

// The blue (i) whose tooltip explains the control, box or page it sits beside.
wxStaticBitmap* InfoIcon(wxWindow* parent, const wxString& text) {
    auto* icon = new wxStaticBitmap(parent, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_INFORMATION, wxART_MENU));
    icon->SetToolTip(text);
    return icon;
}

// The top of a page with more than one section, shown in place of the main one: a bold heading and, if given, an
// (i) after it that explains the page.
void AddHeading(wxWindow* page, wxSizer* all, const wxString& title, const wxString& info) {
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    auto* heading = new wxStaticText(page, wxID_ANY, title);
    heading->SetFont(page->GetFont().Bold().Scaled(1.2f));
    row->Add(heading, 0, wxALIGN_CENTER_VERTICAL);
    if (!info.empty()) row->Add(InfoIcon(page, info), 0, wxALIGN_CENTER_VERTICAL | wxLEFT, page->FromDIP(GAP));
    all->Add(row, 0, wxLEFT | wxRIGHT | wxTOP, page->FromDIP(MARGIN));
}

// Sets the status line under the Game files box's rows, wrapped to the width it has beside its icon on the main
// page, so a long line doesn't widen the window.
void SetStatus(wxStaticText* text, wxStaticBitmap* icon, const wxString& label) {
    auto* box = static_cast<wxStaticBox*>(text->GetParent());
    int top = 0, other = 0;
    box->GetBordersForSizer(&top, &other);
    text->SetLabel(label);
    text->Wrap(box->FromDIP(PAGE_WIDTH - 2 * MARGIN - 2 * GAP - SMALL) - 2 * other - icon->GetBestSize().x);
}

// A label, a text field and a Browse button in a row of a two-column grid.
wxTextCtrl* PathRow(wxWindow* parent, wxFlexGridSizer* grid, const wxString& label, const wxString& tip,
                    wxStaticText** labelOut, wxButton** browse) {
    auto* text = new wxStaticText(parent, wxID_ANY, label);
    grid->Add(text, 0, wxALIGN_CENTER_VERTICAL);
    if (labelOut) *labelOut = text;
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    auto* field = new wxTextCtrl(parent, wxID_ANY, wxEmptyString);  // fills the row
    field->SetToolTip(tip);
    *browse = new wxButton(parent, wxID_ANY, wxString::FromUTF8("B&rowse…"));
    row->Add(field, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, parent->FromDIP(GAP));
    row->Add(*browse, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(row, 1, wxEXPAND);
    return field;
}

// A label and a choice in a row of a two-column grid.
wxChoice* ChoiceRow(wxWindow* parent, wxFlexGridSizer* grid, const wxString& label, const wxString& tip) {
    grid->Add(new wxStaticText(parent, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto* choice = new wxChoice(parent, wxID_ANY);
    choice->SetToolTip(tip);
    grid->Add(choice, 0, wxALIGN_CENTER_VERTICAL);
    return choice;
}

Look LoadLook() {
    Look look;
    look.resScale = wxMax(MIN_RES, wxMin(MAX_RES, settings::GetInt(SECTION, "Resolution", look.resScale)));
    look.spriteMax = settings::GetInt(SECTION, "SpriteDetailMax", 1) != 0;
    look.frameRate = wxMax(0, wxMin(MAX_FRAME_RATE, settings::GetInt(SECTION, "FrameRate", look.frameRate)));
    return look;
}

void SaveLook(const Look& look) {
    settings::SetInt(SECTION, "Resolution", look.resScale);
    settings::SetInt(SECTION, "SpriteDetailMax", look.spriteMax ? 1 : 0);
    settings::SetInt(SECTION, "FrameRate", look.frameRate);
}

// A folder or file left at its default is stored empty, so it follows the launcher if the whole folder moves.
void SavePath(const char* key, const wxString& path, const wxString& def) {
    settings::SetString(SECTION, key, wxFileName(path).SameAs(wxFileName(def)) ? wxString() : path);
}

}  // namespace

void PageValues::Take(wxWindow* page) {
    for (wxWindow* child : page->GetChildren()) {
        if (auto* check = wxDynamicCast(child, wxCheckBox))
            values_.emplace_back(child, check->Get3StateValue());
        else if (auto* radio = wxDynamicCast(child, wxRadioButton))
            values_.emplace_back(child, radio->GetValue() ? 1 : 0);
        else if (auto* choice = wxDynamicCast(child, wxChoice))
            values_.emplace_back(child, choice->GetSelection());
        else if (auto* spin = wxDynamicCast(child, wxSpinCtrl))
            values_.emplace_back(child, spin->GetValue());
        else
            Take(child);  // the controls in a group box
    }
}

void PageValues::Restore() const {
    for (const auto& [window, value] : values_) {
        if (auto* check = wxDynamicCast(window, wxCheckBox)) {
            if (check->Is3State()) check->Set3StateValue(static_cast<wxCheckBoxState>(value));
            else check->SetValue(value != wxCHK_UNCHECKED);
        } else if (auto* radio = wxDynamicCast(window, wxRadioButton)) {
            if (value) radio->SetValue(true);
        } else if (auto* choice = wxDynamicCast(window, wxChoice)) {
            choice->SetSelection(value);
        } else if (auto* spin = wxDynamicCast(window, wxSpinCtrl)) {
            spin->SetValue(value);
        }
    }
}

LauncherFrame::LauncherFrame()
    : wxFrame(nullptr, wxID_ANY, APP_TITLE, wxDefaultPosition, wxDefaultSize,
              wxDEFAULT_FRAME_STYLE & ~(wxRESIZE_BORDER | wxMAXIMIZE_BOX)) {
    SetIcons(AppIcons());
    topmost_ = settings::GetInt("Preferences", "AlwaysOnTop", 0) != 0;
    if (topmost_) SetWindowStyleFlag(GetWindowStyleFlag() | wxSTAY_ON_TOP);
    bindings_ = keys::Load();
    edited_ = bindings_;
    look_ = LoadLook();

    // The launcher and, in its place while they are open, the Game settings pages.
    features_.assign(AMIGA_FEATURE_COUNT, nullptr);
    book_ = new wxSimplebook(this);
    book_->AddPage(CreateMainPage(book_), "Game");
    book_->AddPage(CreateVersionPage(book_), "Version");
    book_->AddPage(CreateOptionsPage(book_), "Options");
    book_->AddPage(CreateGraphicsPage(book_), "Graphics");
    book_->AddPage(CreateAmigaPage(book_), "Amiga features");
    book_->AddPage(CreateKeysPage(book_), "Key bindings");
    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(book_, 1, wxEXPAND);
    SetSizer(all);
    CreateMenus();

    // Settings from the last run.
    const wxString dir = settings::GetString(SECTION, "GameFolder", "");
    const wxString disk = settings::GetString(SECTION, "AmigaDisk", "");
    const wxString program = settings::GetString(SECTION, "Program", "");
    folder_->ChangeValue(dir.empty() ? DefaultGameDir() : dir);
    disk_->ChangeValue(disk.empty() ? DefaultAmigaDisk() : disk);
    program_->ChangeValue(program.empty() ? DefaultProgram() : program);
    const wxString td2 = settings::GetString(SECTION, "Td2Folder", "");
    td2_->ChangeValue(td2.empty() ? DefaultTd2Dir() : td2);
    const wxString td2Disks = settings::GetString(SECTION, "Td2Disks", "");
    td2Disks_->ChangeValue(td2Disks.empty() ? DefaultTd2Disks() : td2Disks);
    const wxString td2Whdload = settings::GetString(SECTION, "Td2Whdload", "");
    td2Whdload_->ChangeValue(td2Whdload.empty() ? DefaultTd2Whdload() : td2Whdload);
    crashSound_->ChangeValue(settings::GetString(SECTION, "CrashSound", ""));
    (settings::GetString(SECTION, "Version", "pc") == "amiga" ? amigaVersion_ : pc_)->SetValue(true);
    scale_->SetSelection(
        wxMax(MIN_SCALE, wxMin(MAX_SCALE, settings::GetInt(SECTION, "Scale", DEFAULT_SCALE))) - MIN_SCALE);
    fullscreen_->SetValue(settings::GetInt(SECTION, "Fullscreen", 0) != 0);
    biosKeys_->SetValue(settings::GetInt(SECTION, "BiosKeys", 0) != 0);
    siren_->SetValue(settings::GetInt(SECTION, "Siren", 1) != 0);
    gtSound_->SetValue(settings::GetInt(SECTION, "OpelGtSound", 1) != 0);
    pcVehicles_->SetValue(settings::GetInt(SECTION, "PcVehicles", 0) != 0);
    for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i)
        features_[i]->SetValue(settings::GetInt(SECTION, AMIGA_FEATURES[i].setting, 1) != 0);
    UpdateAllBox();
    ShowLook(look_);
    ShowEditedKeys();
    loading_ = false;
    ShowVersion();

    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        if (event.GetActive()) UpdateState();  // files may have been copied in meanwhile
        event.Skip();
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
        Save();
        Destroy();
    });

    FitPage();
    if (!settings::RestoreWindowPosition(SECTION, this)) Centre();
}

wxWindow* LauncherFrame::CreateMainPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(MARGIN), gap = FromDIP(GAP), small = FromDIP(SMALL);

    // Game files: the Amiga disk only for the Amiga version, chosen on the Version page.
    auto* filesBox = new wxStaticBoxSizer(wxVERTICAL, page, "Game files");
    wxWindow* fb = filesBox->GetStaticBox();
    auto* filesGrid = new wxFlexGridSizer(2, gap, small);
    filesGrid->AddGrowableCol(1);
    wxButton* browseFolder = nullptr;
    wxButton* browseProgram = nullptr;
    wxButton* browseTd2 = nullptr;
    wxButton* browseTd2Disks = nullptr;
    wxButton* browseTd2Whdload = nullptr;
    wxButton* browseCrash = nullptr;
    folder_ = PathRow(fb, filesGrid, "TD&1 PC files:", "The folder with the DOS game's files (TDEGA.EXE and the rest).",
                      nullptr, &browseFolder);
    disk_ = PathRow(fb, filesGrid, "TD1 Amiga &ADF disk:",
                    "The Amiga disk image (.adf), a folder holding it, or a folder with the files of the disk.",
                    &diskLabel_, &diskBrowse_);
    td2_ = PathRow(fb, filesGrid, "TD&2 PC files:",
                   "For the courses of Test Drive II: the folder with the files of its PC version (TDS20.DAT and the rest). "
                   "Their roads are in these files.",
                   nullptr, &browseTd2);
    td2Disks_ = PathRow(fb, filesGrid, "TD2 Amiga ADF d&isks:",
                        "The folder with the disk images (.adf, not zipped) of Test Drive II for the Amiga: The Duel, California "
                        "Challenge and European Challenge. The trees, buildings, horizons, cars and petrol stations of "
                        "these courses are on them.",
                        nullptr, &browseTd2Disks);
    td2Whdload_ = PathRow(fb, filesGrid, "TD2 Amiga &WHDLoad\nfolder (optional):",
                          "The unpacked WHDLoad version of Test Drive II, or a folder with its files. It has all that the disks "
                          "have and also the scenery of North Germany, which is on none of them.",
                          nullptr, &browseTd2Whdload);
    crashSound_ = PathRow(fb, filesGrid, "&Crash sound\n(optional):",
                          "A sound of your own for the crash, .wav or .mp3. Empty: the game's own sound on the mountain "
                          "road, and on the courses of Test Drive II the original one of its Amiga version.",
                          nullptr, &browseCrash);
    crashSound_->SetHint("Empty: the game's own sounds");
    program_ = PathRow(fb, filesGrid, "Pro&gram:", "testdrive-enhanced, the game.", nullptr, &browseProgram);
    auto* statusRow = new wxBoxSizer(wxHORIZONTAL);
    statusIcon_ = new wxStaticBitmap(fb, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_WARNING, wxART_MENU));
    statusNote_ = new wxStaticText(fb, wxID_ANY, wxEmptyString);
    statusRow->Add(statusIcon_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, small);
    statusRow->Add(statusNote_, 1, wxALIGN_CENTER_VERTICAL);
    td2Note_ = new wxStaticText(fb, wxID_ANY, wxEmptyString);
    filesBox->Add(filesGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, gap);
    filesBox->Add(statusRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, gap);
    filesBox->Add(td2Note_, 0, wxEXPAND | wxALL, gap);
    for (wxTextCtrl* text : {folder_, disk_, td2_, td2Disks_, td2Whdload_, crashSound_, program_})
        text->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
            if (!loading_) UpdateState();
        });
    browseFolder->Bind(wxEVT_BUTTON,
                       [this](wxCommandEvent&) { Browse(folder_, true, "Choose the folder with the DOS game's files"); });
    diskBrowse_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Browse(disk_, false, "Choose the Amiga disk image"); });
    browseTd2->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        Browse(td2_, true, "Choose the folder with the files of Test Drive II (PC)");
    });
    browseTd2Disks->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        Browse(td2Disks_, true, "Choose the folder with the Amiga disk images of Test Drive II");
    });
    browseTd2Whdload->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        Browse(td2Whdload_, true, "Choose the WHDLoad folder of Test Drive II");
    });
    browseCrash->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Browse(crashSound_, false, "Choose the sound of the crash"); });
    browseProgram->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Browse(program_, false, "Choose testdrive-enhanced"); });

    // Buttons
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    play_ = new wxButton(page, wxID_ANY, "&Play");
    auto* close = new wxButton(page, wxID_CLOSE, "Close");
    buttons->AddStretchSpacer();
    buttons->Add(play_, 0, wxRIGHT, gap);
    buttons->Add(close);
    play_->SetDefault();
    play_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Play(); });
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(filesBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

wxWindow* LauncherFrame::CreateVersionPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8);

    auto* versionRow = new wxBoxSizer(wxHORIZONTAL);
    pc_ = new wxRadioButton(page, wxID_ANY, "P&C", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    pc_->SetToolTip("The DOS game, enhanced.");
    amigaVersion_ = new wxRadioButton(page, wxID_ANY, "&Amiga");
    amigaVersion_->SetToolTip("The DOS game with the Amiga release's features chosen in Game settings > Amiga "
                              "features mixed in. It needs the Amiga disk as well as the DOS game's files.");
    versionRow->Add(pc_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    versionRow->Add(amigaVersion_, 0, wxALIGN_CENTER_VERTICAL);
    // The page has one section, so no heading: its (i) ends the first row.
    versionRow->Add(InfoIcon(page, "The version decides which game files are needed."), 0,
                    wxALIGN_CENTER_VERTICAL | wxLEFT, gap);
    pc_->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { ShowVersion(); });
    amigaVersion_->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { ShowVersion(); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(versionRow, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(CreatePageButtons(page, nullptr, "settings"), 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

wxWindow* LauncherFrame::CreateOptionsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(MARGIN);

    biosKeys_ = new wxCheckBox(page, wxID_ANY, "Original &keyboard handling");
    biosKeys_->SetToolTip("Driving keys act only through the keyboard's key repeat, exactly like the original. "
                          "When off, keys act for as long as they are held.");

    siren_ = new wxCheckBox(page, wxID_ANY, "Police &siren");
    siren_->SetToolTip("The police car sounds its siren while it chases you, louder the closer it is. The original has "
                       "none, on the PC or the Amiga.");

    gtSound_ = new wxCheckBox(page, wxID_ANY, "Opel GT: four-cylinder &engine sound");
    gtSound_->SetToolTip("The Opel GT has an engine sound of its own, in the PC and the Amiga version. When off, it sounds "
                         "like the game's own cars.");

    // A button for the high scores of every course, and one for all
    static const struct { const char *key, *name; } COURSES[] = {
        {"mountain", "Mountain Road"}, {"master", "Master Scenery"}, {"california", "California"},
        {"europe", "Europe"}, {"germany", "North Germany"}, {"", "all courses"},
    };
    auto* scoresBox = new wxStaticBoxSizer(wxVERTICAL, page, "High scores");
    auto* scoresGrid = new wxFlexGridSizer(3, FromDIP(SMALL), FromDIP(SMALL));
    for (int i = 0; i < 3; ++i) scoresGrid->AddGrowableCol(i, 1);
    for (const auto& course : COURSES) {
        const wxString key = course.key, name = course.name;
        auto* reset = new wxButton(scoresBox->GetStaticBox(), wxID_ANY, wxString::FromUTF8("Reset ") + name + wxString::FromUTF8("…"));
        reset->SetToolTip(key.empty()
            ? wxString("Put the high scores of every course back as they were before the first game, in the version chosen (PC or Amiga).")
            : wxString::Format("Put the high scores of %s back as they were before the first game, in the version chosen (PC or Amiga).", name));
        reset->Bind(wxEVT_BUTTON, [this, key, name](wxCommandEvent&) { AskResetScores(key, name); });
        scoresGrid->Add(reset, 0, wxEXPAND);
    }
    scoresBox->Add(scoresGrid, 0, wxEXPAND | wxALL, FromDIP(SMALL));

    auto* all = new wxBoxSizer(wxVERTICAL);  // one section, so no heading
    all->Add(biosKeys_, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(siren_, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(gtSound_, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(scoresBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(CreatePageButtons(page, nullptr, "settings"), 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

// The Amiga features in two columns, read down: those that only change the picture (look) on the Graphics page,
// the others on the Amiga features page.
wxSizer* LauncherFrame::CreateFeatureGrid(wxWindow* parent, bool look) {
    std::vector<wxCheckBox*> boxes;
    for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i) {
        if (AMIGA_FEATURES[i].look != look) continue;
        features_[i] = new wxCheckBox(parent, wxID_ANY, AMIGA_FEATURES[i].label);
        features_[i]->SetToolTip(AMIGA_FEATURES[i].tip);
        features_[i]->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { UpdateAllBox(); });
        boxes.push_back(features_[i]);
    }
    auto* grid = new wxFlexGridSizer(2, FromDIP(SMALL), FromDIP(24));
    const int count = static_cast<int>(boxes.size()), half = (count + 1) / 2;
    for (int row = 0; row < half; ++row)
        for (int col = 0; col < 2; ++col) {
            const int i = col * half + row;
            if (i < count) grid->Add(boxes[i]);
            else grid->AddSpacer(0);
        }
    return grid;
}

wxWindow* LauncherFrame::CreateAmigaPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(MARGIN);

    // The box checks or clears them all; any mix can be played.
    allAmiga_ = new wxCheckBox(page, wxID_ANY, "A&ll Amiga features", wxDefaultPosition, wxDefaultSize, wxCHK_3STATE);
    allAmiga_->SetToolTip("Check or clear every Amiga feature below (the Amiga picture features are under Graphics). "
                          "Any mix of them can be played.");
    wxSizer* featureGrid = CreateFeatureGrid(page, false);
    allAmiga_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        // A click on "some" checks them all, like a click on "none".
        const bool on = allAmiga_->Get3StateValue() != wxCHK_UNCHECKED;
        for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i)
            if (!AMIGA_FEATURES[i].look) features_[i]->SetValue(on);
        UpdateAllBox();
    });

    // The page has one section, so no heading: its (i) ends the first row.
    auto* firstRow = new wxBoxSizer(wxHORIZONTAL);
    firstRow->Add(allAmiga_, 0, wxALIGN_CENTER_VERTICAL);
    firstRow->Add(InfoIcon(page, "Mixed into the Amiga version. Any mix of them can be played."), 0,
                  wxALIGN_CENTER_VERTICAL | wxLEFT, FromDIP(GAP));

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(firstRow, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(featureGrid, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(CreatePageButtons(page, nullptr, "settings"), 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

wxWindow* LauncherFrame::CreateGraphicsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(MARGIN), gap = FromDIP(GAP), small = FromDIP(SMALL);

    auto* windowBox = new wxStaticBoxSizer(wxVERTICAL, page, "Window");
    wxWindow* wb = windowBox->GetStaticBox();
    auto* windowGrid = new wxFlexGridSizer(2, gap, small);
    scale_ = ChoiceRow(wb, windowGrid, "&Window size:", "The window's size when the game starts. Alt+Enter switches "
                                                        "to full screen.");
    for (int s = MIN_SCALE; s <= MAX_SCALE; ++s) scale_->Append(wxString::Format(L"%d × %d", 320 * s, 240 * s));
    fullscreen_ = new wxCheckBox(wb, wxID_ANY, "Start in f&ull screen (Alt+Enter switches)");
    windowBox->Add(windowGrid, 0, wxLEFT | wxRIGHT | wxTOP, gap);
    windowBox->Add(fullscreen_, 0, wxALL, gap);

    auto* box = new wxStaticBoxSizer(wxVERTICAL, page, "Picture");
    wxWindow* pb = box->GetStaticBox();
    auto* grid = new wxFlexGridSizer(2, gap, small);
    resolution_ = ChoiceRow(pb, grid, "&Resolution:",
                            "The size of the road view the game draws, smoothed; the window shows it scaled to fit. "
                            "Lower it if driving stutters on an older computer.");
    for (int r = MIN_RES; r <= MAX_RES; ++r)
        resolution_->Append(wxString::Format(L"%d × %d%s", 320 * r, 200 * r, r == 1 ? " (original)" : ""));
    detail_ = ChoiceRow(pb, grid, "&Sprite detail:",
                        "Maximum: every car, sign and roadside object uses its largest, most detailed picture at "
                        "every distance. By distance: the picture the size of the object calls for.");
    detail_->Append("Maximum");
    detail_->Append("By distance");
    grid->Add(new wxStaticText(pb, wxID_ANY, "&Frame rate:"), 0, wxALIGN_CENTER_VERTICAL);
    auto* rateRow = new wxBoxSizer(wxHORIZONTAL);
    frameRate_ = new wxSpinCtrl(pb, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(64), -1),
                                wxSP_ARROW_KEYS, 0, MAX_FRAME_RATE, 60);
    frameRate_->SetToolTip("Frames a second while driving; 0 draws as fast as the computer can.");
    rateRow->Add(frameRate_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    rateRow->Add(new wxStaticText(pb, wxID_ANY, "frames a second"), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(rateRow, 0, wxALIGN_CENTER_VERTICAL);
    box->Add(grid, 0, wxALL, gap);

    // Off by default: the PC version is the DOS game alone. Greyed out unless the version is PC.
    auto* pcBox = new wxStaticBoxSizer(wxVERTICAL, page, "PC version");
    pcBox_ = pcBox->GetStaticBox();
    pcVehicles_ = new wxCheckBox(pcBox_, wxID_ANY, "&Mix Amiga vehicles into the traffic");
    pcVehicles_->SetToolTip("The Amiga's truck, sports car, van, sedan and police car on the road and in the mirror, "
                            "in turn with the EGA ones; the rest stays the PC version. Needs the Amiga disk.");
    pcBox->Add(pcVehicles_, 0, wxALL, gap);

    // The Amiga features that only change the picture; greyed out unless the version is Amiga.
    auto* amigaBox = new wxStaticBoxSizer(wxVERTICAL, page, "Amiga version");
    amigaLookBox_ = amigaBox->GetStaticBox();
    amigaBox->Add(CreateFeatureGrid(amigaLookBox_, true), 0, wxALL, gap);

    auto* defaults = new wxButton(page, wxID_ANY, "&Default");
    defaults->SetToolTip("Put every setting on this page back as it was when the launcher was new.");
    defaults->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        ShowLook(Look());
        scale_->SetSelection(DEFAULT_SCALE - MIN_SCALE);
        fullscreen_->SetValue(false);
        pcVehicles_->SetValue(false);
        for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i)
            if (AMIGA_FEATURES[i].look) features_[i]->SetValue(true);
        UpdateAllBox();
    });

    auto* all = new wxBoxSizer(wxVERTICAL);
    AddHeading(page, all, "Graphics", "The game's window and how it draws the road view.");
    all->Add(windowBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(box, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(pcBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(amigaBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(CreatePageButtons(page, defaults, "settings"), 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

wxWindow* LauncherFrame::CreateKeysPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    // A box per group with a label and a key button per action. Driving shares its column with the keys
    // that can't be changed.
    wxStaticBoxSizer* boxes[keys::GROUP_COUNT];
    wxFlexGridSizer* grids[keys::GROUP_COUNT];
    for (int g = 0; g < keys::GROUP_COUNT; ++g) {
        boxes[g] = new wxStaticBoxSizer(wxVERTICAL, page, keys::GROUP_TITLES[g]);
        grids[g] = new wxFlexGridSizer(2, small, gap);
        grids[g]->AddGrowableCol(1);
        boxes[g]->Add(grids[g], 0, wxEXPAND | wxALL, gap);
    }
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const keys::Action& a = keys::ACTIONS[i];
        wxWindow* box = boxes[a.group]->GetStaticBox();
        grids[a.group]->Add(new wxStaticText(box, wxID_ANY, a.label), 0, wxALIGN_CENTER_VERTICAL);
        auto* button = new wxButton(box, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(120), -1));
        button->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) { ChangeKey(i); });
        grids[a.group]->Add(button, 0, wxEXPAND);
        keyButtons_.push_back(button);
    }
    auto* fixedBox = new wxStaticBoxSizer(wxVERTICAL, page, "Keys that keep their job");
    wxWindow* xb = fixedBox->GetStaticBox();
    auto* fixedGrid = new wxFlexGridSizer(2, small, FromDIP(16));
    for (int i = 0; i < keys::FIXED_COUNT; ++i) {
        fixedGrid->Add(new wxStaticText(xb, wxID_ANY, keys::FIXED[i].keys));
        fixedGrid->Add(new wxStaticText(xb, wxID_ANY, keys::FIXED[i].what));
    }
    fixedBox->Add(fixedGrid, 0, wxALL, gap);

    // The two columns share the page's width; the key buttons widen with them.
    auto* first = new wxBoxSizer(wxVERTICAL);
    first->Add(boxes[keys::DRIVING], 0, wxEXPAND);
    first->Add(fixedBox, 0, wxEXPAND | wxTOP, margin);
    auto* columns = new wxBoxSizer(wxHORIZONTAL);
    columns->Add(first, 1, wxEXPAND);
    columns->Add(boxes[keys::GAME], 1, wxEXPAND | wxLEFT, margin);

    auto* defaults = new wxButton(page, wxID_ANY, "&Default");
    defaults->SetToolTip("Put every key back as the game has it.");
    defaults->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        edited_ = keys::Defaults();
        ShowEditedKeys();
    });

    auto* all = new wxBoxSizer(wxVERTICAL);
    AddHeading(page, all, "Key bindings",
               "Click a key to change it. The menus and the name entry keep the game's own keys.");
    all->Add(columns, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(CreatePageButtons(page, defaults, "keys"), 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

// Apply and Cancel at the bottom of a page, after Default if the page has one; "what" names the page's values in
// their tooltips.
wxSizer* LauncherFrame::CreatePageButtons(wxWindow* page, wxButton* defaults, const wxString& what) {
    const int gap = FromDIP(8);
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* apply = new wxButton(page, wxID_APPLY, "&Apply");
    apply->SetToolTip(wxString::Format("Keep these %s and go back.", what));
    auto* cancel = new wxButton(page, wxID_CANCEL, "Cancel");
    cancel->SetToolTip(wxString::Format("Go back without changing the %s.", what));
    if (defaults) buttons->Add(defaults);
    buttons->AddStretchSpacer();
    buttons->Add(apply, 0, wxRIGHT, gap);
    buttons->Add(cancel);
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ApplyPage(); });
    cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { CancelPage(); });
    return buttons;
}

void LauncherFrame::CreateMenus() {
    auto* file = new wxMenu;
    file->Append(wxID_PREFERENCES, wxString::FromUTF8("&Preferences…"));
    file->AppendSeparator();
    file->Append(wxID_EXIT, "E&xit\tAlt+F4");
    auto* settingsMenu = new wxMenu;
    settingsMenu->Append(ID_VERSION, wxString::FromUTF8("&Version…"));
    settingsMenu->Append(ID_OPTIONS, wxString::FromUTF8("&Options…"));
    settingsMenu->Append(ID_GRAPHICS, wxString::FromUTF8("&Graphics…"));
    settingsMenu->Append(ID_AMIGA_FEATURES, wxString::FromUTF8("&Amiga features…"));
    settingsMenu->Append(ID_KEY_BINDINGS, wxString::FromUTF8("&Key bindings…"));

    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(settingsMenu, "&Game settings");
#ifndef __WXMSW__
    auto* about = new wxMenu;
    about->Append(ID_ABOUT, wxString::FromUTF8("&About ") + APP_TITLE + wxString::FromUTF8("…"));
    bar->Append(about, "A&bout");
#endif
    SetMenuBar(bar);
#ifdef __WXMSW__
    // A top-level About item that acts straight away, which wxWidgets menus
    // can't express; MSWWindowProc handles its command.
    const HMENU native = static_cast<HMENU>(bar->GetHMenu());
    AppendMenuW(native, MF_STRING, ID_ABOUT, L"A&bout");
    DrawMenuBar(static_cast<HWND>(GetHWND()));
#endif

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Preferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_VERSION); }, ID_VERSION);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_OPTIONS); }, ID_OPTIONS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_GRAPHICS); }, ID_GRAPHICS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_AMIGA); }, ID_AMIGA_FEATURES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_KEYS); }, ID_KEY_BINDINGS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { About(); }, ID_ABOUT);
}

#ifdef __WXMSW__
WXLRESULT LauncherFrame::MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) {
    if (msg == WM_COMMAND && LOWORD(wParam) == ID_ABOUT && lParam == 0) {
        CallAfter([this] { About(); });
        return 0;
    }
    return wxFrame::MSWWindowProc(msg, wParam, lParam);
}
#endif

bool LauncherFrame::AmigaChosen() const { return amigaVersion_->GetValue(); }

bool LauncherFrame::NeedsAmigaDisk() const { return AmigaChosen() || pcVehicles_->GetValue(); }

void LauncherFrame::ShowVersion() {
    const bool amiga = AmigaChosen(), needsDisk = NeedsAmigaDisk();
    diskLabel_->Show(needsDisk);
    disk_->Show(needsDisk);
    diskBrowse_->Show(needsDisk);
    // The Amiga features are only for the Amiga version; every item is off while a page is open.
    if (book_->GetSelection() == PAGE_MAIN) GetMenuBar()->Enable(ID_AMIGA_FEATURES, amiga);
    pcBox_->Enable(!amiga);
    amigaLookBox_->Enable(amiga);
    UpdateState();  // also fits the window to the main page
}

void LauncherFrame::UpdateAllBox() {
    int on = 0, count = 0;
    for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i) {
        if (AMIGA_FEATURES[i].look) continue;  // on the Graphics page
        ++count;
        on += features_[i]->GetValue() ? 1 : 0;
    }
    allAmiga_->Set3StateValue(on == 0 ? wxCHK_UNCHECKED : on == count ? wxCHK_CHECKED : wxCHK_UNDETERMINED);
    if (!loading_) UpdateState();
}

void LauncherFrame::UpdateState() {
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    const bool amiga = AmigaChosen(), needsDisk = NeedsAmigaDisk();
    const wxString missing = MissingGameFile(dir);
    const wxString disk = needsDisk ? FindAmigaDisk(disk_->GetValue()) : wxString();
    const bool haveProgram = wxFileName::FileExists(program);
    bool anyFeature = false;
    for (wxCheckBox* f : features_) anyFeature |= f->GetValue();
    wxString note;
    if (!missing.empty())
        note = wxString::Format("TD1 PC files: %s is missing.", missing);
    else if (needsDisk && disk.empty())
        note = "TD1 Amiga ADF disk: it isn't there. Choose the .adf, or a folder with it or with the disk's files.";
    else if (!haveProgram)
        note = wxString::Format("%s isn't there.", wxFileName(program).GetFullName());
    else if (amiga && !anyFeature)
        note = "No Amiga feature is checked: the game plays as the PC version.";
    else if (needsDisk)
        note = wxString::Format("Found TDEGA.EXE and %s.", disk);
    else
        note = "Found TDEGA.EXE.";
    // The player's own sound is optional too: without it the game plays the original.
    const wxString crash = crashSound_->GetValue();
    if (!crash.empty() && !wxFileName::FileExists(crash))
        note += " Crash sound: it isn't there, so the game's own is played.";
    else if (!crash.empty() && !wxFileName(crash).GetExt().IsSameAs("wav", false) &&
             !wxFileName(crash).GetExt().IsSameAs("mp3", false))
        note += " Crash sound: only .wav and .mp3 can be played.";
    const bool ok = missing.empty() && haveProgram && (!needsDisk || !disk.empty());
    statusIcon_->Show(!ok);
    SetStatus(statusNote_, statusIcon_, note);
    // Test Drive II is optional: a note, never a warning.
    const Td2Files td2 = FindTd2(td2_->GetValue(), td2Disks_->GetValue(), td2Whdload_->GetValue());
    wxString courses;
    if (td2.count == 0) {
        courses = "TD2 PC files: not there, so only the mountain road can be driven. The roads are in these files, the "
                  "Amiga's only bring the scenery.";
    } else {
        courses = td2.count == td2.all ? wxString::Format("Test Drive II: all %d courses", td2.count)
                                       : "Test Drive II: " + td2.courses;
        courses += td2.sceneries == td2.count ? wxString(", with the Amiga's scenery.")
                   : td2.sceneries            ? ". With the Amiga's scenery: " + td2.scenery + "."
                                              : wxString(", without the Amiga's scenery.");
        if (td2.sceneries && td2.germany) courses += " North Germany's is only in the WHDLoad version.";
        if (td2.sceneries && !td2.stations) courses += " Its petrol stations and graffiti are on the disk The Duel.";
        if (td2.sceneries < td2.count && td2.zipped) courses += " The ADF disks are still in .zip files: unpack them.";
    }
    SetStatus(td2Note_, statusIcon_, courses);
    play_->Enable(ok);
    play_->GetParent()->Layout();
    if (!loading_ && book_->GetSelection() == PAGE_MAIN) FitPage();  // the notes may take more lines
}

void LauncherFrame::Browse(wxTextCtrl* text, bool folder, const wxString& title) {
    if (folder) {
        wxDirDialog dialog(this, title, text->GetValue(), wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
        if (dialog.ShowModal() == wxID_OK) text->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
        return;
    }
    wxFileName current(text->GetValue());
    const bool disk = text == disk_;
#ifdef __WXMSW__
    const char* const filter = text == crashSound_ ? "Sounds (*.wav, *.mp3)|*.wav;*.mp3"
                               : disk ? "Amiga disk images (*.adf)|*.adf;*.ADF|All files (*.*)|*.*"
                                    : "Programs (*.exe)|*.exe|All files (*.*)|*.*";
#else
    const char* const filter = text == crashSound_ ? "Sounds (*.wav)|*.wav;*.WAV"
                               : disk ? "Amiga disk images (*.adf)|*.adf;*.ADF|All files|*" : "All files|*";
#endif
    const wxString start = wxFileName::DirExists(current.GetFullPath()) ? current.GetFullPath() : current.GetPath();
    wxFileDialog dialog(this, title, start, current.GetFullName(), filter, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) text->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

void LauncherFrame::AskResetScores(const wxString& course, const wxString& name) {
    const GameOptions options = Options();
    // The Amiga menu brings the Amiga's own table; without it the DOS game's is played for.
    const bool amiga = ("," + options.amiga + ",").Contains(",menu,");
    const wxString which = wxString::Format("%s in the %s version", course.empty() ? wxString("every course") : name, amiga ? "Amiga" : "PC");
    const wxString question = wxString::Format(
        "Reset the high scores of %s?\n\nThe ones the game starts with come back, and every name entered "
        "so far is removed. This can't be undone.", which);
    if (wxMessageBox(question, APP_TITLE, wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) return;
    bool changed = false;
    wxString error;
    if (!ResetScores(options, course, changed, error))
        wxMessageBox(error, APP_TITLE, wxOK | wxICON_ERROR, this);
    else
        wxMessageBox(changed ? wxString::Format("The high scores of %s are reset.", which)
                             : wxString::Format("The high scores of %s are the ones the game starts with already.", which),
                     APP_TITLE, wxOK | wxICON_INFORMATION, this);
}

void LauncherFrame::Play() {
    Save();
    wxString error;
    if (!LaunchGame(Options(), error)) wxMessageBox(error, APP_TITLE, wxOK | wxICON_ERROR, this);
}

// What the game is started with: the controls' values.
GameOptions LauncherFrame::Options() const {
    GameOptions options;
    options.program = wxFileName(program_->GetValue()).GetFullPath();
    options.gameDir = wxFileName(folder_->GetValue()).GetFullPath();
    options.scale = scale_->GetSelection() + MIN_SCALE;
    options.fullscreen = fullscreen_->GetValue();
    options.biosKeys = biosKeys_->GetValue();
    options.siren = siren_->GetValue();
    options.gtSound = gtSound_->GetValue();
    options.resScale = look_.resScale;
    options.spriteMax = look_.spriteMax;
    options.frameRate = look_.frameRate;
    options.keys = keys::Argument(bindings_);
    // By default the game finds these folders itself.
    if (!td2_->GetValue().empty() && !wxFileName(td2_->GetValue()).SameAs(wxFileName(DefaultTd2Dir())))
        options.td2Dir = wxFileName(td2_->GetValue()).GetFullPath();
    if (!td2Disks_->GetValue().empty() && !wxFileName(td2Disks_->GetValue()).SameAs(wxFileName(DefaultTd2Disks())))
        options.td2Disks = wxFileName(td2Disks_->GetValue()).GetFullPath();
    if (!td2Whdload_->GetValue().empty()) options.td2Whdload = wxFileName(td2Whdload_->GetValue()).GetFullPath();
    if (!crashSound_->GetValue().empty()) options.crashSound = wxFileName(crashSound_->GetValue()).GetFullPath();
    if (AmigaChosen()) {
        for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i) {
            if (!features_[i]->GetValue()) continue;
            if (!options.amiga.empty()) options.amiga += ",";
            options.amiga += AMIGA_FEATURES[i].name;
        }
    } else if (pcVehicles_->GetValue()) {
        options.amiga = "vehicles";
    }
    if (!options.amiga.empty()) options.amigaDisk = wxFileName(disk_->GetValue()).GetFullPath();
    return options;
}

void LauncherFrame::Save() {
    SavePath("GameFolder", folder_->GetValue(), DefaultGameDir());
    SavePath("AmigaDisk", disk_->GetValue(), DefaultAmigaDisk());
    SavePath("Td2Folder", td2_->GetValue(), DefaultTd2Dir());
    SavePath("Td2Disks", td2Disks_->GetValue(), DefaultTd2Disks());
    SavePath("Td2Whdload", td2Whdload_->GetValue(), DefaultTd2Whdload());
    settings::SetString(SECTION, "CrashSound", crashSound_->GetValue());
    SavePath("Program", program_->GetValue(), DefaultProgram());
    settings::SetString(SECTION, "Version", AmigaChosen() ? "amiga" : "pc");
    settings::SetInt(SECTION, "Scale", scale_->GetSelection() + MIN_SCALE);
    settings::SetInt(SECTION, "Fullscreen", fullscreen_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "BiosKeys", biosKeys_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "Siren", siren_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "OpelGtSound", gtSound_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "PcVehicles", pcVehicles_->GetValue() ? 1 : 0);
    for (int i = 0; i < AMIGA_FEATURE_COUNT; ++i)
        settings::SetInt(SECTION, AMIGA_FEATURES[i].setting, features_[i]->GetValue() ? 1 : 0);
    SaveLook(look_);
    settings::SaveWindowPosition(SECTION, this);
}

void LauncherFrame::Preferences() {
    wxDialog dialog(this, wxID_ANY, "Preferences");
    auto* all = new wxBoxSizer(wxVERTICAL);
    auto* topmost = new wxCheckBox(&dialog, wxID_ANY, "Always on &top");
    topmost->SetValue(topmost_);
    topmost->SetToolTip("Keep the launcher above other windows.");
    all->Add(topmost, 0, wxALL, dialog.FromDIP(12));
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM,
             dialog.FromDIP(12));
    dialog.SetSizerAndFit(all);
    dialog.SetMinSize(wxSize(dialog.FromDIP(300), -1));
    dialog.Fit();
    dialog.CentreOnParent();
    topmost->SetFocus();
    if (dialog.ShowModal() != wxID_OK) return;
    if (topmost->GetValue() != topmost_) SetTopmost(topmost->GetValue());
}

void LauncherFrame::SetTopmost(bool on) {
    topmost_ = on;
    const long style = GetWindowStyleFlag();
    SetWindowStyleFlag(on ? style | wxSTAY_ON_TOP : style & ~wxSTAY_ON_TOP);
    settings::SetInt("Preferences", "AlwaysOnTop", on ? 1 : 0);
}

// The client width for a page: the standard width, or the wide one for a page that needs it; the page's own only if
// even that is too narrow.
int LauncherFrame::FitWidth(wxWindow* page, bool wide) const {
    return wxMax(FromDIP(wide ? WIDE_PAGE_WIDTH : PAGE_WIDTH), page->GetBestSize().x);
}

// The window takes the width for the page shown and that page's height (the book on its own would take the largest
// page's size).
void LauncherFrame::FitPage() {
    wxWindow* page = book_->GetCurrentPage();
    page->InvalidateBestSize();
    SetClientSize(FitWidth(page, book_->GetSelection() == PAGE_KEYS), page->GetBestSize().y);
    page->Layout();
}

void LauncherFrame::OpenPage(int page) {
    if (book_->GetSelection() == page) return;
    opened_.Clear();
    if (page == PAGE_KEYS) {
        edited_ = bindings_;
        ShowEditedKeys();
    } else {
        if (page == PAGE_GRAPHICS) ShowLook(look_);
        opened_.Take(book_->GetPage(page));
    }
    book_->ChangeSelection(page);
    FitPage();
    for (int item : PAGE_ITEMS) GetMenuBar()->Enable(item, false);
    SetDefaultItem(book_->GetPage(page)->FindWindow(wxID_APPLY));
    if (page == PAGE_VERSION) (AmigaChosen() ? amigaVersion_ : pc_)->SetFocus();
    else if (page == PAGE_OPTIONS) biosKeys_->SetFocus();
    else if (page == PAGE_GRAPHICS) scale_->SetFocus();
    else if (page == PAGE_AMIGA) allAmiga_->SetFocus();
    else keyButtons_.front()->SetFocus();
}

void LauncherFrame::ApplyPage() {
    const int page = book_->GetSelection();
    if (page == PAGE_MAIN) return;
    if (page == PAGE_KEYS) {
        bindings_ = edited_;
        keys::Save(bindings_);
    } else {
        if (page == PAGE_GRAPHICS) look_ = EditedLook();
        Save();  // the version, the options, the window and the Amiga features are the controls' values
    }
    ClosePage();
}

void LauncherFrame::CancelPage() {
    if (book_->GetSelection() == PAGE_MAIN) return;
    opened_.Restore();
    UpdateAllBox();
    ClosePage();
}

void LauncherFrame::ClosePage() {
    book_->ChangeSelection(PAGE_MAIN);
    for (int item : PAGE_ITEMS) GetMenuBar()->Enable(item, true);
    SetDefaultItem(play_);
    ShowVersion();  // the Amiga disk row and the Amiga features item, the status line, the window's size
    play_->SetFocus();
}

void LauncherFrame::ShowLook(const Look& look) {
    resolution_->SetSelection(look.resScale - MIN_RES);
    detail_->SetSelection(look.spriteMax ? 0 : 1);
    frameRate_->SetValue(look.frameRate);
}

Look LauncherFrame::EditedLook() const {
    Look look;
    look.resScale = resolution_->GetSelection() + MIN_RES;
    look.spriteMax = detail_->GetSelection() == 0;
    look.frameRate = frameRate_->GetValue();
    return look;
}

void LauncherFrame::ShowEditedKeys() {
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const wxString name = keys::Name(edited_[i]);
        // Buttons treat '&' as a mnemonic marker.
        wxString label = name;
        label.Replace("&", "&&");
        keyButtons_[i]->SetLabel(label);
        keyButtons_[i]->SetToolTip(wxString::Format("%s: %s. Click to change it.", keys::ACTIONS[i].label, name));
        // A key that differs from the game's own stands out.
        wxFont font = keyButtons_[i]->GetParent()->GetFont();
        if (edited_[i] != keys::ACTIONS[i].def) font.MakeBold();
        keyButtons_[i]->SetFont(font);
    }
    book_->GetPage(PAGE_KEYS)->Layout();
}

void LauncherFrame::ChangeKey(int action) {
    const keys::Action& a = keys::ACTIONS[action];
    const int key = keys::AskKey(this, a.label);
    if (key < 0 || key == edited_[action]) return;
    if (key != 0) {
        for (int other = 0; other < keys::ACTION_COUNT; ++other) {
            if (other == action || edited_[other] != key) continue;
            const wxString question = wxString::Format(
                "%s is already the key for %s.\n\nUse it for %s instead? %s will have no key.", keys::Name(key),
                keys::ACTIONS[other].label, a.label, keys::ACTIONS[other].label);
            if (wxMessageBox(question, "Key bindings", wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
            edited_[other] = 0;
        }
    }
    edited_[action] = key;
    ShowEditedKeys();
}

void LauncherFrame::About() {
    const wxString title = wxString("About ") + APP_TITLE;
    const wxString heading = wxString(APP_TITLE) + " " + APP_VERSION_TEXT;
    const wxString blurb = "Starts testdrive-enhanced, Test Drive (Accolade, 1987) on SDL3 with a smooth, "
                           "high-resolution road view, and the Amiga release's features to mix in.";
#ifdef __WXMSW__
    // The Windows task dialog.
    const wxString content = wxString::Format(
        "%s\n\n"
        "Author: Reinhold Schertler\n"
        "Website: <a href=\"%s\">github.com/StrikerAUT</a>\n"
        "Source: <a href=\"%s\">github.com/StrikerAUT/testdrive-enhanced</a>\n"
        "Support, please like and subscribe: <a href=\"%s\">PreRetro - Gaming mit Reini und Chrisi</a>",
        blurb, WEBSITE, SOURCE, SUPPORT);
    wxIcon icon;
    icon.CopyFromBitmap(AppBitmap(FromDIP(32)));
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof dialog;
    dialog.hwndParent = static_cast<HWND>(GetHWND());
    dialog.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_USE_HICON_MAIN | TDF_ALLOW_DIALOG_CANCELLATION |
                     TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON;
    dialog.pszWindowTitle = title.wc_str();
    dialog.hMainIcon = static_cast<HICON>(icon.GetHICON());
    dialog.pszMainInstruction = heading.wc_str();
    dialog.pszContent = content.wc_str();
    dialog.pfCallback = AboutCallback;
    TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr);
#else
    wxDialog dialog(this, wxID_ANY, title);
    auto* body = new wxBoxSizer(wxHORIZONTAL);
    body->Add(new wxStaticBitmap(&dialog, wxID_ANY, AppBitmap(dialog.FromDIP(48))), 0, wxALL, dialog.FromDIP(12));

    auto* text = new wxBoxSizer(wxVERTICAL);
    auto* headingText = new wxStaticText(&dialog, wxID_ANY, heading);
    headingText->SetFont(dialog.GetFont().Bold().Scaled(1.3f));
    text->Add(headingText, 0, wxBOTTOM, dialog.FromDIP(8));
    text->Add(new wxStaticText(&dialog, wxID_ANY, blurb), 0, wxBOTTOM, dialog.FromDIP(12));
    text->Add(new wxStaticText(&dialog, wxID_ANY, "Author: Reinhold Schertler"));
    AddLink(&dialog, text, "Website:", "github.com/StrikerAUT", WEBSITE);
    AddLink(&dialog, text, "Source:", "github.com/StrikerAUT/testdrive-enhanced", SOURCE);
    AddLink(&dialog, text, "Support, please like and subscribe:", "PreRetro - Gaming mit Reini und Chrisi", SUPPORT);
    body->Add(text, 1, wxTOP | wxRIGHT | wxBOTTOM, dialog.FromDIP(12));

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(body, 1, wxEXPAND);
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxALL, dialog.FromDIP(8));
    dialog.SetSizerAndFit(all);
    dialog.CentreOnParent();
    dialog.ShowModal();
#endif
}
