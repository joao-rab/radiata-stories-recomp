/* ---- the window */
static int pick_folder(const wchar_t *title, wchar_t *out) {
	IFileOpenDialog *d; int ok = 0;
	if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) return 0;
	DWORD o; IFileOpenDialog_GetOptions(d, &o); IFileOpenDialog_SetOptions(d, o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
	if (title && *title) IFileOpenDialog_SetTitle(d, title);
	wchar_t start[MAX_PATH]; wcscpy(start, out);
	while (*start && !is_dir(start)) { wchar_t *s = wcsrchr(start, L'\\'); if (!s) { *start = 0; break; } *s = 0; }   /* (the nearest folder that exists) */
	if (*start) { IShellItem *f; if (SUCCEEDED(SHCreateItemFromParsingName(start, NULL, &IID_IShellItem, (void **)&f))) { IFileOpenDialog_SetFolder(d, f); IShellItem_Release(f); } }
	if (SUCCEEDED(IFileOpenDialog_Show(d, hwnd))) {
		IShellItem *r; if (SUCCEEDED(IFileOpenDialog_GetResult(d, &r))) {
			wchar_t *p; if (SUCCEEDED(IShellItem_GetDisplayName(r, SIGDN_FILESYSPATH, &p))) { wcsncpy(out, p, MAX_PATH - 1); out[MAX_PATH - 1] = 0; CoTaskMemFree(p); ok = 1; }
			IShellItem_Release(r);
		}
	}
	IFileOpenDialog_Release(d);
	return ok;
}
static int pick_file(int which, wchar_t *out) {
	wchar_t buf[MAX_PATH]; wcscpy(buf, out);
	OPENFILENAMEW o = { .lStructSize = sizeof o, .hwndOwner = hwnd, .lpstrFile = buf, .nMaxFile = MAX_PATH, .Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR };
	o.lpstrTitle = T->label[which];
	o.lpstrFilter = which == F_ROM ? L"PS2 disc image (*.iso)\0*.iso\0All files\0*.*\0" : L"MinGW-w64 (g++.exe)\0g++.exe\0";
	if (!GetOpenFileNameW(&o)) return 0;
	wcscpy(out, buf); return 1;
}

