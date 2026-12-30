// Radiata Stories Recomp for Linux: one program that prepares the game from the player's own ISO and plays it.
//   radiata-stories --prepare --game=ISO    builds into the data folder, printing "progress N text"
//   radiata-stories                         plays the built game
// The same steps as the Windows setup (kit/setup/setup.c), with the g++ installed on this computer.
// Data folder: RECOMPLAUNCHER_DATA, or ~/.local/share/radiata-stories-recomp.
// Exit codes: 0 done, 1 failed, 2 no game or not the right one.
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef KIT_VERSION
#define KIT_VERSION "0.1"
#endif

namespace fs = std::filesystem;

namespace
{
constexpr int kUnitFiles = 24; // generated files per compile unit

struct Failure
{
    int code;
    std::string text;
};
[[noreturn]] void fail(const std::string &text, int code = 1) { throw Failure{code, text}; }

void progress(double at, const std::string &text)
{
    std::printf("progress %.3f %s\n", at, text.c_str());
    std::fflush(stdout);
}

std::string readText(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    if (f)
        s << f.rdbuf();
    return s.str();
}

void writeText(const fs::path &p, const std::string &s)
{
    std::ofstream f(p, std::ios::binary);
    f << s;
    f.close();
    if (!f)
        fail("Could not write " + p.string());
}

pid_t spawn(const std::vector<std::string> &args, const fs::path &cwd, const fs::path &log)
{
    const pid_t pid = fork();
    if (pid < 0)
        fail("Could not start " + args[0]);
    if (pid == 0)
    {
        prctl(PR_SET_PDEATHSIG, SIGKILL); // a cancelled preparation must not leave compilers running
        if (!cwd.empty() && chdir(cwd.c_str()) != 0)
            _exit(127);
        if (!log.empty())
        {
            const int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd >= 0)
            {
                dup2(fd, 1);
                dup2(fd, 2);
                close(fd);
            }
        }
        std::vector<char *> argv;
        for (const std::string &a : args)
            argv.push_back(const_cast<char *>(a.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        std::perror(argv[0]);
        _exit(127);
    }
    return pid;
}

int exitCode(int status) { return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status); }

void showTail(const fs::path &log)
{
    const std::string t = readText(log);
    std::fputs(t.substr(t.size() > 6000 ? t.size() - 6000 : 0).c_str(), stderr);
}

void run(const std::vector<std::string> &args, const fs::path &cwd, const fs::path &log)
{
    const pid_t pid = spawn(args, cwd, log);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
    {
    }
    if (exitCode(status) != 0)
    {
        showTail(log);
        fail(args[0] + " failed (log: " + log.string() + ")");
    }
}

// Is it the USA disc? (its executable is in the root of the ISO9660 file system)
bool usaDisc(const fs::path &path)
{
    std::ifstream f(path, std::ios::binary);
    unsigned char pvd[2048] = {};
    f.seekg(16 * 2048);
    if (!f.read(reinterpret_cast<char *>(pvd), sizeof pvd) || std::memcmp(pvd + 1, "CD001", 5) != 0)
        return false;
    const uint64_t lba = pvd[158] | pvd[159] << 8 | pvd[160] << 16 | uint32_t(pvd[161]) << 24;
    std::string dir(65536, '\0');
    f.seekg(static_cast<std::streamoff>(lba * 2048));
    f.read(dir.data(), static_cast<std::streamsize>(dir.size()));
    dir.resize(static_cast<size_t>(f.gcount()));
    return dir.find("SLUS_212.62") != std::string::npos;
}

std::string tomlString(const std::string &s)
{
    std::string out = "\"";
    for (const char c : s)
    {
        if (c == '\\' || c == '"')
            out += '\\';
        out += c;
    }
    return out + '"';
}

std::string storedDisc(const fs::path &settings)
{
    std::istringstream in(readText(settings));
    std::string line, value;
    while (std::getline(in, line))
    {
        if (line.rfind("disc_image = \"", 0) != 0)
            continue;
        value.clear();
        for (size_t i = 14; i < line.size() && line[i] != '"'; ++i)
        {
            if (line[i] == '\\' && i + 1 < line.size())
                ++i;
            value += line[i];
        }
    }
    return value;
}

// Replaces boot_elf and disc_image in the settings and keeps every other line as it was.
void setBoot(const fs::path &settings, const fs::path &disc)
{
    std::istringstream in(readText(settings));
    std::string line, out;
    while (std::getline(in, line))
        if (line.rfind("boot_elf", 0) != 0 && line.rfind("disc_image", 0) != 0)
            out += line + "\n";
    out += "boot_elf = \"SLUS_212.62\"\ndisc_image = " + tomlString(disc.string()) + "\n";
    writeText(settings, out);
}

// The compiler must be at least as new as the one that built the runtime libraries.
std::string findCompiler()
{
    const char *picked = std::getenv("CXX");
    const std::string needed = "Install g++ " + std::to_string(__GNUC__) +
                               " or newer (Debian/Ubuntu: sudo apt install g++; Fedora: sudo dnf install gcc-c++; "
                               "Arch: sudo pacman -S gcc), or set CXX.";
    std::vector<std::string> names;
    if (picked && *picked)
        names = {picked};
    else
    {
        names = {"g++"};
        for (int v = 20; v >= __GNUC__; --v)
            names.push_back("g++-" + std::to_string(v));
    }
    for (const std::string &name : names)
    {
        int pipes[2];
        if (pipe(pipes) != 0)
            break;
        const pid_t pid = fork();
        if (pid == 0)
        {
            dup2(pipes[1], 1);
            close(pipes[0]);
            close(pipes[1]);
            execlp(name.c_str(), name.c_str(), "-dumpversion", static_cast<char *>(nullptr));
            _exit(127);
        }
        close(pipes[1]);
        char text[32] = {};
        const ssize_t n = read(pipes[0], text, sizeof text - 1);
        close(pipes[0]);
        int status = 0;
        waitpid(pid, &status, 0);
        if (n > 0 && exitCode(status) == 0 && std::atoi(text) >= __GNUC__)
            return name;
    }
    fail("No usable C++ compiler. " + needed);
}

std::vector<fs::path> filesIn(const fs::path &dir, const std::string &extension)
{
    std::vector<fs::path> out;
    for (const auto &e : fs::directory_iterator(dir))
        if (e.is_regular_file() && e.path().extension() == extension)
            out.push_back(e.path());
    std::sort(out.begin(), out.end());
    return out;
}

void copyFiles(const fs::path &from, const std::string &extension, const fs::path &to)
{
    for (const fs::path &p : filesIn(from, extension))
        fs::copy_file(p, to / p.filename(), fs::copy_options::overwrite_existing);
}

void generate(const fs::path &kit, const fs::path &build, const fs::path &logs, const fs::path &iso)
{
    const std::string prep = (kit / "tools/radiata_prepare").string();
    const std::string recomp = (kit / "tools/ps2_recomp").string();
    const fs::path work = build / "work", runner = build / "runner";
    fs::remove_all(work);
    fs::remove_all(runner);
    fs::create_directories(work);
    fs::create_directories(runner);
    progress(0.08, "Reading the disc");
    run({prep, "extract", iso.string(), work.string(), (kit / "data").string()}, build, logs / "3-prepare.log");
    const char *parts[] = {"main", "w2", "w3", "w4", "w5", "w6"};
    for (int i = 0; i < 6; ++i)
    {
        progress(0.1 + 0.03 * i, std::string("Recompiling to C++ (") + parts[i] + ")");
        run({recomp, "config.toml"}, work / parts[i], logs / (std::string("3-recompile-") + parts[i] + ".log"));
    }
    copyFiles(work / "main/output", ".cpp", runner);
    copyFiles(work / "main/output", ".h", runner);
    run({prep, "overlays", work.string(), runner.string()}, build, logs / "3-overlays.log");
    run({prep, "hooks", runner.string(), (kit / "data/waits.txt").string()}, build, logs / "3-hooks.log");
    copyFiles(kit / "profile", ".cpp", runner);
    copyFiles(kit / "profile", ".h", runner);
}

struct Unit
{
    fs::path source, object, stamp;
    std::string hash;
    bool table;
};

std::vector<std::string> flags(const fs::path &kit, const fs::path &runner)
{
    std::vector<std::string> out = {"-O2", "-w", "-std=gnu++20", "-msse4.1", "-DNDEBUG", "-DPLATFORM_DESKTOP",
                                    "-DGRAPHICS_API_OPENGL_33", "-DPS2X_ENABLE_IOP_RPC_TRACE=1", "-DPS2_RUNTIME_LOGS=1",
                                    "-I" + runner.string()};
    for (const char *dir : {"runtime", "kernel", "raylib", "glfw", "iop"})
        out.push_back("-I" + (kit / "include" / dir).string());
    return out;
}

// The generated files, kUnitFiles at a time in one unit; the function table alone.
std::vector<Unit> makeUnits(const fs::path &build)
{
    const fs::path runner = build / "runner", units = build / "units", obj = build / "obj";
    fs::remove_all(units);
    fs::create_directories(units);
    fs::create_directories(obj);
    const std::vector<fs::path> generated = filesIn(runner, ".cpp");
    if (generated.size() < 1000)
        fail("Only " + std::to_string(generated.size()) + " generated files");
    size_t headers = 0;
    for (const fs::path &h : filesIn(runner, ".h"))
        headers = headers * 31 + std::hash<std::string>{}(readText(h));
    std::vector<Unit> out;
    std::vector<std::vector<fs::path>> groups;
    std::vector<fs::path> group, table;
    for (const fs::path &p : generated)
    {
        if (p.filename() == "register_functions.cpp")
            table = {p};
        else
        {
            group.push_back(p);
            if (group.size() == kUnitFiles)
            {
                groups.push_back(group);
                group.clear();
            }
        }
    }
    if (!group.empty())
        groups.push_back(group);
    if (!table.empty())
        groups.push_back(table);
    int number = 0;
    for (const auto &files : groups)
    {
        const bool isTable = files.front().filename() == "register_functions.cpp";
        char name[32];
        std::snprintf(name, sizeof name, "unit_%04d", number++);
        const std::string stem = isTable ? "unit_table" : name;
        std::string text;
        size_t hash = headers;
        for (const fs::path &p : files)
        {
            text += "#include \"" + p.string() + "\"\n";
            hash = hash * 31 + std::hash<std::string>{}(readText(p));
        }
        Unit u{units / (stem + ".cpp"), obj / (stem + ".o"), obj / (stem + ".hash"), std::to_string(hash), isTable};
        writeText(u.source, text);
        out.push_back(u);
    }
    return out;
}

int compileJobs()
{
    const long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    const long long memory = static_cast<long long>(sysconf(_SC_PHYS_PAGES)) * sysconf(_SC_PAGE_SIZE);
    const long byMemory = static_cast<long>(memory / (1536ll << 20));
    return static_cast<int>(std::clamp(std::min(cpus, byMemory), 1l, 32l));
}

void compile(const std::string &cxx, const std::vector<std::string> &base, const std::vector<Unit> &units,
             const fs::path &build, const fs::path &logs)
{
    std::vector<const Unit *> todo;
    for (const Unit &u : units)
        if (!fs::exists(u.object) || readText(u.stamp) != u.hash)
        {
            fs::remove(u.stamp);
            todo.push_back(&u);
        }
    const int jobs = compileJobs();
    std::printf("%zu units (%zu kept from before), %d in parallel\n", units.size(), units.size() - todo.size(), jobs);
    std::map<pid_t, const Unit *> live;
    size_t next = 0, done = 0;
    while (done < todo.size())
    {
        while (static_cast<int>(live.size()) < jobs && next < todo.size())
        {
            const Unit *u = todo[next++];
            std::vector<std::string> args = {cxx};
            args.insert(args.end(), base.begin(), base.end());
            // GCC spends minutes optimizing the function table, which runs once at startup
            if (u->table)
                args.push_back("-O0");
            args.insert(args.end(), {"-c", u->source.string(), "-o", u->object.string()});
            fs::path log = u->object;
            log.replace_extension(".log");
            live[spawn(args, build, log)] = u;
        }
        int status = 0;
        const pid_t pid = waitpid(-1, &status, 0);
        const auto it = live.find(pid);
        if (it == live.end())
            continue;
        const Unit *u = it->second;
        live.erase(it);
        ++done;
        if (exitCode(status) != 0)
        {
            fs::path log = u->object;
            log.replace_extension(".log");
            fs::copy_file(log, logs / "4-compile.log", fs::copy_options::overwrite_existing);
            showTail(log);
            for (const auto &[other, unused] : live)
                kill(other, SIGKILL);
            fail("Compiling failed (log: " + (logs / "4-compile.log").string() + ")");
        }
        writeText(u->stamp, u->hash);
        progress(0.35 + 0.6 * done / todo.size(), "Compiling native code (" + std::to_string(done) + "/" + std::to_string(todo.size()) + ")");
    }
}

// lib/order.txt: one library (or object, or linker option) per line, in link order.
void link(const std::string &cxx, const std::vector<Unit> &units, const fs::path &build, const fs::path &logs)
{
    const fs::path lib = build / "lib";
    std::string response;
    for (const Unit &u : units)
        response += "\"" + u.object.string() + "\"\n";
    std::istringstream order(readText(lib / "order.txt"));
    std::string line;
    while (std::getline(order, line))
        if (!line.empty())
            response += line[0] == '-' ? line + "\n" : "\"" + (lib / line).string() + "\"\n";
    writeText(build / "link.rsp", response);
    run({cxx, "-s", "@link.rsp", "-o", "radiata"}, build, logs / "5-link.log");
}

fs::path dataFolder()
{
    if (const char *p = std::getenv("RECOMPLAUNCHER_DATA"); p && *p)
        return fs::absolute(p);
    if (const char *p = std::getenv("XDG_DATA_HOME"); p && *p)
        return fs::path(p) / "radiata-stories-recomp";
    const char *home = std::getenv("HOME");
    return fs::path(home ? home : ".") / ".local/share/radiata-stories-recomp";
}

void prepare(const fs::path &kit, const fs::path &data, fs::path iso)
{
    const fs::path game = data / "game", build = game / "_build", logs = game / "logs";
    const fs::path stamp = data / "prepared-version", settings = game / "settings.toml";
    fs::create_directories(game);
    const int lock = open((data / "prepare.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) != 0)
        fail("Another preparation is running: wait for it to finish.");
    if (iso.empty())
        iso = storedDisc(settings);
    if (iso.empty())
        fail("wrong-input game Choose your USA ISO of Radiata Stories (--game=PATH).", 2);
    iso = fs::absolute(iso);
    progress(0.02, "Checking the game copy");
    if (!usaDisc(iso))
        fail("wrong-input game Not the USA ISO of Radiata Stories (SLUS-21262): " + iso.string(), 2);
    if (readText(stamp) == KIT_VERSION && fs::exists(game / "radiata"))
    {
        setBoot(settings, iso);
        progress(1.0, "Already built");
        return;
    }
    fs::remove(stamp);
    for (const char *needed : {"tools/radiata_prepare", "tools/ps2_recomp", "data/main.csv", "lib.tar.gz"})
        if (!fs::exists(kit / needed))
            fail("kit/" + std::string(needed) + " is missing.");
    if (fs::space(game).available < (8ull << 30))
        fail("At least 8 GB free are needed in " + game.string());
    const std::string cxx = findCompiler();
    std::printf("C++ compiler: %s\n", cxx.c_str());
    fs::create_directories(build / "lib");
    fs::create_directories(logs);
    run({"tar", "-xzf", (kit / "lib.tar.gz").string(), "-C", (build / "lib").string()}, build, logs / "2-unpack.log");
    generate(kit, build, logs, iso);
    progress(0.35, "Compiling native code");
    const std::vector<Unit> units = makeUnits(build);
    compile(cxx, flags(kit, build / "runner"), units, build, logs);
    progress(0.96, "Linking");
    link(cxx, units, build, logs);

    fs::copy_file(build / "radiata", game / "radiata.new", fs::copy_options::overwrite_existing);
    fs::rename(game / "radiata.new", game / "radiata");
    fs::copy_file(build / "work/SLUS_212.62", game / "SLUS_212.62", fs::copy_options::overwrite_existing);
    if (!fs::exists(settings)) // the player's settings are only written the first time
        fs::copy_file(kit / "defaults/settings.toml", settings);
    setBoot(settings, iso);
    fs::create_directories(game / "licenses");
    copyFiles(kit / "licenses", ".txt", game / "licenses");
    fs::remove_all(build); // a failed run keeps it, to resume
    writeText(stamp, KIT_VERSION);
    progress(1.0, "Ready to play");
}
} // namespace

int main(int argc, char **argv)
{
    try
    {
        std::error_code error;
        const fs::path self = fs::read_symlink("/proc/self/exe", error);
        const fs::path kit = self.parent_path() / "kit";
        const fs::path data = dataFolder();
        bool preparing = false;
        fs::path iso;
        for (int i = 1; i < argc; ++i)
        {
            const std::string a = argv[i];
            if (a == "--prepare")
                preparing = true;
            else if (a.rfind("--game=", 0) == 0)
                iso = a.substr(7);
            else if (a == "--game" && i + 1 < argc)
                iso = argv[++i];
            else
                fail("Usage: radiata-stories [--prepare [--game=ISO]]", 2);
        }
        if (preparing)
        {
            prepare(kit, data, iso);
            return 0;
        }
        const fs::path game = data / "game";
        if (!fs::exists(game / "radiata"))
            fail("No game yet. Prepare it first: radiata-stories --prepare --game=/path/to/your.iso", 2);
        if (chdir(game.c_str()) != 0)
            fail("Cannot open " + game.string());
        execl("./radiata", "radiata", static_cast<char *>(nullptr));
        fail("Could not start the game");
    }
    catch (const Failure &f)
    {
        std::fprintf(stderr, "%s\n", f.text.c_str());
        return f.code;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
