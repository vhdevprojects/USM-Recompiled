#include "platform.h"

#include "files.h"

#include <SDL3/SDL.h>

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

namespace {

using namespace files;

std::string home()
{
    const char *h = std::getenv("HOME");
    return (h != nullptr ? std::string{h} : std::string{}) + "/";
}

std::string plain(std::string p)
{
    while (p.size() > 1 && p.back() == '/') {
        p.pop_back();
    }
    return p;
}

// The words for execve. Everything is made before fork(), afterwards only simple calls are allowed.
struct call {
    std::vector<std::string> words;
    std::vector<char *> list;
    explicit call(std::vector<std::string> w) : words(std::move(w))
    {
        for (auto &one : this->words) {
            this->list.push_back(one.data());
        }
        this->list.push_back(nullptr);
    }
};

std::vector<std::string> variables_with(const std::map<std::string, std::string> &more)
{
    std::map<std::string, std::string> all;
    for (char **e = environ; *e != nullptr; ++e) {
        const std::string one = *e;
        const auto equal = one.find('=');
        all[one.substr(0, equal)] = equal == std::string::npos ? "" : one.substr(equal + 1);
    }
    for (const auto &[name, value] : more) {
        all[name] = value;
    }
    std::vector<std::string> out;
    for (const auto &[name, value] : all) {
        out.push_back(name + "=" + value);
    }
    return out;
}

// -1 = failed. An error of the child comes back through a pipe that closes itself when the program starts
pid_t run(call &words, call &variables, const std::string &folder, int output, bool background, std::string &error)
{
    int pipe_[2];
    if (pipe2(pipe_, O_CLOEXEC) != 0) {
        error = std::strerror(errno);
        return -1;
    }
    // copied from a Windows PC or over the network the right to run is often lost
    if (access(words.list[0], X_OK) != 0) {
        chmod(words.list[0], 0755);
    }
    const pid_t parent = getpid();
    const pid_t id = fork();
    if (id == 0) {
        if (background) {
            setpgid(0, 0);
            setpriority(PRIO_PROCESS, 0, 19);
            prctl(PR_SET_PDEATHSIG, SIGKILL);
            if (getppid() != parent) {
                _exit(127);
            }
        } else {
            setsid();
        }
        if (output >= 0) {
            dup2(output, 1);
            dup2(output, 2);
        }
        if (chdir(folder.c_str()) == 0) {
            execve(words.list[0], words.list.data(), variables.list.data());
        }
        const int code = errno;
        [[maybe_unused]] const auto n = write(pipe_[1], &code, sizeof(code));
        _exit(127);
    }
    close(pipe_[1]);
    int code = id < 0 ? errno : 0;
    if (id > 0 && read(pipe_[0], &code, sizeof(code)) == static_cast<ssize_t>(sizeof(code))) {
        waitpid(id, nullptr, 0);
    } else if (id > 0) {
        code = 0;
    }
    close(pipe_[0]);
    if (code != 0) {
        error = std::strerror(code);
        return -1;
    }
    return id;
}

}  // namespace

namespace platform {

// The fonts lie next to the launcher in fonts/
bool draw_glyph(bool condensed, int pixels, uint32_t letter, glyph &out)
{
    struct font {
        std::string data;
        stbtt_fontinfo info{};
        bool good = false;
    };
    static font s_fonts[2];
    auto &f = s_fonts[condensed ? 1 : 0];
    if (f.data.empty()) {
        const char *base = SDL_GetBasePath();
        read((base != nullptr ? std::string{base} : std::string{}) + "fonts/" + (condensed ? "BarlowCondensed-Bold.ttf" : "Barlow-Bold.ttf"), f.data);
        const auto *bytes = reinterpret_cast<const unsigned char *>(f.data.data());
        f.good = f.data.size() > 100 && stbtt_InitFont(&f.info, bytes, 0) != 0;
        if (f.data.empty()) {
            f.data = " ";
        }
    }
    if (!f.good) {
        return false;
    }
    const float scale = stbtt_ScaleForMappingEmToPixels(&f.info, static_cast<float>(pixels));
    int advance = 0;
    int bearing = 0;
    const int index = stbtt_FindGlyphIndex(&f.info, static_cast<int>(letter));
    stbtt_GetGlyphHMetrics(&f.info, index, &advance, &bearing);
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    stbtt_GetGlyphBitmapBox(&f.info, index, scale, scale, &x0, &y0, &x1, &y1);
    out.advance = static_cast<float>(advance) * scale;
    out.left = x0;
    out.top = -y0;
    out.width = x1 - x0;
    out.height = y1 - y0;
    out.alpha.assign(static_cast<size_t>(out.width) * static_cast<size_t>(out.height), 0);
    if (!out.alpha.empty()) {
        stbtt_MakeGlyphBitmap(&f.info, out.alpha.data(), out.width, out.height, out.width, scale, scale, index);
    }
    return true;
}

bool is_from_before(const std::string &, const std::string &) { return false; }  // a second name changes the only time that would tell

bool is_link(const std::string &folder)
{
    std::error_code e;
    return fs::is_symlink(path(plain(folder)), e);
}

bool unlink_folder(const std::string &link, std::string &error)
{
    std::error_code e;
    if (is_link(link)) {
        fs::remove(path(plain(link)), e);  // only the link itself
    }
    error = e ? e.message() : error;
    return !e;
}

bool link_folder(const std::string &target, const std::string &link, std::string &error)
{
    std::error_code e;
    if (!unlink_folder(link, error)) {
        return false;
    }
    fs::create_directory_symlink(fs::absolute(path(plain(target))), path(plain(link)), e);
    error = e ? e.message() : error;
    return !e;
}

// The original only runs through Wine or Proton, its savegames lie in the Documents of that
std::string original_saves()
{
    const std::string inside = "/Documents/Activision/Ultimate Spider-Man/Save/";
    const char *user = std::getenv("USER");
    for (const auto &folder : {home() + ".wine/drive_c/users/" + (user != nullptr ? user : "") + inside, home() + inside.substr(1)}) {
        if (exists(folder)) {
            return folder;
        }
    }
    return home() + inside.substr(1);
}

std::vector<std::string> usual_places()
{
    const auto wine = home() + ".wine/drive_c/";
    std::vector<std::string> out{wine + "Program Files (x86)/Activision/Ultimate Spider-Man/", wine + "Program Files (x86)/Activision/", home() + "Games/", home()};
    // Memory cards and other drives, for example on the Steam Deck
    for (const std::string base : {"/run/media/", "/media/", "/mnt/"}) {
        std::error_code e;
        for (fs::directory_iterator it(path(base), fs::directory_options::skip_permission_denied, e), end; !e && it != end; it.increment(e)) {
            out.push_back(text_of(it->path()) + "/");
        }
    }
    return out;
}

std::string original_settings() { return {}; }  // the original keeps them in the registry, there is none here
bool game_can_read(const std::string &) { return true; }

int game_language() { return -1; }

// Written only when something changed: the folder was moved, or it is the first time
void make_starters(const std::string &folder, const std::string &program)
{
    const char *data = std::getenv("XDG_DATA_HOME");
    const auto menu = (data != nullptr && data[0] == '/' ? std::string{data} : home() + ".local/share") + "/applications/";
    const auto quoted = [](const std::string &text) {
        std::string out = "\"";
        for (const char c : text) {
            out += c == '"' || c == '`' || c == '$' || c == '\\' ? std::string{"\\\\"} + c : c == '%' ? std::string{"%%"} : std::string{c};
        }
        return out + "\"";
    };
    const auto starter = [&](const std::string &name, const std::string &file, const std::string &icon, const std::string &id) {
        std::error_code e;
        if (!exists(file) || !exists(folder + icon)) {
            return;
        }
        const auto text = "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=" + quoted(file) + "\nPath=" + plain(folder) + "\nIcon=" + folder + icon +
                          "\nTerminal=false\nCategories=Game;\nStartupWMClass=" + id + "\n";
        fs::create_directories(path(menu), e);
        for (const auto &place : {folder + name + ".desktop", menu + id + ".desktop"}) {
            std::string old;
            if (files::read(place, old) && old == text) {
                continue;
            }
            if (files::write(place, text)) {
                fs::permissions(path(place), fs::perms::owner_exec, fs::perm_options::add, e);
            }
        }
    };
    // Names from before 30 Dec 2026: Remastered is the mod, not the game
    for (const auto &old : {folder + "Ultimate Spider-Man Remastered.desktop", menu + "usm.remastered.launcher.desktop"}) {
        std::string text;
        if (files::read(old, text) && text.find("\nPath=" + plain(folder) + "\n") != std::string::npos) {
            std::error_code e;
            fs::remove(path(old), e);
        }
    }
    starter("Ultimate Spider-Man", program, "engine/src/icon/game.png", "usm");
    starter("Ultimate Spider-Man Launcher", folder + "usm-launcher", "engine/src/icon/launcher.png", "usm.recompiled.launcher");
}

bool game_is_running()
{
    std::error_code e;
    for (fs::directory_iterator it("/proc", fs::directory_options::skip_permission_denied, e), end; !e && it != end; it.increment(e)) {
        const auto name = text_of(it->path().filename());
        if (name.empty() || name[0] < '0' || name[0] > '9') {
            continue;
        }
        std::error_code f;
        const auto exe = text_of(fs::read_symlink(it->path() / "exe", f).filename());
        if (!f && exe == "Ultimate Spider-Man") {
            return true;
        }
    }
    return false;
}

bool start_game(const std::string &program, const std::vector<std::string> &arguments, const std::string &wish, std::string &error)
{
    auto list = arguments;
    list.insert(list.begin(), program);
    call words{list};
    call variables{variables_with(wish.empty() ? std::map<std::string, std::string>{} : std::map<std::string, std::string>{{"USM_START", wish}})};
    return run(words, variables, program.substr(0, program.rfind('/') + 1), -1, false, error) > 0;
}

struct process::inner {
    pid_t id = -1;
    bool over = false;
    int code = 0;
    ~inner()
    {
        if (this->id > 0 && !this->over) {
            kill(-this->id, SIGKILL);
            waitpid(this->id, nullptr, 0);
        }
    }
};

process::process() = default;
process::~process() = default;

bool process::start(const std::vector<std::string> &words, const std::string &folder, const std::map<std::string, std::string> &variables, const std::string &output, std::string &error)
{
    this->m_inner = std::make_unique<inner>();
    const int file = open(output.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (file < 0) {
        error = std::strerror(errno);
        return false;
    }
    call list{words};
    call all{variables_with(variables)};
    this->m_inner->id = run(list, all, folder, file, true, error);
    close(file);
    return this->m_inner->id > 0;
}

bool process::finished(int &code)
{
    auto &in = *this->m_inner;
    int status = 0;
    if (!in.over && waitpid(in.id, &status, WNOHANG) == in.id) {
        in.over = true;
        in.code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    }
    code = in.code;
    return in.over;
}


double free_memory_mb()
{
    std::ifstream file("/proc/meminfo");
    std::string name;
    double value = 0;
    std::string unit;
    while (file >> name >> value >> unit) {
        if (name == "MemAvailable:") {
            return value / 1000;
        }
    }
    return 4000;
}

void keep_awake(bool) {}  // main.cpp switches the screen saver off, on Linux that also keeps the system awake

}  // namespace platform
