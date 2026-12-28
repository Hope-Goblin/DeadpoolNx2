// The Homebrew Menu's entry for Deadpool, sdmc:/switch/deadpool-nx-sw2/deadpool-nx-sw2.nro. With the game in its place
// it has a menu: play (the program, deadpool-sw2.nro, beside it), and the options that go into deadpool.toml. Without, it installs what the player
// pasted into sdmc:/deadpool-game: the disc's image is copied out, unpacked files are moved.
// The drawing, and disc.cpp, are those of hopeops3's launcher.
#include "canvas.h"
#include "disc.h"
#include "scenery.h"

#include <dirent.h>
#include <strings.h>
#include <switch.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#ifndef DP_VERSION
#define DP_VERSION "0"
#endif

// app/katamari_switch.toml, the options file the program writes where there is none (fonts.S).
extern "C" const char player_options[], player_options_end[];

namespace
{
    constexpr const char* kPaste = "sdmc:/deadpool-game";
    constexpr const char* kFolder = "sdmc:/switch/deadpool-nx-sw2";
    constexpr const char* kProgram = "sdmc:/switch/deadpool-nx-sw2/deadpool-sw2.nro";
    constexpr const char* kGame = "sdmc:/switch/deadpool-nx-sw2/game";
    constexpr const char* kOldGame = "sdmc:/switch/deadpool-nx/game";      // where the program looks too
    constexpr const char* kNote = "sdmc:/switch/deadpool-nx-sw2/installing.txt";    // there while kGame is not whole
    constexpr const char* kOptions = "sdmc:/switch/deadpool-nx-sw2/deadpool.toml";     // the program's; it writes one where there is none
    constexpr u64 kLeastMemory = 1536ull << 20;     // started from the album there is about 0.4 GB
    constexpr uint32_t kExecutable = 23183360;      // default.xex of the disc the program is made from

    bool Is(const std::string& path, bool folder)
    {
        struct stat st{};
        return stat(path.c_str(), &st) == 0 && (folder ? S_ISDIR(st.st_mode) : S_ISREG(st.st_mode));
    }
    bool HasGame(const std::string& folder) { return Is(folder + "/default.xex", false) && Is(folder + "/TransGame", true); }
    // The program reads kGame wherever there is such a folder.
    bool Ready() { return HasGame(kGame) ? !Is(kNote, false) : !Is(kGame, true) && HasGame(kOldGame); }
    std::string Name(const std::string& path) { return path.substr(path.rfind('/') + 1); }

    std::vector<std::string> Names(const std::string& folder)
    {
        std::vector<std::string> names;
        if (DIR* dir = opendir(folder.c_str()))
        {
            while (dirent* entry = readdir(dir))
                if (entry->d_name[0] != '.') names.push_back(entry->d_name);
            closedir(dir);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    struct Pasted
    {
        std::vector<std::string> images;    // disc images (.iso)
        std::string unpacked;               // the folder with the disc's files
    };

    void Look(const std::string& folder, Pasted& out, int depth = 0)
    {
        if (out.unpacked.empty() && HasGame(folder)) { out.unpacked = folder; return; }
        for (const std::string& name : Names(folder))
        {
            const std::string path = folder + "/" + name;
            if (Is(path, true)) { if (depth < 4) Look(path, out, depth + 1); }
            else if (name.size() > 4 && strcasecmp(name.c_str() + name.size() - 4, ".iso") == 0) out.images.push_back(path);
        }
    }

    // To its place; one there already with the same size is the same one, and the pasted one stays where it is.
    bool Move(const std::string& from, const std::string& to)
    {
        struct stat a{}, b{};
        if (stat(from.c_str(), &a) != 0) return false;
        if (stat(to.c_str(), &b) == 0)
        {
            if (S_ISDIR(a.st_mode) != S_ISDIR(b.st_mode)) return false;
            if (S_ISDIR(a.st_mode))
            {
                bool ok = true;
                for (const std::string& name : Names(from)) ok = Move(from + "/" + name, to + "/" + name) && ok;
                return ok;
            }
            if (a.st_size == b.st_size) return true;
            if (std::remove(to.c_str()) != 0) return false;
        }
        return std::rename(from.c_str(), to.c_str()) == 0;
    }

    // ---- the player's options --------------------------------------------------
    // One `key = value` line of deadpool.toml, before its first [table]. The rest of the file stays as it is.
    struct Line { size_t from = std::string::npos, to = 0, value = 0; };
    Line Find(const std::string& text, const std::string& key)
    {
        for (size_t at = 0; at < text.size();)
        {
            const size_t end = std::min(text.find('\n', at), text.size());
            size_t p = text.find_first_not_of(" \t", at);
            if (p < end && text[p] == '[') break;
            if (p < end && text.compare(p, key.size(), key) == 0)
            {
                p = text.find_first_not_of(" \t", p + key.size());
                if (p < end && text[p] == '=') return { at, end, p + 1 };
            }
            at = end + 1;
        }
        return {};
    }

    bool ReadAll(const char* path, std::string& text)
    {
        FILE* file = std::fopen(path, "rb");
        if (!file) return false;
        char part[4096];
        for (size_t n; (n = std::fread(part, 1, sizeof part, file)) > 0;) text.append(part, n);
        const bool ok = !std::ferror(file);
        std::fclose(file);
        return ok;
    }

    bool WriteOptions(const std::string& text)
    {
        // Whole beside the old one first: the power may go at any time.
        const std::string fresh = std::string(kOptions) + ".new";
        FILE* file = std::fopen(fresh.c_str(), "wb");
        if (!file) return false;
        bool ok = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        ok = std::fclose(file) == 0 && ok;
        if (ok && Is(kOptions, false)) ok = std::remove(kOptions) == 0;
        return ok && std::rename(fresh.c_str(), kOptions) == 0;
    }

    struct Choice { std::string value, label; };    // the value as deadpool.toml has it
    struct Setting
    {
        const char *group, *key, *label, *help;
        std::vector<Choice> choices;
        std::string fallback;       // what the program does without the line
    };

    // Each of these is read by the program, and seen to act in Deadpool's own drawing or input code. Not here:
    // dynamic resolution and SMAA, which wait for a shader of another game and do nothing in this one.
    const std::vector<Setting>& Settings()
    {
        static const std::vector<Setting> all = {
            { "Game", "deadpool_frame_rate", "Frame rate",
              "60 is smoother. Busy fights can drop below it, and the battery lasts less. 30 is the Xbox 360's.",
              { { "\"60\"", "60 fps" }, { "\"30\"", "30 fps" } }, "\"60\"" },
            { "Game", "language", "Language",
              "The language of the menus and subtitles. Automatic takes the console's, or English where the game has no such language.",
              { { "\"english\"", "English" }, { "\"spanish\"", "Spanish" }, { "\"french\"", "French" }, { "\"german\"", "German" },
                { "\"italian\"", "Italian" }, { "\"auto\"", "Automatic" } }, "\"english\"" },
            { "Display", "banjo_renut_display_height_docked", "Resolution on the TV",
              "1080p is sharper. 720p is less than half the work for the graphics chip: choose it if 60 fps does not hold on the TV. "
              "In your hands the game is always 720p.",
              { { "1080", "1080p" }, { "720", "720p" } }, "1080" },
            { "Display", "msaa_level", "Edge smoothing",
              "Smooths jagged edges. 4x is the Xbox 360's own, and the most work for the graphics chip.",
              { { "1", "Off" }, { "2", "2x" }, { "4", "4x" } }, "1" },
            { "Display", "banjo_renut_anisotropy_cap", "Distant textures",
              "How sharp floors and walls stay as they run into the distance. Original is the Xbox 360's, and a little more work "
              "for the graphics chip.",
              { { "2", "Faster" }, { "0", "Original" } }, "2" },
            { "Display", "banjo_show_fps", "Frame rate counter",
              "Shows the frames a second in the top left corner. In the game, + and - together open a menu with the same switch.",
              { { "false", "Off" }, { "true", "On" } }, "false" },
            { "Controls", "input_xbox_layout", "Buttons",
              "Switch letters: A in the game is the button marked A. Xbox positions: A in the game is the lowest button, as on an "
              "Xbox controller.",
              { { "false", "Switch letters" }, { "true", "Xbox positions" } }, "false" },
            { "Controls", "deadpool_button_pictures", "Button pictures",
              "The buttons the game shows, quick time events included. Switch: the one to press on this controller. Xbox: the "
              "game's own pictures. What each button does stays the same.",
              { { "\"switch\"", "Switch" }, { "\"xbox\"", "Xbox" } }, "\"switch\"" },
            { "Controls", "input_rumble", "Vibration", "The game's own controller vibration.",
              { { "true", "On" }, { "false", "Off" } }, "true" },
            { "Support", "deadpool_perf_log", "Performance log",
              "Writes frame rates and timings to the folder logs, for finding out why something is slow. Leave it off to play.",
              { { "false", "Off" }, { "true", "On" } }, "false" },
        };
        return all;
    }

    class Options
    {
    public:
        void Load() { text.clear(); if (!ReadAll(kOptions, text)) text.assign(player_options, player_options_end); }

        // Which of the setting's choices the file has; -1 for a value put there by hand that is none of them.
        int Chosen(const Setting& s) const
        {
            const std::string value = Value(s);
            for (size_t i = 0; i < s.choices.size(); i++)
                if (strcasecmp(s.choices[i].value.c_str(), value.c_str()) == 0) return int(i);
            return -1;
        }
        std::string Shown(const Setting& s) const
        {
            const int at = Chosen(s);
            return at < 0 ? Value(s) : s.choices[size_t(at)].label;
        }
        bool Set(const Setting& s, const std::string& value)
        {
            const std::string line = std::string(s.key) + " = " + value;
            std::string next = text;
            const Line at = Find(next, s.key);
            if (at.from != std::string::npos)
            {
                const bool cr = at.to > at.from && next[at.to - 1] == '\r';
                next.replace(at.from, at.to - cr - at.from, line);
            }
            else next = "# " + std::string(s.label) + " (the launcher's options).\n" + line + "\n\n" + next;
            if (!WriteOptions(next)) return false;
            text = next;
            return true;
        }
        // The program's own answer without a line is 30, for whoever starts it without this launcher.
        bool Settle()
        {
            const Setting& rate = Settings().front();
            return (Is(kOptions, false) && Find(text, rate.key).from != std::string::npos) || Set(rate, rate.choices[size_t(std::max(0, Chosen(rate)))].value);
        }

    private:
        std::string Value(const Setting& s) const
        {
            const Line at = Find(text, s.key);
            if (at.from == std::string::npos) return s.fallback;
            std::string value = text.substr(at.value, at.to - at.value);
            // A comment after it, and the space around it.
            bool quoted = false;
            for (size_t i = 0; i < value.size(); i++)
            {
                if (value[i] == '"') quoted = !quoted;
                else if (value[i] == '#' && !quoted) { value.resize(i); break; }
            }
            const size_t from = value.find_first_not_of(" \t\r"), to = value.find_last_not_of(" \t\r");
            return from == std::string::npos ? "" : value.substr(from, to - from + 1);
        }
        std::string text;
    };

    // ---- the screen -----------------------------------------------------------
    using ui::Align;
    using ui::Canvas;
    using ui::Clamp;
    using ui::Color;
    using ui::Font;

    constexpr int kWidth = 1920, kHeight = 1080;
    constexpr float kLeft = 96, kRight = kWidth - 96;
    constexpr Color kAccent{ 214, 38, 38 }, kWhite{ 244, 243, 240 }, kText{ 198, 198, 196 }, kDim{ 132, 134, 136 },
        kFaint{ 70, 73, 77 }, kInk{ 13, 13, 15 }, kGood{ 122, 204, 126 }, kBad{ 255, 92, 72 }, kWarn{ 255, 196, 84 };

    double Now() { return double(armTicksToNs(armGetSystemTick())) / 1e9; }

    // The window: a 1080p picture drawn in memory, and shown. Where the system
    // gives no 1080p window the picture is made smaller for a 720p one.
    class Display
    {
    public:
        bool Open()
        {
            frame.Make(kWidth, kHeight, 0xFF000000u);
            for (const int height : { 1080, 720 })
            {
                if (R_FAILED(framebufferCreate(&buffer, nwindowGetDefault(), u32(height * 16 / 9), u32(height), PIXEL_FORMAT_RGBA_8888, 2)))
                    continue;
                if (R_SUCCEEDED(framebufferMakeLinear(&buffer)))
                {
                    lines = height;
                    return true;
                }
                framebufferClose(&buffer);
            }
            return false;
        }

        void Close() { if (lines) framebufferClose(&buffer); lines = 0; }

        void Show()
        {
            u32 stride = 0;
            u8* const out = static_cast<u8*>(framebufferBegin(&buffer, &stride));
            if (!out) return;
            if (lines == kHeight)
                for (int y = 0; y < kHeight; y++) std::memcpy(out + size_t(y) * stride, frame.Row(y), kWidth * 4);
            else
                for (int y = 0; y < 720; y++)
                {
                    // Three rows and columns into two, each a mean of two.
                    u32* const row = reinterpret_cast<u32*>(out + size_t(y) * stride);
                    const u32* const a = frame.Row(y * 3 / 2);
                    const u32* const b = frame.Row(std::min(kHeight - 1, y * 3 / 2 + 1));
                    for (int x = 0; x < 1280; x++)
                    {
                        const int at = x * 3 / 2, next = std::min(kWidth - 1, at + 1);
                        const u32 rb = (a[at] & 0xFF00FF) + (a[next] & 0xFF00FF) + (b[at] & 0xFF00FF) + (b[next] & 0xFF00FF);
                        const u32 g = (a[at] >> 8 & 255) + (a[next] >> 8 & 255) + (b[at] >> 8 & 255) + (b[next] >> 8 & 255);
                        row[x] = 0xFF000000u | (rb >> 2 & 0xFF00FF) | (g >> 2) << 8;
                    }
                }
            framebufferEnd(&buffer);
        }

        ui::Picture frame;

    private:
        Framebuffer buffer{};
        int lines = 0;
    };


    class Installer
    {
    public:
        Installer(PadState& pad, Display& display) : pad(pad), display(display), draw(display.frame)
        {
            scenery::Backdrop(backdrop, kWidth, kHeight);
            Look(kPaste, pasted);
            options.Load();
            last = Now();
        }

        // Until the player leaves, or the program is to start.
        void Run()
        {
            Show();
            while (appletMainLoop())
            {
                padUpdate(&pad);
                const u64 down = padGetButtonsDown(&pad);
                if (!spent.empty())
                {
                    if (down & HidNpadButton_X) Delete();
                    else if (down & (HidNpadButton_A | HidNpadButton_B)) { said = "Installed. " + Name(spent) + " was kept."; spent.clear(); }
                    else if (down & HidNpadButton_Plus) return;
                    Show();
                    continue;
                }
                if (Menu())
                {
                    if (Choose(down | Repeated(padGetButtons(&pad)))) return;
                    Show();
                    continue;
                }
                if (down & (HidNpadButton_Plus | HidNpadButton_B)) return;
                if (down & HidNpadButton_A)
                {
                    if (const std::string wrong = Wrong(); !wrong.empty()) { bad = true; said = wrong; }
                    else if (Any()) Install();
                }
                Show();
            }
        }

        // What keeps the program from starting, whatever is installed.
        static std::string Wrong()
        {
            if (!Is(kProgram, false)) return "switch/deadpool-nx-sw2/deadpool-sw2.nro is missing: copy the port's files to the SD card again.";
            u64 memory = 0;
            svcGetInfo(&memory, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
            const AppletType type = appletGetAppletType();
            if ((type != AppletType_Application && type != AppletType_SystemApplication) || memory < kLeastMemory)
                return "Not enough memory: the Homebrew Menu was opened as an applet. Quit, open it by holding R while starting a game, "
                       "and start Deadpool again.";
            if (!envHasNextLoad()) return "This loader cannot start another program. Start Deadpool from the Homebrew Menu.";
            return "";
        }

        static bool Start()
        {
            const std::string argv = std::string("\"") + kProgram + "\"";
            return R_SUCCEEDED(envSetNextLoad(kProgram, argv.c_str()));
        }

    private:
        PadState& pad;
        Display& display;
        Canvas draw;
        ui::Picture backdrop;
        Pasted pasted;
        std::string said;
        std::string spent;      // the image just installed, while the player is asked whether to delete it
        bool bad = false;

        // The menu, once the game is installed.
        enum class Screen { Home, Options, Help };
        enum { kPlay, kOpenOptions, kOpenHelp, kQuit, kEntries };
        static constexpr int kCardTop = 172, kCardWide = int(kRight - kLeft), kCardTall = 484;
        Screen screen = Screen::Home;
        Options options;
        ui::Picture far, near, leftBehind;
        int home = kPlay;
        size_t setting = 0;
        float lit[kEntries] = { 1, 0, 0, 0 }, marker = 1, turn = 1;
        double last = 0, clock = 0, heldNext = 0;
        u64 heldKey = 0;
        bool warned = false;

        bool Menu() const { return spent.empty() && Ready() && Wrong().empty(); }

        // A direction kept down counts again after a while.
        u64 Repeated(u64 held)
        {
            const double now = Now();
            u64 key = 0;
            for (const u64 k : { u64(HidNpadButton_AnyUp), u64(HidNpadButton_AnyDown), u64(HidNpadButton_AnyLeft), u64(HidNpadButton_AnyRight) })
                if (held & k) { key = k; break; }
            if (key != heldKey) { heldKey = key; heldNext = now + 0.42; return 0; }
            if (!key || now < heldNext) return 0;
            heldNext = now + 0.11;
            return key;
        }

        void Go(Screen to)
        {
            leftBehind = display.frame;
            turn = 0;
            screen = to;
            said.clear();
        }

        // True once the launcher is to end, with or without a program for the loader to start.
        bool Choose(u64 down)
        {
            const bool up = down & HidNpadButton_AnyUp, below = down & HidNpadButton_AnyDown;
            const int side = down & HidNpadButton_AnyRight ? 1 : down & HidNpadButton_AnyLeft ? -1 : 0;
            if (down & HidNpadButton_Plus) return true;
            if (screen == Screen::Help)
            {
                if (down & (HidNpadButton_A | HidNpadButton_B)) Go(Screen::Home);
                return false;
            }
            if (screen == Screen::Options)
            {
                const std::vector<Setting>& all = Settings();
                if (down & HidNpadButton_B) { Go(Screen::Home); return false; }
                if (up) setting = (setting + all.size() - 1) % all.size();
                else if (below) setting = (setting + 1) % all.size();
                else if (side || (down & HidNpadButton_A))
                {
                    const Setting& s = all[setting];
                    const int count = int(s.choices.size()), at = options.Chosen(s);
                    bad = !options.Set(s, s.choices[size_t(at < 0 ? 0 : (at + (side ? side : 1) + count) % count)].value);
                    said = bad ? "The SD card could not be written: this option stays as it was." : "";
                }
                return false;
            }
            if (down & HidNpadButton_X) { Go(Screen::Options); return false; }
            if (up) home = kPlay;
            else if (below && home == kPlay) home = kOpenOptions;
            else if (side && home != kPlay) home = std::clamp(home + side, int(kOpenOptions), int(kQuit));
            else if (down & HidNpadButton_A)
            {
                if (home == kQuit) return true;
                if (home == kOpenOptions) Go(Screen::Options);
                else if (home == kOpenHelp) Go(Screen::Help);
                else if (options.Settle() || warned) { Starting(); if (Start()) return true; bad = true; said = "The game could not be started. Try again from the Homebrew Menu."; }
                else { bad = warned = true; said = "The SD card could not be written, so the game may run at 30 fps. Press A again to play."; }
            }
            return false;
        }

        bool Any() const { return !pasted.images.empty() || !pasted.unpacked.empty(); }

        void Install()
        {
            said.clear();
            bad = true;
            mkdir(kFolder, 0777);
            if (FILE* note = std::fopen(kNote, "w")) std::fclose(note);
            else { said = "The SD card could not be written."; return; }
            if (!pasted.unpacked.empty())
            {
                Progress("Moving the game's files to their place", 0, 0, "");
                mkdir(kGame, 0777);
                std::vector<std::string> names = Names(pasted.unpacked);
                std::string failed;
                for (const std::string& name : names)
                    if (name != "$SystemUpdate" && name.compare(0, 5, "PASTE") != 0 && !Is(pasted.unpacked + "/" + name + "/default.xex", false) &&
                        strcasecmp(name.c_str() + (name.size() > 4 ? name.size() - 4 : 0), ".iso") != 0 &&
                        !Move(pasted.unpacked + "/" + name, std::string(kGame) + "/" + name) && failed.empty()) failed = name;
                if (failed.empty()) Finish("Installed.");
                else said = failed + " could not be moved to its place.";
                Again();
                return;
            }
            std::string why;
            for (const std::string& path : pasted.images)
            {
                Progress("Reading " + Name(path), 0, 0, "");
                const disc::Image image = disc::Read(path);
                const auto program = std::find_if(image.files.begin(), image.files.end(), [](const disc::File& f) { return f.path == "default.xex"; });
                const bool deadpool = std::any_of(image.files.begin(), image.files.end(), [](const disc::File& f) { return f.path.compare(0, 10, "TransGame/") == 0; });
                if (!image.error.empty()) { why = Name(path) + " " + image.error + "."; continue; }
                if (program == image.files.end() || !deadpool) { why = Name(path) + " is not the Xbox 360 disc of Deadpool."; continue; }
                if (program->size != kExecutable) { why = Name(path) + " is another version of Deadpool than the one this port is made for."; continue; }
                double drawn = 0;
                bool stop = false;
                const std::string error = disc::Extract(path, image, kGame, "", [&](uint64_t at, uint64_t total, const std::string& file) {
                    const double now = Now();
                    if (now - drawn < 0.1 && at < total) return true;
                    drawn = now;
                    padUpdate(&pad);
                    if ((padGetButtonsDown(&pad) & HidNpadButton_B) || !appletMainLoop()) stop = true;
                    Progress("Installing " + Name(path), at, total, file);
                    return !stop;
                });
                if (error == "stopped") said = "Stopped. Press A to carry on from here.";
                else if (!error.empty()) said = error + ".";
                else
                {
                    Finish("Installed.");
                    if (Ready()) spent = path;
                }
                Again();
                return;
            }
            // Nothing was written: the older place, if the game is there, counts again.
            std::remove(kNote);
            said = why;
        }

        void Finish(const std::string& text)
        {
            std::remove(kNote);
            bad = false;
            said = text;
        }
        // Only from the question after an install that went well, and only the image it was made from.
        void Delete()
        {
            const std::string name = Name(spent);
            bad = std::remove(spent.c_str()) != 0;
            said = bad ? name + " could not be deleted. The game is installed: delete the file from a computer." : name + " was deleted.";
            spent.clear();
            Again();
        }
        void Again() { pasted = {}; Look(kPaste, pasted); }

        void Begin(const std::string& under, const std::string& title = "DEADPOOL")
        {
            const double now = Now();
            clock += std::min(0.1, now - last);
            last = now;
            display.frame.pixels = backdrop.pixels;
            Embers();
            // The badge of the icon (switch2/icon.jpg), small.
            draw.Shape({ { kLeft + 28, 54 }, { kLeft + 56, 70 }, { kLeft + 56, 102 }, { kLeft + 28, 118 }, { kLeft, 102 }, { kLeft, 70 } }, kAccent);
            draw.Text(Font::Title, 27, kLeft + 28, 68.5f, "DP", kWhite, 1, Align::Center);
            draw.Text(Font::Title, 42, kLeft + 76, 46, title, kWhite, 1, Align::Left, 2);
            draw.Text(Font::Body, 23, kLeft + 77, 99, under, kDim);
        }

        // Sparks rising out of the warm corner.
        void Embers()
        {
            for (int i = 0; i < 30; i++)
            {
                auto part = [&](int k) {
                    uint32_t h = uint32_t(i) * 374761393u + uint32_t(k) * 668265263u;
                    h = (h ^ h >> 13) * 1274126177u;
                    return float((h ^ h >> 16) & 0xFFFF) / 65535.0f;
                };
                const float at = float(std::fmod(clock / (7 + part(1) * 9) + part(2), 1.0));
                const float x = kWidth * (0.40f + part(3) * 0.62f) - at * 170 * (part(4) - 0.3f) + std::sin(float(clock) * (0.5f + part(5)) + float(i)) * 15;
                const float y = kHeight + 20 - at * (300 + part(6) * 520);
                const float light = std::sin(at * 3.14159f) * (0.30f + 0.40f * part(7));
                draw.Glow(x, y, 7 + part(8) * 7, { 255, 44, 30 }, light * 0.45f);
                draw.Disc(x, y, 0.7f + part(9) * 1.1f, { 255, 170, 140 }, light);
            }
        }
        void Footer(std::initializer_list<std::pair<const char*, const char*>> hints)
        {
            draw.Rect(kLeft, 976, kRight - kLeft, 1, kFaint);
            float x = kLeft;
            for (const auto& [button, text] : hints)
            {
                if (*button == '#')     // the direction buttons
                {
                    draw.Rect(x + 10, 1003, 11, 31, kText);
                    draw.Rect(x, 1013, 31, 11, kText);
                }
                else
                {
                    draw.Disc(x + 15.5f, 1018, 15.5f, kText);
                    draw.Text(Font::Title, 21, x + 15.5f, 1004.5f, button, kInk, 1, Align::Center);
                }
                x += 42 + draw.Text(Font::Body, 25, x + 42, 1003, text, kText) + 44;
            }
            draw.Text(Font::Body, 21, kRight, 1005, "v" DP_VERSION, kFaint, 1, Align::Right);
            Fade();
            display.Show();
        }

        // The screen before, fading out over this one.
        void Fade()
        {
            if (turn >= 1 || leftBehind.pixels.size() != display.frame.pixels.size()) return;
            turn = std::min(1.0f, turn + 0.1f);
            const uint32_t keep = uint32_t((1 - turn) * 256), take = 256 - keep;
            uint32_t* const now = display.frame.pixels.data();
            const uint32_t* const was = leftBehind.pixels.data();
            for (size_t i = 0; i < display.frame.pixels.size(); i++)
                now[i] = 0xFF000000u | (((now[i] & 0xFF00FF) * take + (was[i] & 0xFF00FF) * keep) >> 8 & 0xFF00FF) |
                         (((now[i] & 0x00FF00) * take + (was[i] & 0x00FF00) * keep) >> 8 & 0x00FF00);
        }

        void Ask()
        {
            struct stat st{};
            char size[32] = "";
            if (stat(spent.c_str(), &st) == 0) std::snprintf(size, sizeof size, " and frees %.1f GB", double(st.st_size) / 1e9);
            Begin("The game is installed.");
            draw.Text(Font::Title, 82, kLeft, 330, "DELETE THE DISC IMAGE?", kWhite, 1, Align::Left, 1);
            draw.Rect(kLeft + 4, 440, 72, 4, kAccent);
            float y = 482;
            for (const std::string& line : Canvas::Wrap(Font::Body, 32, 1300, "The game no longer needs " + Name(spent) + ". Deleting it removes it "
                     "from the SD card for good" + size + ". Keep it if this is your only copy.")) { draw.Text(Font::Body, 32, kLeft, y, line, kText); y += 44; }
            Footer({ { "X", "Delete" }, { "A", "Keep" }, { "+", "Quit" } });
        }

        const Setting& Of(const char* key) const
        {
            for (const Setting& s : Settings()) if (std::strcmp(s.key, key) == 0) return s;
            return Settings().front();
        }

        void DrawHome()
        {
            if (far.pixels.empty()) scenery::Rooftops(far, near, kCardWide, kCardTall);
            for (int i = 0; i < kEntries; i++) lit[i] += ((home == i ? 1.0f : 0.0f) - lit[i]) * 0.2f;
            Begin("Unofficial port for Nintendo Switch 2");

            const float light = lit[kPlay], room = scenery::kDrift - 2;
            const float drift = std::sin(float(clock) * 0.16f) * 0.5f + 0.5f;
            for (int i = 5; i > 0; i--)
                draw.Outline(ui::CutPanel(kLeft, kCardTop, kCardWide, kCardTall, 34, float(i) * 3), 3, kAccent, light * 0.055f * float(6 - i));
            draw.Panel(far, drift * room * 0.35f, near, (1 - drift) * room, int(kLeft), kCardTop, kCardWide, kCardTall, 34, 0.35f + 0.65f * light);
            draw.Outline(ui::CutPanel(kLeft, kCardTop, kCardWide, kCardTall, 34), 1.5f + 1.8f * light, ui::Mix({ 62, 65, 69 }, kAccent, light));
            const float foot = kCardTop + kCardTall;
            draw.Text(Font::Title, 118, kLeft + 44, foot - 232, "PLAY", ui::Mix(kText, { 255, 255, 255 }, light), 0.7f + 0.3f * light, Align::Left, 2);
            draw.Rect(kLeft + 50, foot - 86, 30 + 60 * light, 5, kAccent, 0.4f + 0.6f * light);
            // What it will start with.
            const std::string with = options.Shown(Of("deadpool_frame_rate")) + "     TV " + options.Shown(Of("banjo_renut_display_height_docked")) +
                                     "     " + options.Shown(Of("language"));
            draw.Text(Font::Strong, 28, kLeft + 48, foot - 64, with, kText, 0.7f + 0.3f * light);

            struct Entry { const char *label, *detail; };
            const Entry entries[] = { { "OPTIONS", "Frame rate, language, picture and controls." }, { "HELP AND CREDITS", "If something goes wrong, and who made this." },
                                      { "QUIT", "Back to the Homebrew Menu." } };
            const float top = foot + 26, tall = 104, gap = 24, wide = (kRight - kLeft - 2 * gap) / 3;
            for (int i = 0; i < 3; i++)
            {
                const float on = lit[i + 1], x = kLeft + float(i) * (wide + gap);
                const auto panel = ui::CutPanel(x, top, wide, tall, 18);
                draw.Shape(panel, ui::Mix({ 27, 28, 31 }, kAccent, on), 0.80f + 0.20f * on);
                draw.Outline(panel, 1.5f, ui::Mix({ 56, 59, 63 }, kAccent, on));
                draw.Text(Font::Label, 30, x + 28, top + 18, entries[i].label, kWhite, 1, Align::Left, 1);
                draw.Text(Font::Body, 23, x + 28, top + 59, entries[i].detail, ui::Mix(kDim, { 255, 224, 220 }, on));
            }

            const float y = top + tall + 26, high = 104;
            draw.Shape(ui::CutPanel(kLeft, y, kRight - kLeft, high, 16), { 17, 18, 20 }, 0.82f);
            draw.Rect(kLeft, y, 5, high, bad && !said.empty() ? kBad : kGood);
            const std::string text = !said.empty() ? said : "The game is installed. Everything needed to play is here.";
            draw.Text(Font::Label, 26, kLeft + 32, y + 35, bad && !said.empty() ? "PLEASE LOOK" : "READY TO PLAY", kWhite, 1, Align::Left, 1);
            const float from = kLeft + 372;
            draw.Rect(from - 34, y + 22, 1, high - 44, kFaint);
            const std::vector<std::string> lines = Canvas::Wrap(Font::Body, 26, kRight - from - 40, text);
            for (size_t i = 0; i < lines.size() && i < 2; i++)
                draw.Text(Font::Body, 26, from, y + high / 2 - float(std::min<size_t>(2, lines.size())) * 17 + float(i) * 34, lines[i], kText);
            Footer({ { "A", home == kPlay ? "Play" : home == kQuit ? "Quit" : "Open" }, { "X", "Options" }, { "#", "Choose" }, { "+", "Quit" } });
        }

        // The row an option is on, with a row above each group for its name.
        static int RowOf(size_t which)
        {
            const std::vector<Setting>& all = Settings();
            int row = 0;
            for (size_t i = 0; i <= which; i++)
                if (i == 0 || std::strcmp(all[i].group, all[i - 1].group) != 0) row++;
            return row + int(which);
        }

        void DrawOptions()
        {
            const std::vector<Setting>& all = Settings();
            Begin("Saved as you change them. The game reads them when it starts.", "OPTIONS");
            constexpr float kTop = 172, kRow = 54, kSideAt = 1130, kWide = kSideAt - 32 - kLeft;
            marker += (float(RowOf(setting)) - marker) * 0.35f;
            draw.Shape(ui::CutPanel(kLeft, kTop + marker * kRow, kWide, kRow, 12), kAccent, 0.22f);
            draw.Rect(kLeft, kTop + marker * kRow, 5, kRow, kAccent);
            for (size_t i = 0; i < all.size(); i++)
            {
                const Setting& s = all[i];
                const float y = kTop + float(RowOf(i)) * kRow;
                if (i == 0 || std::strcmp(s.group, all[i - 1].group) != 0)
                {
                    std::string group = s.group;
                    for (char& c : group) if (c >= 'a' && c <= 'z') c = char(c - 32);
                    const float wide = draw.Text(Font::Label, 21, kLeft, y - kRow + 24, group, { 236, 70, 62 }, 1, Align::Left, 2);
                    draw.Rect(kLeft + wide + 18, y - kRow + 38, kWide - wide - 18, 1, kFaint, 0.7f);
                }
                const bool here = i == setting;
                draw.Text(here ? Font::Strong : Font::Body, 30, kLeft + 28, y + 8, s.label, here ? kWhite : kText);
                const float end = kLeft + kWide - 48;
                const float wide = draw.Text(Font::Strong, 29, end, y + 9, Canvas::Fit(Font::Strong, 29, 440, options.Shown(s)), here ? kWhite : kDim, 1, Align::Right);
                if (here)
                    for (int side = -1; side <= 1; side += 2)
                    {
                        const float x = side < 0 ? end - wide - 22 : end + 22, mid = y + kRow / 2;
                        draw.Shape({ { x - float(side) * 5, mid - 9 }, { x + float(side) * 5, mid }, { x - float(side) * 5, mid + 9 } }, kAccent);
                    }
            }
            // What the chosen one does, and its choices.
            const Setting& s = all[setting];
            const float y = kTop + 8, high = 766;
            draw.Shape(ui::CutPanel(kSideAt, y, kRight - kSideAt, high, 24), { 17, 18, 20 }, 0.86f);
            draw.Outline(ui::CutPanel(kSideAt, y, kRight - kSideAt, high, 24), 1.5f, { 52, 55, 59 });
            draw.Text(Font::Label, 38, kSideAt + 42, y + 36, s.label, kWhite);
            draw.Rect(kSideAt + 42, y + 94, 64, 4, kAccent);
            float at = y + 126;
            for (const std::string& line : Canvas::Wrap(Font::Body, 28, kRight - kSideAt - 84, s.help)) { draw.Text(Font::Body, 28, kSideAt + 42, at, line, kText); at += 40; }
            at += 30;
            const int chosen = options.Chosen(s);
            for (size_t i = 0; i < s.choices.size(); i++, at += 52)
            {
                const bool on = int(i) == chosen;
                draw.Ring(kSideAt + 55, at + 20, 12, 2.3f, on ? kAccent : kFaint);
                if (on) draw.Disc(kSideAt + 55, at + 20, 6, kAccent);
                draw.Text(on ? Font::Strong : Font::Body, 28, kSideAt + 86, at + 2, s.choices[i].label, on ? kWhite : kDim);
            }
            if (!said.empty())
                for (const std::string& line : Canvas::Wrap(Font::Body, 26, kRight - kSideAt - 84, said)) { draw.Text(Font::Body, 26, kSideAt + 42, at + 16, line, kBad); at += 36; }
            Footer({ { "A", "Change" }, { "#", "Choose and change" }, { "B", "Back" }, { "+", "Quit" } });
        }

        void DrawHelp()
        {
            Begin("Version " DP_VERSION, "HELP AND CREDITS");
            float y = 178;
            auto heading = [&](const char* text) {
                const float wide = draw.Text(Font::Label, 21, kLeft, y, text, { 236, 70, 62 }, 1, Align::Left, 2);
                draw.Rect(kLeft + wide + 18, y + 14, kRight - kLeft - wide - 18, 1, kFaint, 0.7f);
                y += 44;
            };
            auto item = [&](const char* what, const char* text) {
                draw.Text(Font::Body, 27, kLeft, y, what, kDim);
                for (const std::string& line : Canvas::Wrap(Font::Body, 27, kRight - kLeft - 430, text)) { draw.Text(Font::Body, 27, kLeft + 430, y, line, kWhite); y += 37; }
                y += 9;
            };
            heading("IF SOMETHING GOES WRONG");
            item("Too slow on the TV", "Set Resolution on the TV to 720p, or Frame rate to 30 fps.");
            item("Short stops the first time", "The port prepares each effect the first time it is seen. They go away as you play.");
            item("Settings to start over", "Delete deadpool.toml in switch/deadpool-nx-sw2 on the SD card. Your saves are not in it.");
            item("Report a problem", "github.com/Hope-Goblin/DeadpoolNx2");
            y += 18;
            heading("CREDITS");
            item("This Switch 2 port", "HopeGoblin");
            item("The Deadpool port it is built on", "BanhMi93P");
            item("Switch 2 layer", "brendongl (blur-nx) and RAM-1EL (murasama)");
            item("Switch 2 homebrew tools", "ouncebrew, and devkitPro");
            item("Renderer and recompiler", "ChanseyIsTheBest, masterspike52 (reNut), Tom Clay (ReXGlue), the Xenia team, StevensND, hedge-dev");
            item("The game", "High Moon Studios and Activision. This is an unofficial fan project, and has none of the game's files.");
            Footer({ { "B", "Back" }, { "+", "Quit" } });
        }

        // The last picture before the program: the screen is black while it starts.
        void Starting()
        {
            Begin("Unofficial port for Nintendo Switch 2");
            draw.Text(Font::Body, 30, kWidth / 2, 452, "Starting", kDim, 1, Align::Center);
            draw.Text(Font::Title, 92, kWidth / 2, 486, "DEADPOOL", kWhite, 1, Align::Center, 2);
            draw.Rect(kWidth / 2 - 60, 616, 120, 4, kAccent);
            display.Show();
        }

        void Show()
        {
            if (!spent.empty()) { Ask(); return; }
            if (Menu())
            {
                if (screen == Screen::Options) DrawOptions();
                else if (screen == Screen::Help) DrawHelp();
                else DrawHome();
                return;
            }
            Begin("Unofficial port for Nintendo Switch 2");
            const bool any = Any();
            const std::string wrong = Wrong();
            const std::string title = !wrong.empty() ? "NOT READY YET" : any ? "YOUR GAME WAS FOUND" : "PASTE YOUR GAME";
            std::string text = !wrong.empty() ? wrong :
                any ? (pasted.unpacked.empty() ? "Press A to install " + Name(pasted.images[0]) + ". It takes some minutes, and only happens once." :
                       std::string("Press A to install the game's files. It only happens once.")) :
                "Put the disc image (.iso) of your Xbox 360 copy of Deadpool, or the folder with its files, into the folder deadpool-game "
                "of the SD card. Then start this again.";
            draw.Text(Font::Title, 82, kLeft, 330, title, kWhite, 1, Align::Left, 1);
            draw.Rect(kLeft + 4, 440, 72, 4, kAccent);
            float y = 482;
            for (const std::string& line : Canvas::Wrap(Font::Body, 32, 1300, text)) { draw.Text(Font::Body, 32, kLeft, y, line, kText); y += 44; }
            if (!said.empty() && said != wrong)
            {
                y += 30;
                for (const std::string& line : Canvas::Wrap(Font::Body, 28, 1300, said)) { draw.Text(Font::Body, 28, kLeft, y, line, bad ? kBad : kGood); y += 40; }
            }
            if (wrong.empty() && any) Footer({ { "A", "Install" }, { "+", "Quit" } });
            else Footer({ { "+", "Quit" } });
        }

        void Progress(const std::string& what, uint64_t at, uint64_t total, const std::string& file)
        {
            Begin("Keep the console awake until it is done.");
            draw.Text(Font::Label, 40, kLeft, 390, Canvas::Fit(Font::Label, 40, kRight - kLeft, what), kWhite);
            const float part = total ? float(double(at) / double(total)) : 0;
            draw.Rect(kLeft, 480, kRight - kLeft, 14, { 40, 42, 46 });
            draw.Rect(kLeft, 480, (kRight - kLeft) * part, 14, kAccent);
            if (total)
            {
                char line[96];
                std::snprintf(line, sizeof line, "%.1f of %.1f GB", double(at) / 1e9, double(total) / 1e9);
                draw.Text(Font::Body, 27, kLeft, 516, line, kText);
                std::snprintf(line, sizeof line, "%d%%", int(part * 100));
                draw.Text(Font::Title, 34, kRight, 511, line, kWhite, 1, Align::Right);
            }
            draw.Text(Font::Body, 23, kLeft, 562, Canvas::Fit(Font::Body, 23, kRight - kLeft, file), kDim);
            Footer({ { "B", "Stop" } });
        }
    };
}

int main()
{
    mkdir(kPaste, 0777);    // there to paste into, from the first start
    Display display;
    if (!display.Open()) return 1;
    padConfigureInput(8, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeAny(&pad);
    Installer(pad, display).Run();
    display.Close();
    return 0;
}
