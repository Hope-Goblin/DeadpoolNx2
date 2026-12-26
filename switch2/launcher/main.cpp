// The Homebrew Menu's entry for Deadpool, sdmc:/switch/deadpool-nx-sw2/deadpool-nx-sw2.nro. With the game in its place
// it starts the program (deadpool-sw2.nro, beside it) at once, and shows nothing of its own. Without, it installs
// what the player pasted into sdmc:/deadpool-game: the disc's image is copied out, unpacked files are moved.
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
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#ifndef DP_VERSION
#define DP_VERSION "0"
#endif

namespace
{
    constexpr const char* kPaste = "sdmc:/deadpool-game";
    constexpr const char* kFolder = "sdmc:/switch/deadpool-nx-sw2";
    constexpr const char* kProgram = "sdmc:/switch/deadpool-nx-sw2/deadpool-sw2.nro";
    constexpr const char* kGame = "sdmc:/switch/deadpool-nx-sw2/game";
    constexpr const char* kOldGame = "sdmc:/switch/deadpool-nx/game";      // where the program looks too
    constexpr const char* kNote = "sdmc:/switch/deadpool-nx-sw2/installing.txt";    // there while kGame is not whole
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
                if (down & (HidNpadButton_Plus | HidNpadButton_B)) return;
                if (down & HidNpadButton_A)
                {
                    if (const std::string wrong = Wrong(); !wrong.empty()) { bad = true; said = wrong; }
                    else if (Ready()) { if (Start()) return; }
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

        void Begin(const char* under)
        {
            display.frame.pixels = backdrop.pixels;
            // The badge of the icon (switch2/icon.jpg), small.
            draw.Shape({ { kLeft + 28, 54 }, { kLeft + 56, 70 }, { kLeft + 56, 102 }, { kLeft + 28, 118 }, { kLeft, 102 }, { kLeft, 70 } }, kAccent);
            draw.Text(Font::Title, 27, kLeft + 28, 68.5f, "DP", kWhite, 1, Align::Center);
            draw.Text(Font::Title, 42, kLeft + 76, 46, "DEADPOOL", kWhite, 1, Align::Left, 2);
            draw.Text(Font::Body, 23, kLeft + 77, 99, under, kDim);
        }
        void Footer(std::initializer_list<std::pair<const char*, const char*>> hints)
        {
            draw.Rect(kLeft, 976, kRight - kLeft, 1, kFaint);
            float x = kLeft;
            for (const auto& [button, text] : hints)
            {
                draw.Disc(x + 15.5f, 1018, 15.5f, kText);
                draw.Text(Font::Title, 21, x + 15.5f, 1004.5f, button, kInk, 1, Align::Center);
                x += 42 + draw.Text(Font::Body, 25, x + 42, 1003, text, kText) + 44;
            }
            draw.Text(Font::Body, 21, kRight, 1005, "v" DP_VERSION, kFaint, 1, Align::Right);
            display.Show();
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

        void Show()
        {
            if (!spent.empty()) { Ask(); return; }
            Begin("Unofficial port for Nintendo Switch 2");
            const bool ready = Ready(), any = Any();
            const std::string wrong = Wrong();
            const std::string title = !wrong.empty() ? "NOT READY YET" : ready ? "READY TO PLAY" : any ? "YOUR GAME WAS FOUND" : "PASTE YOUR GAME";
            std::string text = !wrong.empty() ? wrong : ready ? "Press A to play. From now on the game starts by itself." :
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
            if (wrong.empty() && ready) Footer({ { "A", "Play" }, { "+", "Quit" } });
            else if (wrong.empty() && any) Footer({ { "A", "Install" }, { "+", "Quit" } });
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
    if (Ready() && Installer::Wrong().empty() && Installer::Start()) return 0;
    Display display;
    if (!display.Open()) return 1;
    padConfigureInput(8, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeAny(&pad);
    Installer(pad, display).Run();
    display.Close();
    return 0;
}
