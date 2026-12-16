#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include "media.h"
#include "../handheld_profile.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
using namespace alpha::discs;
constexpr wchar_t title[] = L"Street Fighter Alpha Anthology (RC1.2)";
constexpr UINT progress_message = WM_APP + 21, done_message = WM_APP + 22;
constexpr int browse_id = 100, play_id = 101, media_id = 102, guide_id = 103, list_id = 104, scan_id = 105;
#ifdef ALPHA_READY_EDITION
constexpr bool ready_edition = true;
#else
constexpr bool ready_edition = false;
#endif
constexpr ImportMode import_mode = ready_edition ? ImportMode::Verify : ImportMode::Prepare;

std::wstring wide(std::string_view text) {
    const auto* bytes = reinterpret_cast<const char8_t*>(text.data());
    return fs::path(std::u8string_view(bytes, text.size())).wstring();
}

bool regular(const fs::path& path) {
    std::error_code error;
    return fs::is_regular_file(path, error);
}

struct Player {
    fs::path executable;
    std::vector<std::wstring> args;
    bool ready = false;
};

Player player_for(const fs::path& root, const Game& game, const Imported& input) {
    const auto players = ready_edition ? root / "runtime" : root;
    const auto data = players / "data";
    const auto save = root / "saves" / game.key;
    switch (game.media) {
    case Media::Saturn:
        return {players / "AlphaSaturn.exe", {L"--game", (input.play_image.empty() ? input.image : input.play_image).wstring(), L"--language", L"japanese",
                                         L"--preferences", save.wstring()}, true};
    case Media::Dreamcast:
        return {players / "AlphaDreamcast.exe", {L"--game", (input.play_image.empty() ? input.image : input.play_image).wstring(), L"--language", L"japanese",
                                            L"--preferences", save.wstring()}, true};
    case Media::Naomi:
        return {players / "AlphaNaomi.exe", {L"--game", input.image.wstring(), L"--language", L"japanese",
                                        L"--preferences", save.wstring()}, true};
    case Media::Changer:
        return {players / "AlphaPublicity.exe", {L"--game", input.image.wstring(), L"--preferences", save.wstring(),
                                            L"--region", wide(input.region)}, true};
    case Media::PSP:
        return {players / "AlphaMax.exe", {L"--data", (data / "max").wstring()},
                regular(data / "max/image.bin") && fs::is_directory(data / "max/files/flash/font")};
    case Media::PS2: {
        const auto collection = ready_edition ? players / "collection" : players;
        const auto games_data = collection / "data";
        return {collection / "AlphaAnthology.exe",
                {L"--launch-game", wide(game.key), L"--data", (games_data / game.key).wstring()},
                ps2_player_data_ready(games_data, game.key)};
    }
    case Media::GBC: case Media::GBA: case Media::SNES: {
        const auto* profile = alpha::handheldProfile(game.key);
        const auto retroarch = data / "handheld/retroarch";
        const auto core = retroarch / "cores" / (std::string(profile->core) + "_libretro.dll");
        const auto video = retroarch / (profile->lcd ? "shaders/handheld/lcd3x.glslp" : "filters/video/Normal2x.filt");
        return {retroarch / "retroarch.exe", {L"--libretro", core.wstring()},
                regular(core) && regular(video) && regular(retroarch / "overlays" / profile->bezel)};
    }
    }
    return {};
}

void configure_handheld(Player& player, const fs::path& root, HWND window,
                         const Game& game, const Imported& input) {
    const auto& profile = *alpha::handheldProfile(game.key);
    const auto runtime = player.executable.parent_path();
    const auto preferences = root / "saves" / game.key;
    for (const auto folder : {"saves", "states", "screenshots", "system"})
        fs::create_directories(preferences / folder);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor))
        throw std::runtime_error("Windows could not report the game display size.");
    const auto layout = alpha::handheldLayout(profile, monitor.rcMonitor.right - monitor.rcMonitor.left,
                                              monitor.rcMonitor.bottom - monitor.rcMonitor.top);
    const auto save = [&](const fs::path& name, const std::string& config) {
        std::ofstream output(preferences / name, std::ios::binary);
        output << config;
        output.close();
        if (!output) throw std::runtime_error("The RetroArch profile could not be written.");
    };
    save("overlay.cfg", alpha::handheldOverlayConfig(profile, layout, runtime));
    save("retroarch.cfg", alpha::handheldConfig(profile, layout, runtime, preferences));
    player.args.insert(player.args.end(), {L"--config", (preferences / "retroarch.cfg").wstring()});
    if (profile.lcd)
        player.args.insert(player.args.end(), {L"--set-shader", (runtime / "shaders/handheld/lcd3x.glslp").wstring()});
    player.args.push_back((input.play_image.empty() ? input.image : input.play_image).wstring());
}

std::wstring quote(std::wstring_view value) {
    std::wstring result = L"\"";
    unsigned slashes = 0;
    for (const auto character : value) {
        if (character == L'\\') {
            ++slashes;
            continue;
        }
        result.append(character == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        slashes = 0;
        result.push_back(character);
    }
    result.append(slashes * 2, L'\\');
    return result + L"\"";
}

void start(const Player& player) {
    std::wstring command = quote(player.executable.wstring());
    for (const auto& argument : player.args) command += L" " + quote(argument);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    const auto working = player.executable.parent_path();
    if (!CreateProcessW(player.executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        working.c_str(), &startup, &process))
        throw std::runtime_error("Windows could not launch the selected player.");
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

class App {
    fs::path root_;
    HWND window_{}, list_{}, heading_{}, input_{}, state_{}, browse_{}, play_{}, scan_{}, media_{}, guide_{}, progress_{};
    HBRUSH paper_ = CreateSolidBrush(RGB(243,246,250));
    HBRUSH header_ = CreateSolidBrush(RGB(22,31,45));
    HFONT normal_{}, display_{}, small_{};
    std::thread importer_;
    std::wstring result_;
    std::wstring failure_;
    unsigned selected_ = static_cast<unsigned>(games.size() - 1);
    bool working_ = false;

    HWND control(const wchar_t* type, const wchar_t* label, DWORD style, int id = 0, DWORD extended = 0) {
        auto child = CreateWindowExW(extended, type, label, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
                                    window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
        SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(normal_), 0);
        return child;
    }

    static void place(HWND control, int x, int y, int width, int height) {
        MoveWindow(control, x, y, width, height, TRUE);
    }

    void create() {
        normal_ = CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        display_ = CreateFontW(-25,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        small_ = CreateFontW(-14,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        list_ = control(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP,
                        list_id, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(list_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        ListView_SetTextBkColor(list_, CLR_NONE);
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.cx = 342;
        column.pszText = const_cast<wchar_t*>(L"Game");
        ListView_InsertColumn(list_, 0, &column);
        column.cx = 144;
        column.pszText = const_cast<wchar_t*>(L"Status");
        ListView_InsertColumn(list_, 1, &column);
        for (unsigned i = 0; i < games.size(); ++i) {
            auto name = wide(games[i].name);
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = i;
            item.pszText = name.data();
            ListView_InsertItem(list_, &item);
        }
        heading_ = control(L"STATIC", L"", SS_LEFT);
        SendMessageW(heading_, WM_SETFONT, reinterpret_cast<WPARAM>(display_), 0);
        input_ = control(L"STATIC", L"", SS_LEFT);
        state_ = control(L"STATIC", L"", SS_LEFT);
        browse_ = control(L"BUTTON", ready_edition ? L"Verify Game File" : L"Import Game File", BS_DEFPUSHBUTTON | WS_TABSTOP, browse_id);
        play_ = control(L"BUTTON", L"Play", BS_PUSHBUTTON | WS_TABSTOP, play_id);
        if (ready_edition) scan_ = control(L"BUTTON", L"Scan Media Folder", BS_PUSHBUTTON | WS_TABSTOP, scan_id);
        media_ = control(L"BUTTON", L"Open Media Folder", BS_PUSHBUTTON | WS_TABSTOP, media_id);
        guide_ = control(L"BUTTON", L"Open Setup Guide", BS_PUSHBUTTON | WS_TABSTOP, guide_id);
        progress_ = control(PROGRESS_CLASSW, L"", PBS_SMOOTH);
        SendMessageW(progress_, PBM_SETRANGE32, 0, 100);
        ShowWindow(progress_, SW_HIDE);
        ListView_SetItemState(list_, selected_, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list_, selected_, FALSE);
        refresh();
    }

    void layout() const {
        if (!guide_) return;
        RECT dimensions{};
        GetClientRect(window_, &dimensions);
        const int left = std::max(460, int(dimensions.right * .54));
        const int right = left + 44;
        const int panel = dimensions.right - right - 24;
        place(list_, 24, 97, left, dimensions.bottom - 126);
        ListView_SetColumnWidth(list_, 0, left - 172);
        ListView_SetColumnWidth(list_, 1, 151);
        place(heading_, right, 102, panel, 66);
        place(input_, right, 184, panel, 118);
        place(state_, right, 307, panel, 85);
        place(progress_, right, 395, panel, 14);
        place(browse_, right, 428, 164, 42);
        place(play_, right + 176, 428, 95, 42);
        if (scan_) place(scan_, right, 479, 164, 36);
        place(media_, right, dimensions.bottom - 67, 164, 36);
        place(guide_, right + 176, dimensions.bottom - 67, 146, 36);
    }

    void refresh() const {
        if (!guide_) return;
        for (unsigned index = 0; index < games.size(); ++index) {
            const auto& game = games[index];
            const auto input = imported(root_, game.media, import_mode);
            const auto player = player_for(root_, game, input);
            std::wstring status = L"Media required";
            if (!input.image.empty()) status = player.ready && regular(player.executable) ? L"Ready to play" :
                ready_edition ? L"Check installation" : L"Local build required";
            else if (!named_image(root_, game.media).empty())
                status = cartridge(game.media) && player.ready && regular(player.executable) ? L"Game file found" : L"Ready to import";
            ListView_SetItemText(list_, index, 1, status.data());
        }
        const auto& game = games[selected_];
        const auto& source = profile(game.media);
        const auto input = imported(root_, game.media, import_mode);
        const auto player = player_for(root_, game, input);
        SetWindowTextW(heading_, wide(game.name).c_str());
        std::wstring details = wide(source.name) + L"\r\n" + wide(source.revision) +
                               L"\r\n\r\nmedia\\" + wide(source.filename);
        if (cartridge(game.media)) {
            const auto* profile = alpha::handheldProfile(game.key);
            details = wide(source.name) + L"\r\n" + wide(source.revision) + L"\r\n\r\n" +
                      (fs::path("data") / profile->key / (std::string("game.") + profile->extension)).wstring();
        }
        if (!source.alternate.empty()) details += L"  or  " + wide(source.alternate);
        if (ready_edition) {
            details = wide(source.name) + L"\r\n" + wide(source.revision);
            if (!input.image.empty()) details += L"\r\n\r\nVerified file: " + input.image.filename().wstring();
        }
        SetWindowTextW(input_, details.c_str());
        const bool dropped_rom = !ready_edition && cartridge(game.media) && !named_image(root_, game.media).empty();
        const bool ready = (!input.image.empty() || dropped_rom) && player.ready && regular(player.executable);
        std::wstring status = ready_edition ? L"Choose your game file or scan the Media folder." :
            L"Choose your game image or place the named file in the media folder.";
        if (!input.image.empty()) {
            if (ready) status = L"Ready to play.";
            else if (ready_edition) status = L"Game file verified. Extract every numbered ZIP into the same folder.";
            else if (!regular(player.executable)) status = L"Media verified. Install " + player.executable.filename().wstring() +
                L" and its matching data beside this launcher. Open Setup Guide for the build steps.";
            else status = L"Media verified. The player needs its prepared data. Open Setup Guide for the expected folders.";
        }
        else if (dropped_rom && ready) status = L"Game file found. Choose Play to verify it and open RetroArch.";
        else if (!ready_edition && !named_image(root_, game.media).empty()) status = L"Game file found. Choose Import Game File to verify and prepare it.";
        SetWindowTextW(state_, status.c_str());
        EnableWindow(play_, ready && !working_);
        EnableWindow(browse_, !working_);
        if (scan_) EnableWindow(scan_, !working_);
        EnableWindow(list_, !working_);
    }

    void browse(bool scan = false) {
        if (working_) return;
        const auto kind = games[selected_].media;
        fs::path path = ready_edition ? fs::path{} : named_image(root_, kind);
        if (!scan && (path.empty() || !imported(root_, kind, import_mode).image.empty())) {
            std::array<wchar_t, 32768> filename{};
            std::wstring filters = ready_edition ? L"All files" : L"Supported game files";
            filters.push_back(L'\0');
            filters += ready_edition ? L"*.*" : wide(profile(kind).extensions);
            filters.append(2, L'\0');
            const auto initial = root_ / "media";
            OPENFILENAMEW dialog{};
            dialog.lStructSize = sizeof(dialog);
            dialog.hwndOwner = window_;
            dialog.lpstrFile = filename.data();
            dialog.nMaxFile = filename.size();
            dialog.lpstrInitialDir = initial.c_str();
            dialog.lpstrFilter = filters.c_str();
            dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            if (!GetOpenFileNameW(&dialog)) return;
            path = filename.data();
        }
        working_ = true;
        refresh();
        SetWindowTextW(state_, scan ? L"Scanning the Media folder..." : L"Verifying game file...");
        SendMessageW(progress_, PBM_SETPOS, 0, 0);
        ShowWindow(progress_, SW_SHOW);
        importer_ = std::thread([this, kind, path, scan] {
            try {
                const auto progress = [this](unsigned percent, std::string_view) {
                    PostMessageW(window_, progress_message, percent, 0);
                };
                const auto imported_files = scan ? scan_media(root_, kind, progress) : import_image(root_, kind, path, progress, import_mode);
                result_ = imported_files.assets.empty() ? L"Game file verified." : L"Disc assets prepared successfully.";
            } catch (const std::exception& error) {
                failure_ = wide(error.what());
            }
            PostMessageW(window_, done_message, 0, 0);
        });
    }

    void play() const {
        const auto& game = games[selected_];
        auto input = imported(root_, game.media, import_mode);
        if (!ready_edition && input.image.empty() && cartridge(game.media)) {
            const auto path = named_image(root_, game.media);
            if (!path.empty()) input = import_image(root_, game.media, path, {});
        }
        auto player = player_for(root_, game, input);
        if (input.image.empty() || !player.ready || !regular(player.executable))
            throw std::runtime_error("Import the matching original media and install the local player first.");
        if (cartridge(game.media)) configure_handheld(player, root_, window_, game, input);
        start(player);
    }

    void paint() const {
        PAINTSTRUCT paint{};
        auto device = BeginPaint(window_, &paint);
        RECT area{};
        GetClientRect(window_, &area);
        FillRect(device, &area, paper_);
        area.bottom = 76;
        FillRect(device, &area, header_);
        SetBkMode(device, TRANSPARENT);
        SetTextColor(device, RGB(255,255,255));
        SelectObject(device, display_);
        TextOutW(device,24,15,title,std::size(title)-1);
        SelectObject(device,small_);
        constexpr std::wstring_view label = ready_edition ? L"READY-TO-PLAY EDITION" : L"DISC EDITION";
        SetTextColor(device, RGB(244,181,103));
        TextOutW(device,25,49,label.data(),int(label.size()));
        EndPaint(window_, &paint);
    }
public:
    explicit App(fs::path root) : root_(std::move(root)) {}
    ~App() {
        if (importer_.joinable()) importer_.join();
        DeleteObject(normal_);
        DeleteObject(display_);
        DeleteObject(small_);
        DeleteObject(paper_);
        DeleteObject(header_);
    }

    LRESULT message(HWND window, UINT event, WPARAM wparam, LPARAM lparam) {
        window_ = window;
        switch (event) {
        case WM_CREATE: create(); return 0;
        case WM_PAINT: paint(); return 0;
        case WM_SIZE: layout(); return 0;
        case WM_GETMINMAXINFO: {
            auto& minimum = *reinterpret_cast<MINMAXINFO*>(lparam);
            minimum.ptMinTrackSize = {938, 630};
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            auto dc = reinterpret_cast<HDC>(wparam);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(22,31,45));
            return reinterpret_cast<LRESULT>(paper_);
        }
        case WM_NOTIFY: {
            const auto* notification = reinterpret_cast<const NMLISTVIEW*>(lparam);
            if (notification->hdr.idFrom == list_id && notification->hdr.code == LVN_ITEMCHANGED &&
                (notification->uChanged & LVIF_STATE) && !(notification->uOldState & LVIS_SELECTED) &&
                (notification->uNewState & LVIS_SELECTED) && notification->iItem >= 0) {
                selected_ = unsigned(notification->iItem);
                refresh();
            }
            break;
        }
        case WM_COMMAND:
            try {
                switch (LOWORD(wparam)) {
                case browse_id: browse(); break;
                case scan_id: browse(true); break;
                case play_id: play(); break;
                case media_id: {
                    const auto folder = root_ / "media";
                    fs::create_directories(folder);
                    ShellExecuteW(window_, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                }
                case guide_id:
                    ShellExecuteW(window_, L"open", (root_ / "README.txt").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                }
            } catch (const std::exception& error) {
                MessageBoxW(window_, wide(error.what()).c_str(), title, MB_OK | MB_ICONERROR);
            }
            return 0;
        case WM_ACTIVATE: if (!working_) refresh(); break;
        case progress_message: SendMessageW(progress_, PBM_SETPOS, wparam, 0); return 0;
        case done_message:
            importer_.join();
            working_ = false;
            ShowWindow(progress_, SW_HIDE);
            refresh();
            if (!failure_.empty()) {
                MessageBoxW(window_, failure_.c_str(), L"Game file could not be imported", MB_OK | MB_ICONWARNING);
                failure_.clear();
            } else {
                MessageBoxW(window_, result_.c_str(), title, MB_OK | MB_ICONINFORMATION);
            }
            return 0;
        case WM_CLOSE:
            if (working_) {
                MessageBoxW(window_, L"Let the current import finish before closing.", title, MB_OK);
                return 0;
            }
            break;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(window, event, wparam, lparam);
    }
};

LRESULT CALLBACK window_proc(HWND window, UINT event, WPARAM wparam, LPARAM lparam) {
    if (event == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return app ? app->message(window, event, wparam, lparam) : DefWindowProcW(window, event, wparam, lparam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int show) {
    SetProcessDPIAware();
    std::array<wchar_t, 32768> filename{};
    const auto length = GetModuleFileNameW(nullptr, filename.data(), filename.size());
    if (!length || length >= filename.size()) return 1;
    App app(fs::path(filename.data()).parent_path());
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&controls);
    WNDCLASSW type{};
    type.lpfnWndProc = window_proc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    type.lpszClassName = L"AlphaAnthologyDiscEdition";
    if (!RegisterClassW(&type)) return 1;
    auto window = CreateWindowW(type.lpszClassName, title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                               CW_USEDEFAULT, CW_USEDEFAULT, 1120, 686, nullptr, nullptr, instance, &app);
    if (!window) return 1;
    ShowWindow(window, show);
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return int(message.wParam);
}
