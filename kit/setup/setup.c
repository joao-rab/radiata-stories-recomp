/* Radiata-Setup.exe: builds a playable Radiata Stories folder from the player's own ISO.
 * The window is the same design as the other kits (design.h); the steps run here, on a thread:
 *   1. checks the ISO and the kit beside the setup
 *   2. finds MinGW-w64 g++ (the one picked, kit\mingw64, or downloaded and checked against its SHA-256)
 *   3. radiata_prepare takes the code out of the ISO, ps2_recomp turns it into C++, radiata_prepare joins and hooks it
 *   4. compiles the generated C++ and the game profile, several files at a time
 *   5. links with the prebuilt runtime libraries (ps2recomp-plus) and installs radiata.exe and its files
 * Nothing is written outside the install folder. The work goes in <install>\\_build. The logs of every step and
 * report.md (where it stopped) go in <install>\\logs. A run reuses the objects that did not change while _build is
 * there: after a failure, or with "keep build files". See build_setup.sh. */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <bcrypt.h>
#include <stdarg.h>

#ifndef KIT_VERSION
#define KIT_VERSION 0.1
#endif
#define TEXT2(x) #x
#define TEXT1(x) TEXT2(x)
#define KIT_VERSION_A TEXT1(KIT_VERSION)
#define WIDE2(x) L##x
#define WIDE1(x) WIDE2(x)
#define KIT_VERSION_W WIDE1(KIT_VERSION_A)
#define WM_APP_OUT (WM_APP + 1)
#define WM_APP_DONE (WM_APP + 2)
#define WM_APP_STEP (WM_APP + 3)
#define STEPS 5
#define MINGW_URL L"https://github.com/brechtsanders/winlibs_mingw/releases/download/14.3.0posix-12.0.0-msvcrt-r1/winlibs-x86_64-posix-seh-gcc-14.3.0-mingw-w64msvcrt-12.0.0-r1.zip"
#define MINGW_SHA256 "fa091f1be38b8de5a3559e461afaa876449e11277dafce7c859c929a5c7e86ef"
#define UNIT_FILES 24   /* generated files per compile unit */
enum { F_ROM, F_CC, F_DEST, NF };
enum { ID_EDIT=100, ID_BROWSE=120, ID_START=200, ID_OPEN, ID_LANG, ID_COPY, ID_LOG };
#include "languages.h"
#define GAME L"Radiata Stories"
#define REGION L"USA"
#define ACCENT RGB(36,108,92)
#define BRIGHT RGB(120,214,186)
static HINSTANCE hinst;
static HWND hwnd,h_label[NF],h_edit[NF],h_browse[NF],h_log,h_status,h_start,h_open;
static HFONT f_ui,f_title,f_small,f_mono,f_title2,f_title3,f_small2;
static UINT dpi = 96;
static HANDLE job;
static volatile LONG running, cancel;
static int finished_ok;
static wchar_t here[MAX_PATH], ini[MAX_PATH];
static wchar_t a_rom[MAX_PATH], a_cc[MAX_PATH], a_dest[MAX_PATH];
static int stage_now;
static int headless, finished_headless;   /* no window: see headless.h */
static int command_line(int *code);
static void progress_line(double at, const wchar_t *text);
static void out_line(DWORD which, const wchar_t *text);
static void fail(const wchar_t *fmt, ...);

static int bundled_compiler(void);
#include "common.h"
#include "design.h"
#include "logview.h"

#define LONGP (MAX_PATH * 2)
static void join(wchar_t *out, const wchar_t *a, const wchar_t *b) { swprintf(out, LONGP, L"%ls\\%ls", a, b); }
static void mkdirs(const wchar_t *dir) { SHCreateDirectoryExW(NULL, dir, NULL); }
static int step(int n) {
	static const double at[STEPS] = { 0.03, 0.05, 0.12, 0.35, 0.95 };
	stage_now = n;
	if (headless) progress_line(at[n], T->steps[n]); else PostMessageW(hwnd, WM_APP_STEP, n, 0);
	post(L"%ls\n", T->steps[n]); return !cancel;
}
static int bundled_compiler(void) { wchar_t p[MAX_PATH]; full(L"kit\\mingw64\\bin\\g++.exe", p); return exists(p); }

/* ---- child processes: everything runs inside the job, so closing the window stops it */
static HANDLE spawn(wchar_t *cmd, const wchar_t *cwd, const wchar_t *logfile) {
	SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
	HANDLE out = CreateFileW(logfile, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (out == INVALID_HANDLE_VALUE) { fail(L"cannot write %ls (error %lu)", logfile, GetLastError()); return NULL; }
	HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ, &sa, OPEN_EXISTING, 0, NULL);
	STARTUPINFOW si = { .cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = out, .hStdError = out, .hStdInput = nul };
	PROCESS_INFORMATION pi;
	BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, NULL, cwd, &si, &pi);
	DWORD err = GetLastError();
	CloseHandle(out); CloseHandle(nul);
	if (!ok) { fail(L"could not start %ls (error %lu)", cmd, err); return NULL; }
	AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread);
	return pi.hProcess;
}
/* the end of a tool's log (the errors are there), into the window's log */
static void show_tail(const wchar_t *logfile) {
	HANDLE f = CreateFileW(logfile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	if (f == INVALID_HANDLE_VALUE) return;
	static char buf[6001]; LARGE_INTEGER size; GetFileSizeEx(f, &size);
	LARGE_INTEGER at; at.QuadPart = size.QuadPart > 6000 ? size.QuadPart - 6000 : 0;
	SetFilePointerEx(f, at, NULL, FILE_BEGIN);
	DWORD n = 0; ReadFile(f, buf, 6000, &n, NULL); CloseHandle(f); buf[n] = 0;
	static wchar_t w[6001]; int wn = MultiByteToWideChar(CP_UTF8, 0, buf, n, w, 6000); w[wn > 0 ? wn : 0] = 0;
	for (wchar_t *line = w; *line;) {
		wchar_t *end = wcschr(line, L'\n'); if (end) *end = 0;
		wchar_t text[1900]; swprintf(text, 1900, L"%.1800ls", line); post(L"  %ls\n", text);
		if (!end) break; line = end + 1;
	}
}
static int run(wchar_t *cmd, const wchar_t *cwd, const wchar_t *logfile, int show) {
	HANDLE p = spawn(cmd, cwd, logfile); if (!p) return 0;
	WaitForSingleObject(p, INFINITE);
	DWORD code = 1; GetExitCodeProcess(p, &code); CloseHandle(p);
	if (cancel) return 0;
	if (show || code) show_tail(logfile);
	if (code) fail(L"code %lu (log: %ls)", code, logfile);
	return code == 0;
}

/* ---- files */
static void forward(wchar_t *p) { for (; *p; p++) if (*p == L'\\') *p = L'/'; }
static int write_utf8(const wchar_t *path, const wchar_t *text) {
	int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
	char *b = malloc(n); if (!b) return 0;
	WideCharToMultiByte(CP_UTF8, 0, text, -1, b, n, NULL, NULL);
	HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	DWORD w = 0; int ok = f != INVALID_HANDLE_VALUE && WriteFile(f, b, n - 1, &w, NULL) && w == (DWORD)(n - 1);
	if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
	free(b); return ok;
}
typedef struct { wchar_t **v; int n, cap; } List;
static void add(List *l, const wchar_t *s) {
	if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 256; l->v = realloc(l->v, l->cap * sizeof *l->v); }
	l->v[l->n++] = _wcsdup(s);
}
static void clear(List *l) { for (int i = 0; i < l->n; i++) free(l->v[i]); free(l->v); memset(l, 0, sizeof *l); }
static int by_name(const void *a, const void *b) { return wcscmp(*(wchar_t *const *)a, *(wchar_t *const *)b); }
static void list_files(const wchar_t *dir, const wchar_t *pattern, List *l) {
	wchar_t p[LONGP]; join(p, dir, pattern);
	WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(p, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) add(l, fd.cFileName); } while (FindNextFileW(h, &fd));
	FindClose(h);
	qsort(l->v, l->n, sizeof *l->v, by_name);
}
static int copy_matching(const wchar_t *from, const wchar_t *pattern, const wchar_t *to) {
	List l = { 0 }; list_files(from, pattern, &l); int ok = 1;
	for (int i = 0; ok && i < l.n; i++) {
		wchar_t a[LONGP], b[LONGP]; join(a, from, l.v[i]); join(b, to, l.v[i]);
		if (!CopyFileW(a, b, FALSE)) { fail(L"could not copy %ls (error %lu)", l.v[i], GetLastError()); ok = 0; }
	}
	clear(&l); return ok;
}
static void remove_tree(const wchar_t *dir) {
	wchar_t from[LONGP + 2] = { 0 }; wcsncpy(from, dir, LONGP);
	SHFILEOPSTRUCTW op = { .wFunc = FO_DELETE, .pFrom = from, .fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT };
	SHFileOperationW(&op);
}

/* ---- logs and the report */
static wchar_t logs[LONGP];
static wchar_t report[1 << 15];
static size_t report_len;
/* every line of the window also goes to logs\\setup.log */
static void tee(const wchar_t *line) {
	if (!*logs) return;
	wchar_t p[LONGP]; join(p, logs, L"setup.log");
	FILE *f = _wfopen(p, L"ab"); if (!f) return;
	char b[6200]; int n = WideCharToMultiByte(CP_UTF8, 0, line, -1, b, sizeof b, NULL, NULL);
	if (n > 1) fwrite(b, 1, n - 1, f);
	fclose(f);
}
static void note(const wchar_t *fmt, ...) {
	wchar_t line[1200]; va_list ap; va_start(ap, fmt); vswprintf(line, 1200, fmt, ap); va_end(ap);
	size_t n = wcslen(line);
	if (report_len + n + 2 < (1 << 15)) { wcscpy(report + report_len, line); report_len += n; report[report_len++] = L'\n'; report[report_len] = 0; }
}
static void fail(const wchar_t *fmt, ...) {
	wchar_t line[1200]; va_list ap; va_start(ap, fmt); vswprintf(line, 1200, fmt, ap); va_end(ap);
	post(L"ERROR: %ls\n", line);
	note(L"- %ls", line);
}
static char *read_all(const wchar_t *path, size_t *size) {
	FILE *f = _wfopen(path, L"rb"); if (!f) return NULL;
	fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
	char *b = n >= 0 ? malloc((size_t)n + 1) : NULL;
	if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
	fclose(f);
	if (b) { b[n] = 0; if (size) *size = (size_t)n; }
	return b;
}
/* what was compiled is remembered by a hash of what went into it */
#define FNV_START 1469598103934665603ull
static unsigned long long fnv(unsigned long long h, const void *data, size_t n) {
	const unsigned char *p = data; while (n--) h = (h ^ *p++) * 1099511628211ull;
	return h;
}
static unsigned long long fnv_file(unsigned long long h, const wchar_t *path) {
	size_t n = 0; char *b = read_all(path, &n); if (!b) return fnv(h, "-", 1);
	h = fnv(h, b, n); free(b); return h;
}
static int same_stamp(const wchar_t *path, unsigned long long h) {
	size_t n; char *b = read_all(path, &n); if (!b) return 0;
	char want[24]; sprintf(want, "%016llx", h);
	int same = !strcmp(b, want); free(b); return same;
}
static void write_stamp(const wchar_t *path, unsigned long long h) {
	FILE *f = _wfopen(path, L"wb"); if (!f) return;
	fprintf(f, "%016llx", h); fclose(f);
}
typedef struct { unsigned long long hash; } Stamp;
static Stamp *stamps;
static unsigned long long flags_hash;

/* what the last run of the game complained about (logs/log.txt) */
static void summarize_run(void) {
	wchar_t p[LONGP]; join(p, a_dest, L"logs\\log.txt");
	char *t = read_all(p, NULL); if (!t) return;
	const char *marks[] = { "missing-target", "Unimplemented PS2", "[Syscall TODO]", "[function-table]", "[IOP/RPC trace:unhandled]", "fatal", "exception", "Failed to " };
	static char seen[30][220]; int shown = 0;
	for (char *line = t; *line && shown < 30;) {
		size_t len = strcspn(line, "\r\n"); char keep = line[len]; line[len] = 0;
		for (int m = 0; m < 8; m++) if (strstr(line, marks[m])) {
			char one[220]; snprintf(one, sizeof one, "%s", line);
			int again = 0; for (int i = 0; i < shown; i++) if (!strncmp(seen[i], one, 60)) again = 1;
			if (!again) strcpy(seen[shown++], one);
			break;
		}
		line[len] = keep; line += len; while (*line == '\r' || *line == '\n') line++;
	}
	free(t);
	if (!shown) return;
	note(L"## From the last run of the game (logs\\log.txt)");
	for (int i = 0; i < shown; i++) note(L"    %hs", seen[i]);
	note(L"");
}
static void write_report(int ok) {
	if (!*logs) return;
	const wchar_t *stages[] = { L"checking the files", L"preparing the compiler", L"extracting and recompiling the game", L"compiling", L"linking and installing" };
	const wchar_t *where[] = {
		L"setup.log",
		L"2-download.log, 2-unzip.log: check the internet connection, or pick a MinGW-w64 g++.exe.",
		L"3-prepare.log (is it the USA disc?), 3-recompile-*.log, 3-overlays.log, 3-hooks.log.",
		L"4-compile.log.",
		L"5-link.log (is the game still open?)." };
	static wchar_t all[(1 << 15) + 2048];
	if (ok) swprintf(all, (1 << 15) + 2048, L"# Setup report\n\nResult: the game was built and installed.\n\n## Details\n\n%ls", report);
	else swprintf(all, (1 << 15) + 2048, L"# Setup report\n\nResult: stopped while %ls.\nLook at: %ls\n\n## Details\n\n%ls", stages[stage_now], where[stage_now], report);
	wchar_t p[LONGP]; join(p, logs, L"report.md");
	write_utf8(p, all);
}

/* ---- MinGW */
static int sha256_matches(const wchar_t *path, const char *want) {
	HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (f == INVALID_HANDLE_VALUE) return 0;
	BCRYPT_ALG_HANDLE alg = 0; BCRYPT_HASH_HANDLE hash = 0; unsigned char digest[32]; int ok = 0;
	static unsigned char buf[65536]; DWORD n;
	if (!BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0)) {
		while (ReadFile(f, buf, sizeof buf, &n, NULL) && n) BCryptHashData(hash, buf, n, 0);
		if (!BCryptFinishHash(hash, digest, 32, 0)) {
			char hex[65]; for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", digest[i]);
			ok = !strcmp(hex, want);
		}
	}
	if (hash) BCryptDestroyHash(hash); if (alg) BCryptCloseAlgorithmProvider(alg, 0); CloseHandle(f);
	return ok;
}
static int get_compiler(const wchar_t *build, wchar_t *gxx) {
	if (*a_cc) {
		const wchar_t *name = wcsrchr(a_cc, L'\\'); name = name ? name + 1 : a_cc;
		if (_wcsicmp(name, L"g++.exe") || !exists(a_cc)) { fail(L"%ls is not a MinGW-w64 g++.exe", a_cc); return 0; }
		wcscpy(gxx, a_cc); return 1;
	}
	full(L"kit\\mingw64\\bin\\g++.exe", gxx);
	if (exists(gxx)) return 1;
	wchar_t dir[LONGP], zip[LONGP], log[LONGP], sys[MAX_PATH], cmd[4 * LONGP], done[LONGP];
	join(dir, build, L"mingw"); join(zip, build, L"mingw.zip"); join(log, logs, L"2-download.log"); join(done, dir, L"complete");
	swprintf(gxx, LONGP, L"%ls\\mingw64\\bin\\g++.exe", dir);
	if (exists(done) && exists(gxx)) return 1; /* the marker is only written after a whole unpack */
	GetSystemDirectoryW(sys, MAX_PATH);
	if (!sha256_matches(zip, MINGW_SHA256)) {
		post(L"  MinGW-w64 GCC 14.3.0 (github.com/brechtsanders/winlibs_mingw)...\n");
		swprintf(cmd, 4 * LONGP, L"\"%ls\\curl.exe\" -fL --retry 3 -sS -o \"%ls\" %ls", sys, zip, MINGW_URL);
		if (!run(cmd, build, log, 0)) return 0;
		if (!sha256_matches(zip, MINGW_SHA256)) { fail(L"the downloaded compiler does not match its SHA-256"); return 0; }
	}
	post(L"  unpacking the compiler (about 1 GB)...\n");
	remove_tree(dir); mkdirs(dir);
	swprintf(cmd, 4 * LONGP, L"\"%ls\\tar.exe\" -xf \"%ls\" -C \"%ls\"", sys, zip, dir);
	if (!run(cmd, build, log, 0)) return 0;
	if (!exists(gxx)) { fail(L"g++.exe not found after unpacking"); return 0; }
	DeleteFileW(zip);
	return write_utf8(done, L"ok");
}

/* g++ finds its DLLs through PATH; variables of another installed compiler must not leak in */
static void compiler_environment(const wchar_t *gxx) {
	static wchar_t path[32768], old[32000]; wchar_t bin[LONGP]; wcscpy(bin, gxx);
	wchar_t *slash = wcsrchr(bin, L'\\'); if (slash) *slash = 0;
	DWORD n = GetEnvironmentVariableW(L"PATH", old, 32000); if (!n || n >= 32000) *old = 0;
	swprintf(path, 32768, L"%ls;%ls", bin, old); SetEnvironmentVariableW(L"PATH", path);
	const wchar_t *drop[] = { L"CPATH", L"C_INCLUDE_PATH", L"CPLUS_INCLUDE_PATH", L"LIBRARY_PATH", L"GCC_EXEC_PREFIX", L"COMPILER_PATH" };
	for (int i = 0; i < 6; i++) SetEnvironmentVariableW(drop[i], NULL);
}

/* ---- extract, recompile, join */
static int generate(const wchar_t *build, const wchar_t *kit) {
	wchar_t prep[LONGP], recomp[LONGP], work[LONGP], runner[LONGP], data[LONGP], log[LONGP], cmd[4 * LONGP];
	swprintf(prep, LONGP, L"%ls\\tools\\radiata_prepare.exe", kit);
	swprintf(recomp, LONGP, L"%ls\\tools\\ps2_recomp.exe", kit);
	join(work, build, L"work"); join(runner, build, L"runner"); join(data, kit, L"data");
	remove_tree(work); remove_tree(runner); mkdirs(work); mkdirs(runner);
	join(log, logs, L"3-prepare.log");
	swprintf(cmd, 4 * LONGP, L"\"%ls\" extract \"%ls\" \"%ls\" \"%ls\"", prep, a_rom, work, data);
	if (!run(cmd, build, log, 1)) return 0;
	const wchar_t *parts[] = { L"main", L"w2", L"w3", L"w4", L"w5", L"w6" };
	for (int i = 0; i < 6 && !cancel; i++) {
		wchar_t dir[LONGP], name[64]; join(dir, work, parts[i]);
		swprintf(name, 64, L"3-recompile-%ls.log", parts[i]); join(log, logs, name);
		post(L"  C++: %ls (%d/6)\n", parts[i], i + 1);
		swprintf(cmd, 4 * LONGP, L"\"%ls\" config.toml", recomp);
		if (!run(cmd, dir, log, 0)) return 0;
	}
	wchar_t out[LONGP]; swprintf(out, LONGP, L"%ls\\main\\output", work);
	if (!copy_matching(out, L"*.cpp", runner) || !copy_matching(out, L"*.h", runner)) return 0;
	join(log, logs, L"3-overlays.log");
	swprintf(cmd, 4 * LONGP, L"\"%ls\" overlays \"%ls\" \"%ls\"", prep, work, runner);
	if (!run(cmd, build, log, 1)) return 0;
	wchar_t waits[LONGP]; join(waits, data, L"waits.txt"); join(log, logs, L"3-hooks.log");
	swprintf(cmd, 4 * LONGP, L"\"%ls\" hooks \"%ls\" \"%ls\"", prep, runner, waits);
	if (!run(cmd, build, log, 1)) return 0;
	/* what this game needs from the runtime (profiles/SLUS-21262 of the source) */
	wchar_t prof[LONGP]; join(prof, kit, L"profile");
	return copy_matching(prof, L"*.cpp", runner) && copy_matching(prof, L"*.h", runner);
}

/* ---- compile */
static int compile_jobs(void) {
	SYSTEM_INFO si; GetSystemInfo(&si);
	MEMORYSTATUSEX m = { sizeof m }; GlobalMemoryStatusEx(&m);
	int by_cpu = (int)si.dwNumberOfProcessors, by_mem = (int)(m.ullTotalPhys / (1536ull << 20));
	int n = by_cpu < by_mem ? by_cpu : by_mem;
	return n < 1 ? 1 : n > 32 ? 32 : n;
}
/* the generated files, UNIT_FILES at a time in one unit */
static int make_units(const wchar_t *build, List *sources) {
	free(stamps); stamps = NULL; int stamp_cap = 0;
	wchar_t runner[LONGP], units[LONGP];
	join(runner, build, L"runner"); join(units, build, L"units");
	remove_tree(units); mkdirs(units);
	List gen = { 0 }; list_files(runner, L"*.cpp", &gen);
	static wchar_t text[UNIT_FILES * (LONGP + 16)];
	int u = 0;
	for (int i = 0; i < gen.n;) {
		size_t len = 0; text[0] = 0;
		unsigned long long h = flags_hash;
		int table = !_wcsicmp(gen.v[i], L"register_functions.cpp"), k = i;
		for (; k < gen.n && k < i + (table ? 1 : UNIT_FILES) && (table || _wcsicmp(gen.v[k], L"register_functions.cpp")); k++) {
			wchar_t p[LONGP]; join(p, runner, gen.v[k]);
			h = fnv_file(fnv(h, gen.v[k], wcslen(gen.v[k]) * sizeof(wchar_t)), p);
			forward(p);
			len += swprintf(text + len, LONGP + 16, L"#include \"%ls\"\n", p);
		}
		wchar_t name[64], path[LONGP];
		if (table) wcscpy(name, L"unit_table.cpp"); else swprintf(name, 64, L"unit_%04d.cpp", u);
		join(path, units, name);
		if (!write_utf8(path, text)) { clear(&gen); return 0; }
		if (u >= stamp_cap) { stamp_cap = stamp_cap ? stamp_cap * 2 : 256; stamps = realloc(stamps, stamp_cap * sizeof *stamps); if (!stamps) { clear(&gen); return 0; } }
		stamps[u].hash = table ? fnv(h, "-O0", 3) : h;
		add(sources, path);
		i = k; u++;
	}
	int generated = gen.n; clear(&gen);
	if (generated < 1000) { fail(L"only %d generated files", generated); return 0; }
	return 1;
}
static void object_of(const wchar_t *build, const wchar_t *source, wchar_t *out, const wchar_t *ext) {
	const wchar_t *name = wcsrchr(source, L'\\'); name = name ? name + 1 : source;
	swprintf(out, LONGP, L"%ls\\obj\\%ls.%ls", build, name, ext);
}
static int write_flags(const wchar_t *build, const wchar_t *kit) {
	static wchar_t text[16 * LONGP];
	wchar_t k[LONGP], b[LONGP]; wcscpy(k, kit); wcscpy(b, build); forward(k); forward(b);
	int n = swprintf(text, 16 * LONGP, L"-O2 -w -std=gnu++20 -msse4.1 -Wa,-mbig-obj -DNDEBUG -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 "
		L"-DPS2X_ENABLE_IOP_RPC_TRACE=1 -DPS2_RUNTIME_LOGS=1\n\"-I%ls/runner\"\n", b);
	const wchar_t *dirs[] = { L"runtime", L"kernel", L"raylib", L"glfw", L"iop" };
	for (int i = 0; i < 5; i++) n += swprintf(text + n, LONGP, L"\"-I%ls/include/%ls\"\n", k, dirs[i]);
	wchar_t path[LONGP]; join(path, build, L"flags.rsp");
	/* another runtime (lib.zip) or other generated headers rebuild everything */
	wchar_t p[LONGP], runner[LONGP]; join(p, kit, L"lib.zip"); join(runner, build, L"runner");
	flags_hash = fnv_file(fnv(FNV_START, text, n * sizeof *text), p);
	List headers = { 0 }; list_files(runner, L"*.h", &headers);
	for (int i = 0; i < headers.n; i++) { join(p, runner, headers.v[i]); flags_hash = fnv_file(flags_hash, p); }
	clear(&headers);
	return write_utf8(path, text);
}
static int compile(const wchar_t *build, const wchar_t *gxx, List *sources) {
	wchar_t obj[LONGP]; join(obj, build, L"obj"); mkdirs(obj);
	int jobs = compile_jobs(), next = 0, done = 0, live = 0, bad = 0, kept = 0;
	static HANDLE proc[32]; static int which[32];
	wchar_t errors[LONGP]; join(errors, logs, L"4-compile.log"); DeleteFileW(errors);
	int *todo = malloc((sources->n + 1) * sizeof *todo), count = 0; if (!todo) return 0;
	for (int i = 0; i < sources->n; i++) {
		wchar_t o[LONGP], stamp[LONGP]; object_of(build, sources->v[i], o, L"obj"); object_of(build, sources->v[i], stamp, L"hash");
		if (!exists(o) || !same_stamp(stamp, stamps[i].hash)) { DeleteFileW(stamp); todo[count++] = i; }
	}
	post(L"  %d units (%d kept from before), %d in parallel\n", sources->n, sources->n - count, jobs);
	ULONGLONG start = GetTickCount64();
	while (done < count && !cancel) {
		while (live < jobs && next < count && !bad) {
			wchar_t o[LONGP], log[LONGP], cmd[4 * LONGP];
			object_of(build, sources->v[todo[next]], o, L"obj");
			object_of(build, sources->v[todo[next]], log, L"log");
			/* GCC spends minutes optimizing the function table, which runs once at startup */
			const wchar_t *opt = wcsstr(sources->v[todo[next]], L"unit_table.cpp") ? L" -O0" : L"";
			swprintf(cmd, 4 * LONGP, L"\"%ls\" @flags.rsp%ls -c \"%ls\" -o \"%ls\"", gxx, opt, sources->v[todo[next]], o);
			HANDLE p = spawn(cmd, build, log);
			if (!p) { bad = 1; break; }
			proc[live] = p; which[live] = todo[next++]; live++;
		}
		if (!live) break;
		DWORD r = WaitForMultipleObjects(live, proc, FALSE, 500);
		if (r == WAIT_TIMEOUT) continue;
		if (r >= WAIT_OBJECT_0 + live) { bad = 1; break; }
		int i = r - WAIT_OBJECT_0; DWORD code = 1; GetExitCodeProcess(proc[i], &code); CloseHandle(proc[i]);
		int s = which[i]; proc[i] = proc[live - 1]; which[i] = which[live - 1]; live--; done++;
		if (!code && !cancel) { wchar_t stamp[LONGP]; object_of(build, sources->v[s], stamp, L"hash"); write_stamp(stamp, stamps[s].hash); }
		if (code && !cancel) {
			wchar_t log[LONGP]; object_of(build, sources->v[s], log, L"log");
			char *t = read_all(log, NULL); FILE *all = _wfopen(errors, L"ab");
			if (t && all) fprintf(all, "==== %ls\r\n%s\r\n", sources->v[s], t);
			if (all) fclose(all);
			free(t);
		}
		if (code && !cancel && !bad) {
			wchar_t log[LONGP]; object_of(build, sources->v[s], log, L"log");
			fail(L"%ls did not compile (code %lu). Messages: %ls", sources->v[s], code, errors); show_tail(log); bad = 1; kept = 0;
		}
		if (!bad) {
			ULONGLONG spent = (GetTickCount64() - start) / 1000, left = spent * (count - done) / done;
			wchar_t line[200]; swprintf(line, 200, L"  %d/%d (%d%%)   %llu:%02llu  (~%llu min)", done, count, done * 100 / count, spent / 60, spent % 60, (left + 59) / 60);
			if (headless) progress_line(0.35 + 0.6 * done / count, L"Compiling native code");
			else if (kept) post_over(line); else { post(L"%ls\n", line); kept = 1; }
		}
		if (bad && !live) break;
	}
	for (int i = 0; i < live; i++) { TerminateProcess(proc[i], 1); CloseHandle(proc[i]); }
	free(todo);
	return !bad && !cancel && done == count;
}

/* ---- link and install */
static int link_game(const wchar_t *build, const wchar_t *kit, const wchar_t *gxx, List *sources) {
	size_t cap = (size_t)(sources->n + 80) * (LONGP + 4), n = 0;
	wchar_t *text = malloc(cap * sizeof *text); if (!text) return 0;
#define PUT(p) do { wchar_t q[LONGP]; wcsncpy(q, p, LONGP - 1); q[LONGP - 1] = 0; forward(q); n += swprintf(text + n, cap - n, L"\"%ls\"\n", q); } while (0)
	for (int i = 0; i < sources->n; i++) { wchar_t o[LONGP]; object_of(build, sources->v[i], o, L"obj"); PUT(o); }
	wchar_t lib[LONGP], order[LONGP]; join(lib, build, L"lib"); join(order, lib, L"order.txt");
	/* order.txt: one library (or object) of the runtime per line, in link order */
	FILE *f = _wfopen(order, L"r"); if (!f) { fail(L"%ls missing", order); free(text); return 0; }
	wchar_t line[256];
	while (fgetws(line, 256, f)) {
		line[wcscspn(line, L"\r\n")] = 0; if (!*line) continue;
		if (*line == L'-') n += swprintf(text + n, cap - n, L"%ls\n", line);
		else { wchar_t p[LONGP]; join(p, lib, line); PUT(p); }
	}
	fclose(f);
#undef PUT
	wchar_t rsp[LONGP], log[LONGP], exe[LONGP], cmd[4 * LONGP];
	join(rsp, build, L"link.rsp"); join(log, logs, L"5-link.log"); join(exe, build, L"radiata.exe");
	int ok = write_utf8(rsp, text); free(text);
	if (!ok) return 0;
	swprintf(cmd, 4 * LONGP, L"\"%ls\" -static -s -mwindows @link.rsp -o radiata.exe", gxx);
	return run(cmd, build, log, 0) && exists(exe);
}
/* one key = "value" line, the value in UTF-8 with TOML escapes */
static void put_string(FILE *f, const char *key, const wchar_t *value) {
	static char text[3 * LONGP];
	if (!WideCharToMultiByte(CP_UTF8, 0, value, -1, text, sizeof text, NULL, NULL)) return;
	fprintf(f, "%s = \"", key);
	for (const char *c = text; *c; c++) { if (*c == '\\' || *c == '"') fputc('\\', f); fputc(*c, f); }
	fputs("\"\r\n", f);
}
/* replaces boot_elf and disc_image in the settings and keeps every other line as it was */
static int set_boot(const wchar_t *path, const wchar_t *elf, const wchar_t *disc) {
	size_t size = 0; char *old = read_all(path, &size);
	FILE *f = _wfopen(path, L"wb"); if (!f) { free(old); return 0; }
	for (size_t at = 0; old && at < size;) {
		size_t end = at; while (end < size && old[end] != '\n') end++;
		if (end < size) end++;
		size_t key = at; while (key < end && (old[key] == ' ' || old[key] == '\t')) key++;
		if (!(end - key > 8 && !strncmp(old + key, "boot_elf", 8)) && !(end - key > 10 && !strncmp(old + key, "disc_image", 10))) {
			fwrite(old + at, 1, end - at, f);
			if (old[end - 1] != '\n') fputs("\r\n", f);
		}
		at = end;
	}
	put_string(f, "boot_elf", elf); put_string(f, "disc_image", disc);
	int ok = !ferror(f); free(old);
	return fclose(f) == 0 && ok;
}
#define TEXTURES L"textures\\SLUS-21262\\"
#define FONT_SHEET L"dialogue-1dd7e571c135dd2c.png"
/* The dialogue's sheet of letters lives with the other textures; the player's own is never replaced. Installs made
   before had it in a fonts folder of its own, which is moved over and removed. */
static void install_font(const wchar_t *kit) {
	wchar_t a[LONGP], b[LONGP];
	join(b, a_dest, TEXTURES L"replacements"); mkdirs(b);
	join(b, a_dest, TEXTURES L"replacements\\" FONT_SHEET);
	join(a, a_dest, TEXTURES L"fonts\\dialogue.png"); if (exists(a)) MoveFileW(a, b);
	join(a, kit, L"defaults\\" FONT_SHEET); if (exists(a)) CopyFileW(a, b, TRUE);
	join(a, a_dest, TEXTURES L"fonts\\original\\dialogue.png");
	if (exists(a)) {
		join(b, a_dest, TEXTURES L"dumps"); mkdirs(b);
		join(b, a_dest, TEXTURES L"dumps\\" FONT_SHEET); MoveFileW(a, b);
	}
	join(a, a_dest, TEXTURES L"fonts\\original\\balloon.png"); DeleteFileW(a);
	join(a, a_dest, TEXTURES L"fonts\\balloon.png"); DeleteFileW(a);
	/* only when nothing of the player's is left in them */
	join(a, a_dest, TEXTURES L"fonts\\original"); RemoveDirectoryW(a);
	join(a, a_dest, TEXTURES L"fonts"); RemoveDirectoryW(a);
}
static int install(const wchar_t *build, const wchar_t *kit) {
	wchar_t a[LONGP], b[LONGP];
	join(a, build, L"radiata.exe"); join(b, a_dest, L"radiata.exe");
	if (!CopyFileW(a, b, FALSE)) { fail(L"could not write radiata.exe (error %lu; is the game open?)", GetLastError()); return 0; }
	join(a, build, L"work\\SLUS_212.62"); join(b, a_dest, L"SLUS_212.62");
	if (!CopyFileW(a, b, FALSE)) { fail(L"could not write SLUS_212.62 (error %lu)", GetLastError()); return 0; }
	/* the player's settings are only written the first time */
	swprintf(a, LONGP, L"%ls\\defaults\\settings.toml", kit); join(b, a_dest, L"settings.toml");
	if (!exists(b)) CopyFileW(a, b, FALSE);
	install_font(kit);
	join(a, kit, L"licenses"); join(b, a_dest, L"licenses"); mkdirs(b); if (exists(a)) copy_matching(a, L"*", b);
	/* started by a double click, the game reads the program and the disc from settings.toml and logs to logs/log.txt */
	join(b, a_dest, L"settings.toml");
	if (!set_boot(b, L"SLUS_212.62", a_rom)) { fail(L"could not write settings.toml"); return 0; }
	return 1;
}

static DWORD WINAPI worker(LPVOID arg) {
	(void)arg;
	int ok = 0;
	static wchar_t kit[LONGP], build[LONGP], gxx[LONGP], p[LONGP], cmd[4 * LONGP], log[LONGP];
	static List sources;
	clear(&sources);
	report_len = 0; report[0] = 0; *logs = 0; stage_now = 0;
	step(0);
	wchar_t k[MAX_PATH]; full(L"kit", k); wcscpy(kit, k);
	const wchar_t *need[] = { L"tools\\radiata_prepare.exe", L"tools\\ps2_recomp.exe", L"data\\main.csv", L"profile\\radiata_profile.cpp", L"lib.zip", L"include" };
	for (int i = 0; i < 6; i++) { join(p, kit, need[i]); if (!exists(p)) { fail(L"kit\\%ls is missing. Extract the whole ZIP and run the setup from that folder.", need[i]); goto end; } }
	/* the tools take their paths from the command line: keep to what every Windows code page can carry */
	for (const wchar_t *c = a_dest; *c; c++) if (*c > 126) { fail(L"choose an install folder without accents or special characters."); goto end; }
	for (const wchar_t *c = kit; *c; c++) if (*c > 126) { fail(L"move the setup to a folder without accents or special characters."); goto end; }
	for (const wchar_t *c = a_rom; *c; c++) if (*c == L'%' || *c > 255) { fail(L"move the ISO to a simpler path (no %% or unusual characters)."); goto end; }
	mkdirs(a_dest);
	join(build, a_dest, L"_build"); mkdirs(build);
	join(logs, a_dest, L"logs"); mkdirs(logs);
	/* each run starts its own logs */
	{ List old = { 0 }; list_files(logs, L"*.log", &old); for (int i = 0; i < old.n; i++) { join(p, logs, old.v[i]); DeleteFileW(p); } clear(&old); }
	summarize_run();
	{
		ULARGE_INTEGER freeb; if (GetDiskFreeSpaceExW(a_dest, &freeb, NULL, NULL) && freeb.QuadPart < (8ull << 30)) { fail(L"at least 8 GB free are needed in the install drive."); goto end; }
	}
	if (!step(1) || !get_compiler(build, gxx)) goto end;
	compiler_environment(gxx);
	{
		wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH);
		join(p, build, L"lib"); mkdirs(p); join(log, logs, L"2-unzip.log");
		swprintf(cmd, 4 * LONGP, L"\"%ls\\tar.exe\" -xf \"%ls\\lib.zip\" -C \"%ls\"", sys, kit, p);
		if (!run(cmd, build, log, 0)) goto end;
	}
	if (!step(2) || !generate(build, kit)) goto end;
	if (!step(3) || !write_flags(build, kit) || !make_units(build, &sources)) goto end;
	if (!compile(build, gxx, &sources)) goto end;
	if (!step(4)) goto end;
	post(L"  link...\n");
	if (!link_game(build, kit, gxx, &sources) || !install(build, kit)) goto end;
	remove_tree(build); /* a failed run keeps it, to resume */
	post(L"  %ls\\radiata.exe\n", a_dest);
	ok = 1;
	finished_headless = 1;
end:
	write_report(ok);
	if (*logs) post(L"  report: %ls\\report.md\n", logs);
	PostMessageW(hwnd, WM_APP_DONE, ok, 0);
	return 0;
}

#include "pickers.h"

static const wchar_t *KEYS[NF] = { L"iso", L"compiler", L"dest" };
static void load_fields(void) {
	wchar_t v[MAX_PATH], t[MAX_PATH];
	for (int i = 0; i < NF; i++) { GetPrivateProfileStringW(L"setup", KEYS[i], L"", v, MAX_PATH, ini); SetWindowTextW(h_edit[i], v); }
	LANGID ui = PRIMARYLANGID(GetUserDefaultUILanguage());
	GetPrivateProfileStringW(L"setup", L"lang", ui == LANG_PORTUGUESE ? L"pt" : ui == LANG_SPANISH ? L"es" : ui == LANG_FRENCH ? L"fr" : ui == LANG_GERMAN ? L"de" : ui == LANG_ITALIAN ? L"it" : ui == LANG_JAPANESE ? L"ja" : L"en", v, 8, ini);
	for (int i = 0; i < LANGS; i++) { SendMessageW(lang, CB_ADDSTRING, 0, (LPARAM)languages[i].name); if (!_wcsicmp(v, languages[i].code)) T = &languages[i]; }
	SendMessageW(lang, CB_SETCURSEL, T - languages, 0);
	if (!GetWindowTextLengthW(h_edit[F_DEST])) { full(L"..\\Radiata2", t); SetWindowTextW(h_edit[F_DEST], t); }
}
static void save_fields(void) {
	wchar_t v[MAX_PATH];
	for (int i = 0; i < NF; i++) { get_text(i, v, MAX_PATH); WritePrivateProfileStringW(L"setup", KEYS[i], v, ini); }
	WritePrivateProfileStringW(L"setup", L"lang", T->code, ini);
}

#include "window.h"

#include "headless.h"
