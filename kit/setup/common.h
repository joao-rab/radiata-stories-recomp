static int S(int v) { return MulDiv(v, dpi, 96); }
static int exists(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static int is_dir(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static void get_text(int i, wchar_t *out, int n) {
	GetWindowTextW(h_edit[i], out, n);
	wchar_t *e = out + wcslen(out); while (e > out && (e[-1] == L' ' || e[-1] == L'"' || e[-1] == L'\\')) *--e = 0;
	wchar_t *s = out; while (*s == L' ' || *s == L'"') s++; memmove(out, s, (wcslen(s) + 1) * sizeof *s);
}
static void full(const wchar_t *rel, wchar_t *out) { wchar_t t[MAX_PATH * 2]; swprintf(t, MAX_PATH * 2, L"%ls\\%ls", here, rel); if (!GetFullPathNameW(t, MAX_PATH, out, NULL)) wcscpy(out, t); }

static HFONT make_font(int pt, int weight, const wchar_t *face) {
	NONCLIENTMETRICSW m = { .cbSize = sizeof m }; SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0);
	LOGFONTW lf = m.lfMessageFont; lf.lfHeight = -MulDiv(pt, dpi, 72); lf.lfWeight = weight; if (face) wcscpy(lf.lfFaceName, face);
	return CreateFontIndirectW(&lf);
}

