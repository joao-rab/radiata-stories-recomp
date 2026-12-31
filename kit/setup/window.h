static void enable_inputs(BOOL on) { for (int i = 0; i < NF; i++) { EnableWindow(h_edit[i], on); EnableWindow(h_browse[i], on); } EnableWindow(h_start, on); EnableWindow(lang, on); }

static void start(void) {
	get_text(F_ROM, a_rom, MAX_PATH); get_text(F_CC, a_cc, MAX_PATH); get_text(F_DEST, a_dest, MAX_PATH);
	if (!*a_rom || !exists(a_rom)) { MessageBoxW(hwnd, T->need[F_ROM], T->title, MB_ICONWARNING); SetFocus(h_edit[F_ROM]); return; }
	if (!*a_dest) { MessageBoxW(hwnd, T->need[F_DEST], T->title, MB_ICONWARNING); SetFocus(h_edit[F_DEST]); return; }
	wchar_t d[MAX_PATH]; if (GetFullPathNameW(a_dest, MAX_PATH, d, NULL)) wcscpy(a_dest, d);
	if (wcslen(a_dest) > MAX_PATH - 80) { MessageBoxW(hwnd, T->longpath, T->title, MB_ICONWARNING); return; }
	save_fields();
	if (!*a_cc && !bundled_compiler() && MessageBoxW(hwnd, T->download_q, T->title, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
	if (!job) {
		job = CreateJobObjectW(NULL, NULL);
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = { 0 }; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
	}
	running = 1; cancel = 0; finished_ok = 0; failed = 0; stage = 0;
	log_used = 1; SetWindowTextW(h_log, L""); ShowWindow(h_open, SW_HIDE); enable_inputs(FALSE); refresh_status();
	HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL); if (t) CloseHandle(t);
}
static void open_dest(int play) {
	wchar_t v[MAX_PATH], p[MAX_PATH]; get_text(F_DEST, v, MAX_PATH);
	if (play) { swprintf(p, MAX_PATH, L"%ls\\radiata.exe", v); ShellExecuteW(hwnd, L"open", p, NULL, v, SW_SHOWNORMAL); }
	else ShellExecuteW(hwnd, L"open", v, NULL, NULL, SW_SHOWNORMAL);
}
static HWND mk(const wchar_t *cls, DWORD style, DWORD ex, int id) { return CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)id, hinst, NULL); }

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_CREATE:
		hwnd = h;
		surface = CreateSolidBrush(BG); consoleBg = CreateSolidBrush(PANEL);
		lang = mk(L"COMBOBOX", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP | WS_VSCROLL, 0, ID_LANG);
		for (int i = 0; i < NF; i++) {
			h_label[i] = mk(L"STATIC", SS_LEFT | SS_NOPREFIX, 0, 0);
			h_edit[i] = mk(L"EDIT", ES_AUTOHSCROLL | WS_TABSTOP, 0, ID_EDIT + i);
			SendMessageW(h_edit[i], EM_SETLIMITTEXT, MAX_PATH - 1, 0);
			h_browse[i] = mk(L"BUTTON", BS_OWNERDRAW | WS_TABSTOP, 0, ID_BROWSE + i);
		}
		copyBtn = mk(L"BUTTON", BS_OWNERDRAW | WS_TABSTOP, 0, ID_COPY);
		h_log = mk(L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP, 0, ID_LOG);
		SendMessageW(h_log, EM_SETLIMITTEXT, 0, 0);
		h_status = mk(L"STATIC", SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX, 0, 0);
		h_open = mk(L"BUTTON", BS_OWNERDRAW | WS_TABSTOP, 0, ID_OPEN); ShowWindow(h_open, SW_HIDE);
		h_start = mk(L"BUTTON", BS_OWNERDRAW | WS_TABSTOP, 0, ID_START);
		set_fonts(); load_fields(); apply_texts(); layout();
		return 0;
	case WM_DPICHANGED: {
		RECT *r = (RECT *)lp;
		dpi = fit_dpi(HIWORD(wp), MonitorFromRect(r, MONITOR_DEFAULTTONEAREST));
		RECT size = { 0, 0, S(WIDE), S(HIGH) };
		AdjustWindowRectExForDpi(&size, (DWORD)GetWindowLongW(h, GWL_STYLE), FALSE, 0, HIWORD(wp));
		SetWindowPos(h, NULL, r->left, r->top, size.right - size.left, size.bottom - size.top, SWP_NOZORDER | SWP_NOACTIVATE);
		set_fonts(); layout(); return 0;
	}
	case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); paint(dc); EndPaint(h, &ps); return 0; }
	case WM_MEASUREITEM: ((MEASUREITEMSTRUCT *)lp)->itemHeight = S(25); return TRUE;
	case WM_DRAWITEM: if (wp == ID_LANG) { draw_language((DRAWITEMSTRUCT *)lp); return TRUE; } draw_button((DRAWITEMSTRUCT *)lp); return TRUE;
	case WM_TIMER: if (wp == 42) { KillTimer(h, 42); SetWindowTextW(copyBtn, T->copy); } return 0;
	case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORBTN: {
		HWND ctrl = (HWND)lp; HDC dc = (HDC)wp;
		if (ctrl == h_log) { SetBkColor(dc, PANEL); SetTextColor(dc, RGB(216, 231, 244)); return (LRESULT)consoleBg; }
		for (int i = 0; i < NF; i++) if (ctrl == h_edit[i]) { SetBkColor(dc, WHITE); SetTextColor(dc, INK); return (LRESULT)GetStockObject(WHITE_BRUSH); }
		if (ctrl == lang) break;
		SetBkColor(dc, BG); SetTextColor(dc, ctrl == h_status ? (failed ? RGB(175, 40, 63) : ACCENT) : INK);
		return (LRESULT)surface;
	}
	case WM_COMMAND: {
		int id = LOWORD(wp);
		if (id == ID_LANG && HIWORD(wp) == CBN_SELCHANGE) {
			int n = (int)SendMessageW(lang, CB_GETCURSEL, 0, 0);
			if (n >= 0 && n < LANGS) { T = &languages[n]; apply_texts(); WritePrivateProfileStringW(L"setup", L"lang", T->code, ini); }
			return 0;
		}
		if (id == ID_COPY) { copy_log(); return 0; }
		if (id >= ID_EDIT && id < ID_EDIT + NF && (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS)) InvalidateRect(h, NULL, FALSE);
		if (finished_ok && id >= ID_EDIT && id < ID_EDIT + NF && HIWORD(wp) == EN_CHANGE) {
			finished_ok = 0; stage = 0; ShowWindow(h_open, SW_HIDE); refresh_status(); SetWindowTextW(h_start, T->start);
		}
		if (id >= ID_BROWSE && id < ID_BROWSE + NF) {
			int i = id - ID_BROWSE; wchar_t v[MAX_PATH]; get_text(i, v, MAX_PATH);
			if (i == F_DEST ? pick_folder(T->label[i], v) : pick_file(i, v)) {
				if (i == F_DEST) {   /* (a parent chosen: the game gets a folder of its own in it, unless it is one already) */
					wchar_t exe[MAX_PATH]; swprintf(exe, MAX_PATH, L"%ls\\radiata.exe", v); size_t n = wcslen(v);
					if (n + 16 >= MAX_PATH) { MessageBoxW(hwnd, T->longpath, T->title, MB_ICONWARNING); return 0; }
					if (!exists(exe) && (n < 9 || _wcsicmp(v + n - 8, L"\\Radiata"))) wcscat(v, v[n - 1] == L'\\' ? L"Radiata" : L"\\Radiata");
				}
				SetWindowTextW(h_edit[i], v);
			}
		} else if (id == ID_START) { if (finished_ok) open_dest(1); else if (!running) start(); }
		else if (id == ID_OPEN) open_dest(0);
		return 0;
	}
	case WM_APP_OUT: { wchar_t *w = (wchar_t *)lp; if (wp) drop_last_line(); append(w); free(w); return 0; }
	case WM_APP_STEP: stage = (int)wp + 1; refresh_status(); return 0;
	case WM_APP_DONE:
		running = 0; enable_inputs(TRUE);
		finished_ok = (int)wp; failed = !finished_ok;
		if (failed) MessageBeep(MB_ICONWARNING);
		ShowWindow(h_open, finished_ok ? SW_SHOW : SW_HIDE);
		SetWindowTextW(h_start, finished_ok ? T->play : T->start);
		refresh_status();
		return 0;
	case WM_CLOSE:
		if (running && MessageBoxW(h, T->quit_q, T->title, MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
		cancel = 1; if (job) CloseHandle(job);   /* (closing the job stops the tools and the compilers) */
		save_fields(); DestroyWindow(h); return 0;
	case WM_DESTROY: DeleteObject(surface); DeleteObject(consoleBg); PostQuitMessage(0); return 0;
	}
	return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE prev, PWSTR cmdline, int show) {
	(void)prev; (void)cmdline;
	hinst = hi;
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES }; InitCommonControlsEx(&icc);
	GetModuleFileNameW(NULL, here, MAX_PATH); wchar_t *sl = wcsrchr(here, L'\\'); if (sl) *sl = 0;
	swprintf(ini, MAX_PATH, L"%ls\\Radiata-Setup.ini", here);
	{ int code; if (command_line(&code)) { CoUninitialize(); return code; } }
	WNDCLASSW wc = { .lpfnWndProc = wndproc, .hInstance = hi, .hCursor = LoadCursor(NULL, IDC_ARROW), .hbrBackground = NULL,
	                 .lpszClassName = L"RadiataSetup", .hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)) };
	RegisterClassW(&wc);
	dpi = fit_dpi(GetDpiForSystem(), MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
	RECT r = { 0, 0, S(WIDE), S(HIGH) }; DWORD st = WS_CLIPCHILDREN | WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	AdjustWindowRectExForDpi(&r, st, FALSE, 0, GetDpiForSystem());
	HWND w = CreateWindowExW(0, L"RadiataSetup", T->title, st, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, hi, NULL);
	UINT wd = fit_dpi(GetDpiForWindow(w), MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST));
	if (wd != dpi) { dpi = wd; r = (RECT){ 0, 0, S(WIDE), S(HIGH) }; AdjustWindowRectExForDpi(&r, st, FALSE, 0, GetDpiForSystem()); SetWindowPos(w, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER); set_fonts(); layout(); }
	RECT wa, wr;
	if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0) && GetWindowRect(w, &wr))
		SetWindowPos(w, NULL, wa.left + (wa.right - wa.left - wr.right + wr.left) / 2, wa.top + (wa.bottom - wa.top - wr.bottom + wr.top) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	ShowWindow(w, show); UpdateWindow(w);
	MSG m;
	while (GetMessageW(&m, NULL, 0, 0)) { if (!IsDialogMessageW(w, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
	CoUninitialize();
	return 0;
}
