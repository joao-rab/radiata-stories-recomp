/* Without a window, for RecompLauncher and scripts:
 *   RadiataStories.exe --prepare [--game=ISO]   builds into the data folder, printing "progress N text"
 *   RadiataStories.exe                          plays the built game
 * The data folder is RECOMPLAUNCHER_DATA, or the program's own folder. A copy of this program named *Setup* only
 * opens the window. Exit codes: 0 done, 1 failed, 2 no game or not the right one. */

static void out_line(DWORD which, const wchar_t *text) {
	char b[6200]; int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, b, sizeof b, NULL, NULL);
	HANDLE h = GetStdHandle(which); DWORD w;
	if (n > 1 && h && h != INVALID_HANDLE_VALUE) WriteFile(h, b, n - 1, &w, NULL);
}
static void progress_line(double at, const wchar_t *text) {
	wchar_t line[400]; swprintf(line, 400, L"progress %d.%03d %ls\n", (int)at, (int)(at * 1000) % 1000, text);
	out_line(STD_OUTPUT_HANDLE, line);
}
static int complain(int code, const wchar_t *fmt, const wchar_t *what) {
	wchar_t line[1200]; swprintf(line, 1200, fmt, what); out_line(STD_ERROR_HANDLE, line);
	return code;
}

/* is it the USA disc? (its executable is in the root of the ISO9660 file system) */
static int usa_disc(const wchar_t *path) {
	FILE *f = _wfopen(path, L"rb"); if (!f) return 0;
	unsigned char pvd[2048]; int found = 0;
	if (!_fseeki64(f, 16 * 2048, SEEK_SET) && fread(pvd, 1, 2048, f) == 2048 && !memcmp(pvd + 1, "CD001", 5)) {
		unsigned lba = pvd[158] | pvd[159] << 8 | pvd[160] << 16 | (unsigned)pvd[161] << 24;
		static unsigned char dir[65536];
		if (!_fseeki64(f, (long long)lba * 2048, SEEK_SET)) {
			size_t n = fread(dir, 1, sizeof dir, f);
			for (size_t i = 0; i + 11 <= n; i++) if (!memcmp(dir + i, "SLUS_212.62", 11)) { found = 1; break; }
		}
	}
	fclose(f); return found;
}

/* the disc the installed game reads, from its settings.toml */
static int stored_disc(const wchar_t *settings, wchar_t *out) {
	char *t = read_all(settings, NULL); if (!t) return 0;
	int ok = 0;
	for (char *line = t; line; line = strchr(line, '\n'), line = line ? line + 1 : NULL) {
		if (strncmp(line, "disc_image = \"", 14)) continue;
		char value[3 * MAX_PATH]; size_t n = 0;
		for (char *c = line + 14; *c && *c != '"' && *c != '\n' && n + 1 < sizeof value; c++) { if (*c == '\\' && c[1]) c++; value[n++] = *c; }
		value[n] = 0;
		ok = MultiByteToWideChar(CP_UTF8, 0, value, -1, out, MAX_PATH) > 1;
	}
	free(t); return ok;
}

/* the build's tools take paths in the Windows code page: use the short name where a path has other letters */
static void plain_path(wchar_t *path) {
	wchar_t s[MAX_PATH];
	for (const wchar_t *c = path; *c; c++) if (*c > 126) { if (GetShortPathNameW(path, s, MAX_PATH)) wcscpy(path, s); return; }
}

static void data_folder(wchar_t *data) {
	DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", data, MAX_PATH);
	if (!n || n >= MAX_PATH) wcscpy(data, here);
}

static int play(const wchar_t *data) {
	wchar_t game[LONGP], exe[LONGP], cmd[LONGP + 4];
	join(game, data, L"game"); join(exe, game, L"radiata.exe");
	swprintf(cmd, LONGP + 4, L"\"%ls\"", exe);
	STARTUPINFOW si = { .cb = sizeof si }; PROCESS_INFORMATION pi;
	if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, game, &si, &pi)) return complain(1, L"Could not start %ls\n", exe);
	CloseHandle(pi.hThread);
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess);
	return (int)code;
}

static int prepare(const wchar_t *data, const wchar_t *iso) {
	headless = 1; T = &languages[0];
	wchar_t stamp[LONGP], settings[LONGP], exe[LONGP], build[LONGP], full_data[MAX_PATH];
	if (!GetFullPathNameW(data, MAX_PATH, full_data, NULL)) return complain(1, L"Bad data folder %ls\n", data);
	mkdirs(full_data); plain_path(full_data);
	swprintf(a_dest, MAX_PATH, L"%ls\\game", full_data); mkdirs(a_dest);
	join(stamp, full_data, L"prepared-version"); join(settings, a_dest, L"settings.toml"); join(exe, a_dest, L"radiata.exe");
	if (iso) { if (!GetFullPathNameW(iso, MAX_PATH, a_rom, NULL)) return complain(2, L"wrong-input game Bad path %ls\n", iso); }
	else if (!stored_disc(settings, a_rom)) return complain(2, L"wrong-input game Choose your USA ISO of Radiata Stories%ls\n", L" (--game=PATH).");
	progress_line(0.02, L"Checking the game copy");
	if (!usa_disc(a_rom)) return complain(2, L"wrong-input game Not the USA ISO of Radiata Stories (SLUS-21262): %ls\n", a_rom);
	DWORD n = GetEnvironmentVariableW(L"RADIATA_CXX", a_cc, MAX_PATH); if (!n || n >= MAX_PATH) *a_cc = 0;

	char *old = read_all(stamp, NULL);
	int current = old && !strcmp(old, KIT_VERSION_A) && exists(exe);
	free(old);
	if (current) {
		if (!set_boot(settings, L"SLUS_212.62", a_rom)) return complain(1, L"Could not write %ls\n", settings);
		progress_line(1.0, L"Already built");
		return 0;
	}
	DeleteFileW(stamp);
	/* closing or killing this program stops the tools and the compilers */
	job = CreateJobObjectW(NULL, NULL);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = { 0 }; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
	worker(NULL);
	if (!finished_headless) return 1;
	join(build, a_dest, L"_build");
	if (!write_utf8(stamp, KIT_VERSION_W)) return complain(1, L"Could not write %ls\n", stamp);
	progress_line(1.0, L"Ready to play");
	return 0;
}

/* returns 1 when the command line was handled here (no window) */
static int command_line(int *code) {
	int argc = 0; wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	const wchar_t *iso = NULL; int preparing = 0;
	for (int i = 1; argv && i < argc; i++) {
		if (!wcscmp(argv[i], L"--prepare")) preparing = 1;
		else if (!wcsncmp(argv[i], L"--game=", 7)) iso = argv[i] + 7;
		else if (!wcscmp(argv[i], L"--game") && i + 1 < argc) iso = argv[++i];
	}
	wchar_t data[MAX_PATH]; data_folder(data);
	if (preparing) { *code = prepare(data, iso); return 1; }
	wchar_t self[MAX_PATH]; GetModuleFileNameW(NULL, self, MAX_PATH);
	const wchar_t *name = wcsrchr(self, L'\\'); name = name ? name + 1 : self;
	if (wcsstr(name, L"Setup")) return 0;
	wchar_t exe[LONGP]; swprintf(exe, LONGP, L"%ls\\game\\radiata.exe", data);
	if (exists(exe)) { *code = play(data); return 1; }
	wchar_t launcher[4];
	if (GetEnvironmentVariableW(L"RECOMPLAUNCHER", launcher, 4)) { *code = complain(2, L"No game yet: run Easy Setup%ls\n", L" first."); return 1; }
	return 0;
}
