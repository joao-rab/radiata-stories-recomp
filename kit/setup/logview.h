static void append(const wchar_t *s) {
	size_t n = wcslen(s); wchar_t *c = malloc((n * 2 + 1) * sizeof *c), *w = c; if (!c) return;
	for (size_t i = 0; i < n; i++) { if (s[i] == L'\r') continue; if (s[i] == L'\n') *w++ = L'\r'; *w++ = s[i]; }
	*w = 0;
	int len = GetWindowTextLengthW(h_log);
	if (len > 1500000) { SendMessageW(h_log, EM_SETSEL, 0, len / 2); SendMessageW(h_log, EM_REPLACESEL, FALSE, (LPARAM)L""); len = GetWindowTextLengthW(h_log); }
	SendMessageW(h_log, EM_SETSEL, len, len); SendMessageW(h_log, EM_REPLACESEL, FALSE, (LPARAM)c);
	free(c);
}

/* ---- the log, from any thread */
static void tee(const wchar_t *line);
static void post(const wchar_t *fmt, ...) {
	wchar_t buf[2048]; va_list ap; va_start(ap, fmt); vswprintf(buf, 2048, fmt, ap); va_end(ap);
	tee(buf);
	if (headless) { out_line(STD_OUTPUT_HANDLE, buf); return; }
	PostMessageW(hwnd, WM_APP_OUT, 0, (LPARAM)_wcsdup(buf));
}
/* the same, but in place of the log's last line (a count or a percentage that keeps moving) */
static void post_over(const wchar_t *line) {
	size_t n = wcslen(line); wchar_t *c = malloc((n + 2) * sizeof *c); if (!c) return;
	wcscpy(c, line); wcscat(c, L"\n");
	PostMessageW(hwnd, WM_APP_OUT, 1, (LPARAM)c);
}
/* removes the log's last line (the text after the last line break but one) */
static void drop_last_line(void) {
	int len = GetWindowTextLengthW(h_log); if (len <= 0) return;
	wchar_t *all = malloc((len + 1) * sizeof *all); if (!all) return;
	GetWindowTextW(h_log, all, len + 1);
	int end = len; if (end >= 2 && all[end - 2] == L'\r' && all[end - 1] == L'\n') end -= 2;
	int start = end; while (start > 0 && all[start - 1] != L'\n') start--;
	free(all);
	SendMessageW(h_log, EM_SETSEL, start, len); SendMessageW(h_log, EM_REPLACESEL, FALSE, (LPARAM)L"");
}
